// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
#include "bmw_route_link.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>

#include <set>

#include <vsomeip/vsomeip.hpp>

#include "log.h"

namespace woc {

namespace {

const vsomeip::service_t kGuidance = 0xFB1A;
const vsomeip::instance_t kInstance = 0x0080;
const vsomeip::major_version_t kMajor = 7;
/* The fields read, each an event in a group of its own. */
const struct Field {
    vsomeip::event_t event;
    vsomeip::eventgroup_t group;
    const char *name;
    bool provider;
} kFields[] = {{0x8002, 0x0002, "guidanceState", false}, {0x8015, 0x0015, "guidingProvider", true}};
const char kAppName[] = "woc-bmw-route";

/* vsomeip_v3::runtime::get(), the one function called by name, from the
 * library loaded now; null and why when it cannot be. */
std::shared_ptr<vsomeip::runtime> load_runtime(const char *lib, std::string *err)
{
    void *h = dlopen(lib, RTLD_NOW | RTLD_GLOBAL);
    if (!h) {
        const char *e = dlerror();
        *err = std::string(lib) + " not loaded (" + (e ? e : "no reason given") + ")";
        return nullptr;
    }
    using Get = std::shared_ptr<vsomeip::runtime> (*)();
    const Get get = reinterpret_cast<Get>(dlsym(h, "_ZN10vsomeip_v37runtime3getEv"));
    if (!get) {
        *err = std::string(lib) + " has no vsomeip_v3::runtime::get()";
        return nullptr;
    }
    return get();
}

}  // namespace

const int64_t BmwRouteLink::kSettleMs;

BmwRouteLink::BmwRouteLink()
{
    if (pipe2(wake_, O_NONBLOCK | O_CLOEXEC) < 0)
        wake_[0] = wake_[1] = -1;   /* the main loop's own pace then */
}

BmwRouteLink::~BmwRouteLink()
{
    stop();
    for (int fd : wake_)
        if (fd >= 0)
            close(fd);
}

void BmwRouteLink::wake()
{
    const char c = 0;
    const ssize_t n = write(wake_[1], &c, 1);
    (void)n;
}

bool BmwRouteLink::start(std::string *err, const char *lib)
{
    const std::shared_ptr<vsomeip::runtime> rt = load_runtime(lib, err);
    if (!rt) {
        if (err->empty())
            *err = std::string(lib) + " gave no runtime";
        return false;
    }
    app_ = rt->create_application(kAppName);
    if (!app_ || !app_->init()) {
        app_.reset();
        *err = "the vsomeip application did not initialise";
        return false;
    }
    app_->register_availability_handler(
        kGuidance, kInstance, [this](vsomeip::service_t, vsomeip::instance_t, bool up) { on_availability(up); },
        vsomeip::ANY_MAJOR, vsomeip::ANY_MINOR);
    for (const Field &f : kFields) {
        const bool provider = f.provider;
        const char *name = f.name;
        app_->register_message_handler(
            kGuidance, kInstance, f.event,
            [this, provider](const std::shared_ptr<vsomeip::message> &m) { on_event(m, provider); });
        app_->register_subscription_status_handler(
            kGuidance, kInstance, f.group, f.event,
            [name](const vsomeip::service_t, const vsomeip::instance_t, const vsomeip::eventgroup_t,
                   const vsomeip::event_t, const uint16_t code) {
                if (code == 0)
                    log_info("bmw route: %s subscribed", name);
                else
                    log_warn("bmw route: %s: subscription refused (%u)", name, (unsigned)code);
            },
            true);
    }
    app_->request_service(kGuidance, kInstance, kMajor, vsomeip::ANY_MINOR);
    const std::shared_ptr<vsomeip::application> app = app_;
    thread_ = std::thread([app] { app->start(); });
    log_info("bmw route: waiting for the navigation's Guidance service (0x%04x.0x%04x)", (unsigned)kGuidance,
             (unsigned)kInstance);
    return true;
}

void BmwRouteLink::stop()
{
    if (!app_)
        return;
    if (subscribed_)
        for (const Field &f : kFields) {
            app_->unsubscribe(kGuidance, kInstance, f.group);
            app_->release_event(kGuidance, kInstance, f.event);
        }
    app_->release_service(kGuidance, kInstance);
    app_->clear_all_handler();
    app_->stop();
    if (thread_.joinable())
        thread_.join();
    app_.reset();
}

void BmwRouteLink::on_availability(bool up)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (up == up_)
            return;
        up_ = up;
        if (!up) {
            last_[Event::State] = last_[Event::Provider] = BmwRoute::kUnknown;
            events_.push_back(Event{Event::Gone, 0});
        }
    }
    log_info("bmw route: the navigation's Guidance service %s", up ? "offered" : "gone");
    wake();
}

void BmwRouteLink::on_event(const std::shared_ptr<vsomeip::message> &msg, bool provider)
{
    const std::shared_ptr<vsomeip::payload> pl = msg ? msg->get_payload() : nullptr;
    const vsomeip::byte_t *d = pl ? pl->get_data() : nullptr;
    int v = BmwRoute::kUnknown;   /* a payload that does not read */
    if (d && pl->get_length() >= 4) {
        const uint32_t u = (uint32_t)d[0] << 24 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 8 | (uint32_t)d[3];
        v = u > 0xFFFF ? 0xFFFF : (int)u;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const Event::Kind kind = provider ? Event::Provider : Event::State;
        if (v == last_[kind])
            return;
        last_[kind] = v;
        events_.push_back(Event{kind, v});
    }
    log_info("bmw route: %s %d", provider ? "guidingProvider" : "guidanceState", v);
    wake();
}

bool BmwRouteLink::poll(int64_t now_ms)
{
    if (!app_)
        return false;
    char buf[64];
    while (read(wake_[0], buf, sizeof buf) > 0) {
    }
    bool up;
    std::vector<Event> events;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        up = up_;
        events.swap(events_);
    }
    for (const Event &e : events) {
        const bool held = route_.end_ms() >= 0;
        if (e.kind == Event::Gone)
            route_.clear();
        else if (e.kind == Event::Provider)
            route_.set_provider(e.value, now_ms);
        else
            route_.set_state(e.value, now_ms);
        if (!held && route_.end_ms() >= 0)
            log_info("bmw route: inactive: the route ends in %lld ms unless it is calculated again",
                     (long long)BmwRoute::kEndHoldMs);
        else if (held && route_.end_ms() < 0 && route_.guides(now_ms))
            log_info("bmw route: a recalculation: the route goes on");
    }
    if (!up)
        up_since_ms_ = -1;
    else if (up_since_ms_ < 0)
        up_since_ms_ = now_ms;
    if (up && !subscribed_ && now_ms - up_since_ms_ >= kSettleMs) {
        subscribed_ = true;   /* once: vsomeip keeps it over the service's restarts */
        for (const Field &f : kFields) {
            app_->request_event(kGuidance, kInstance, f.event, std::set<vsomeip::eventgroup_t>{f.group},
                                vsomeip::event_type_e::ET_UNKNOWN, vsomeip::reliability_type_e::RT_UNKNOWN);
            app_->subscribe(kGuidance, kInstance, f.group, kMajor);
        }
    }
    return route_.guides(now_ms);
}

int64_t BmwRouteLink::wake_in_ms(int64_t now_ms) const
{
    /* one ended stays in route_ until the next event: nothing to wake for */
    return app_ && route_.guides(now_ms) && route_.end_ms() >= 0 ? route_.end_ms() - now_ms : -1;
}

}  // namespace woc
