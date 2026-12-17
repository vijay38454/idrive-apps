// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* A stand-in for the unit's libvsomeip3 (bmw_route_link_test.cpp), against
 * vsomeip 3.1's own interface headers: one application, which keeps the
 * handlers it is given and what is asked of it, and lets the test offer the
 * service and send its events. */
#include <condition_variable>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <vsomeip/vsomeip.hpp>

using namespace vsomeip_v3;

namespace {

/* what was asked of the application, in order, separated by "; " */
std::string asked;
bool init_ok = true;

void ask(const std::string &s) { asked += (asked.empty() ? "" : "; ") + s; }

std::string hex(unsigned v)
{
    char b[16];
    std::snprintf(b, sizeof b, "%04x", v);
    return b;
}

class Payload : public payload {
public:
    bool operator==(const payload &o) override { return this == &o; }
    byte_t *get_data() override { return data_.data(); }
    const byte_t *get_data() const override { return data_.data(); }
    void set_data(const byte_t *d, length_t n) override { data_.assign(d, d + n); }
    void set_data(const std::vector<byte_t> &d) override { data_ = d; }
    void set_data(std::vector<byte_t> &&d) override { data_ = std::move(d); }
    length_t get_length() const override { return (length_t)data_.size(); }
    void set_capacity(length_t n) override { data_.reserve(n); }
    bool serialize(serializer *) const override { return false; }
    bool deserialize(deserializer *) override { return false; }

private:
    std::vector<byte_t> data_;
};

class Message : public message {
public:
    std::shared_ptr<payload> get_payload() const override { return payload_; }
    void set_payload(std::shared_ptr<payload> p) override { payload_ = p; }
    bool serialize(serializer *) const override { return false; }
    bool deserialize(deserializer *) override { return false; }
    uint8_t get_check_result() const override { return 0; }
    void set_check_result(uint8_t) override {}
    bool is_valid_crc() const override { return true; }
    uid_t get_uid() const override { return 0; }
    gid_t get_gid() const override { return 0; }
    message_t get_message() const override { return 0; }
    void set_message(message_t) override {}
    service_t get_service() const override { return 0; }
    void set_service(service_t) override {}
    instance_t get_instance() const override { return 0; }
    void set_instance(instance_t) override {}
    method_t get_method() const override { return 0; }
    void set_method(method_t) override {}
    length_t get_length() const override { return 8; }
    request_t get_request() const override { return 0; }
    client_t get_client() const override { return 0; }
    void set_client(client_t) override {}
    session_t get_session() const override { return 0; }
    void set_session(session_t) override {}
    protocol_version_t get_protocol_version() const override { return 1; }
    interface_version_t get_interface_version() const override { return 0; }
    void set_interface_version(interface_version_t) override {}
    message_type_e get_message_type() const override { return message_type_e::MT_NOTIFICATION; }
    void set_message_type(message_type_e) override {}
    return_code_e get_return_code() const override { return return_code_e::E_OK; }
    void set_return_code(return_code_e) override {}
    bool is_reliable() const override { return false; }
    void set_reliable(bool) override {}
    bool is_initial() const override { return false; }
    void set_initial(bool) override {}

private:
    std::shared_ptr<payload> payload_;
};

class App : public application {
public:
    std::map<event_t, message_handler_t> messages;
    availability_handler_t availability;
    std::string name;

    const std::string &get_name() const override { return name; }
    client_t get_client() const override { return 0; }
    diagnosis_t get_diagnosis() const override { return 0; }
    bool init() override { return init_ok; }
    void start() override
    {
        std::unique_lock<std::mutex> l(m_);
        cv_.wait(l, [this] { return stopped_; });
    }
    void stop() override
    {
        std::lock_guard<std::mutex> l(m_);
        stopped_ = true;
        cv_.notify_all();
        ask("stop");
    }
    void process(int) override {}
    security_mode_e get_security_mode() const override { return security_mode_e::SM_OFF; }
    void offer_service(service_t, instance_t, major_version_t, minor_version_t) override { ask("offer"); }
    void stop_offer_service(service_t, instance_t, major_version_t, minor_version_t) override {}
    void offer_event(service_t, instance_t, event_t, const std::set<eventgroup_t> &, event_type_e, std::chrono::milliseconds,
                     bool, bool, const epsilon_change_func_t &, reliability_type_e) override { ask("offer event"); }
    void stop_offer_event(service_t, instance_t, event_t) override {}
    void request_service(service_t s, instance_t i, major_version_t major, minor_version_t) override
    {
        ask("service " + hex(s) + "." + hex(i) + " major " + std::to_string((int)major));
    }
    void release_service(service_t s, instance_t) override { ask("release " + hex(s)); }
    void request_event(service_t s, instance_t, event_t e, const std::set<eventgroup_t> &g, event_type_e t,
                       reliability_type_e) override
    {
        ask("event " + hex(s) + "." + hex(e) + " group " + hex(g.empty() ? 0 : *g.begin()) +
            (t == event_type_e::ET_UNKNOWN ? "" : " typed"));
    }
    void release_event(service_t, instance_t, event_t) override {}
    void subscribe(service_t s, instance_t, eventgroup_t g, major_version_t major, event_t) override
    {
        ask("subscribe " + hex(s) + " group " + hex(g) + " major " + std::to_string((int)major));
    }
    void unsubscribe(service_t, instance_t, eventgroup_t g) override { ask("unsubscribe " + hex(g)); }
    void unsubscribe(service_t, instance_t, eventgroup_t, event_t) override {}
    bool is_available(service_t, instance_t, major_version_t, minor_version_t) const override { return false; }
    bool are_available(available_t &, service_t, instance_t, major_version_t, minor_version_t) const override { return false; }
    void send(std::shared_ptr<message>) override { ask("send"); }
    void notify(service_t, instance_t, event_t, std::shared_ptr<payload>, bool) const override {}
    void notify_one(service_t, instance_t, event_t, std::shared_ptr<payload>, client_t, bool) const override {}
    void register_state_handler(state_handler_t) override {}
    void unregister_state_handler() override {}
    void register_message_handler(service_t, instance_t, method_t e, message_handler_t h) override { messages[e] = h; }
    void unregister_message_handler(service_t, instance_t, method_t) override {}
    void register_availability_handler(service_t, instance_t, availability_handler_t h, major_version_t,
                                       minor_version_t) override { availability = h; }
    void unregister_availability_handler(service_t, instance_t, major_version_t, minor_version_t) override {}
    void register_subscription_handler(service_t, instance_t, eventgroup_t, subscription_handler_t) override {}
    void register_async_subscription_handler(service_t, instance_t, eventgroup_t, async_subscription_handler_t) override {}
    void unregister_subscription_handler(service_t, instance_t, eventgroup_t) override {}
    void clear_all_handler() override
    {
        messages.clear();
        availability = nullptr;
    }
    bool is_routing() const override { return false; }
    void set_routing_state(routing_state_e) override {}
    void register_subscription_status_handler(service_t, instance_t, eventgroup_t, event_t, subscription_status_handler_t,
                                              bool) override {}
    void unregister_subscription_status_handler(service_t, instance_t, eventgroup_t, event_t) override {}
    void get_offered_services_async(offer_type_e, offered_services_handler_t) override {}
    void set_watchdog_handler(watchdog_handler_t, std::chrono::seconds) override {}
    void set_sd_acceptance_required(const remote_info_t &, const std::string &, bool) override {}
    void set_sd_acceptance_required(const sd_acceptance_map_type_t &, bool) override {}
    sd_acceptance_map_type_t get_sd_acceptance_required() override { return {}; }
    void register_sd_acceptance_handler(sd_acceptance_handler_t) override {}
    void register_reboot_notification_handler(reboot_notification_handler_t) override {}
    void register_routing_ready_handler(routing_ready_handler_t) override {}
    void register_routing_state_handler(routing_state_handler_t) override {}
    bool update_service_configuration(service_t, instance_t, std::uint16_t, bool, bool, bool) override { return false; }
    void update_security_policy_configuration(uint32_t, uint32_t, std::shared_ptr<policy>, std::shared_ptr<payload>,
                                              security_update_handler_t) override {}
    void remove_security_policy_configuration(uint32_t, uint32_t, security_update_handler_t) override {}

private:
    std::mutex m_;
    std::condition_variable cv_;
    bool stopped_ = false;
};

std::shared_ptr<App> the_app;

class Runtime : public runtime {
public:
    std::shared_ptr<application> create_application(const std::string &name) override
    {
        the_app = std::make_shared<App>();
        the_app->name = name;
        return the_app;
    }
    std::shared_ptr<message> create_message(bool) const override { return std::make_shared<Message>(); }
    std::shared_ptr<message> create_request(bool) const override { return std::make_shared<Message>(); }
    std::shared_ptr<message> create_response(const std::shared_ptr<message> &) const override { return nullptr; }
    std::shared_ptr<message> create_notification(bool) const override { return std::make_shared<Message>(); }
    std::shared_ptr<payload> create_payload() const override { return std::make_shared<Payload>(); }
    std::shared_ptr<payload> create_payload(const byte_t *d, uint32_t n) const override
    {
        auto p = std::make_shared<Payload>();
        p->set_data(d, n);
        return p;
    }
    std::shared_ptr<payload> create_payload(const std::vector<byte_t> &d) const override
    {
        return create_payload(d.data(), (uint32_t)d.size());
    }
    std::shared_ptr<application> get_application(const std::string &) const override { return the_app; }
    void remove_application(const std::string &) override {}
};

}  // namespace

std::shared_ptr<runtime> runtime::get() { return std::make_shared<Runtime>(); }

extern "C" {
void fake_init_ok(bool on) { init_ok = on; }
void fake_offer(bool up)
{
    if (the_app->availability)
        the_app->availability(0xFB1A, 0x0080, up);
}
void fake_event(unsigned event, const unsigned char *d, unsigned n)
{
    auto m = std::make_shared<Message>();
    m->set_payload(Runtime().create_payload(d, n));
    const auto h = the_app->messages.find((event_t)event);
    if (h != the_app->messages.end())
        h->second(m);
}
/* what was asked since the last call */
const char *fake_asked()
{
    static std::string out;
    out.swap(asked);
    asked.clear();
    return out.c_str();
}
}
