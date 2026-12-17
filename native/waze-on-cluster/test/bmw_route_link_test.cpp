// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* The BMW route's link (bmw_route_link.h) against a stand-in libvsomeip3
 * (fake_vsomeip.cpp): the library missing, the application not initialising,
 * the one service asked for, its two events subscribed only once it has been
 * offered for kSettleMs, their values followed and each change logged once,
 * payloads that do not read, the service gone and back, a route's end held
 * and the main loop woken for it, the stop. */
#include <dlfcn.h>
#include <poll.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "bmw_route_link.h"
#include "log.h"

using namespace woc;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

static uint64_t seq;

/* How many log lines since the last call hold text. */
static int logged(const std::string &text)
{
    std::vector<std::string> lines;
    cld::log_lines_since(&seq, &lines);
    return (int)std::count_if(lines.begin(), lines.end(),
                              [&](const std::string &l) { return l.find(text) != std::string::npos; });
}

static bool readable(int fd)
{
    pollfd p{fd, POLLIN, 0};
    return ::poll(&p, 1, 0) == 1;
}

int main(int, char **argv)
{
    const std::string lib = std::string(argv[0]) + ".fake.so";
    std::string err;
    {
        BmwRouteLink l;
        ok("the library missing: not started, the reason named, no route",
           !l.start(&err, "/nonexistent/libvsomeip3.so.3") && err.find("/nonexistent/libvsomeip3.so.3 not loaded") == 0 &&
               !l.poll(1000));
    }
    void *h = dlopen(lib.c_str(), RTLD_NOW);
    if (!h) {
        std::printf("FAIL %s\n", dlerror());
        return 1;
    }
    const auto init_ok = (void (*)(bool))dlsym(h, "fake_init_ok");
    const auto offer = (void (*)(bool))dlsym(h, "fake_offer");
    const auto event = (void (*)(unsigned, const unsigned char *, unsigned))dlsym(h, "fake_event");
    const auto asked = (const char *(*)())dlsym(h, "fake_asked");
    const auto state = [&](unsigned char v) { const unsigned char d[] = {0, 0, 0, v}; event(0x8002, d, 4); };
    const auto provider = [&](unsigned char v) { const unsigned char d[] = {0, 0, 0, v}; event(0x8015, d, 4); };
    {
        init_ok(false);
        BmwRouteLink l;
        ok("the application not initialising: not started, no route",
           !l.start(&err, lib.c_str()) && err == "the vsomeip application did not initialise" && !l.poll(1000));
        init_ok(true);
    }

    BmwRouteLink l;
    asked();
    ok("started: the Guidance service asked for, nothing else",
       l.start(&err, lib.c_str()) && std::string(asked()) == "service fb1a.0080 major 7");
    int64_t now = 100000;
    l.poll(now);
    l.poll(now += 60000);
    ok("not offered: nothing subscribed", std::string(asked()).empty());
    offer(true);
    ok("offered: the main loop woken", readable(l.fd()));
    l.poll(now);
    l.poll(now += BmwRouteLink::kSettleMs - 1);
    ok("offered for less than kSettleMs: nothing subscribed; woken once", std::string(asked()).empty() && !readable(l.fd()));
    l.poll(++now);
    ok("then the two events, untyped, each in its group",
       std::string(asked()) == "event fb1a.8002 group 0002; subscribe fb1a group 0002 major 7; "
                               "event fb1a.8015 group 0015; subscribe fb1a group 0015 major 7");
    l.poll(now += 10000);
    ok("once", std::string(asked()).empty());

    state(2);
    ok("active, the provider not known: no", !l.poll(now));
    provider(0);
    ok("no phone: BMW's route guides, the main loop woken", readable(l.fd()) && l.poll(now));
    logged("");
    state(2);
    provider(0);
    ok("the same values again: no line, no wake", logged("") == 0 && !readable(l.fd()) && l.poll(now));
    state(1);
    ok("recalculating: still, one line", logged("bmw route: guidanceState 1") == 1 && l.poll(now));
    logged("");
    state(0);
    state(1);
    ok("a stop added, inactive and calculating between two polls: still, a line for each, nothing to wake for",
       l.poll(now) && l.wake_in_ms(now) == -1 && logged("bmw route: ") == 4 && l.poll(now + 3447));
    state(2);
    l.poll(now += 3447);
    logged("");
    state(0);
    ok("inactive alone: held, said once, the main loop to wake in a second",
       l.poll(now) && l.poll(now + 999) && l.wake_in_ms(now) == BmwRoute::kEndHoldMs && l.wake_in_ms(now + 999) == 1 &&
           logged("the route ends in 1000 ms unless") == 1);
    ok("then no, with no event", !l.poll(now += 1000) && l.wake_in_ms(now) == -1 && logged("a recalculation") == 0);
    state(2);
    provider(1);
    ok("CarPlay named: no, its line", !l.poll(now) && logged("bmw route: guidingProvider 1") == 1);
    provider(0);
    ok("CarPlay gone, BMW's active: yes", l.poll(now));
    const unsigned char big[] = {2, 0, 0, 0}, small[] = {0, 0, 0};
    event(0x8002, big, 4);
    ok("the value is big-endian: 0x02000000 is not 2", !l.poll(now));
    state(2);
    event(0x8002, small, 3);
    ok("a payload too short: not known, no", !l.poll(now));
    state(2);
    ok("read again: yes", l.poll(now));
    logged("");
    offer(false);
    ok("the service gone: no at once, one line", readable(l.fd()) && !l.poll(now) && logged("Guidance service gone") == 1);
    offer(true);
    provider(0);
    state(2);
    l.poll(now);
    state(0);
    const bool held = l.poll(now);
    offer(false);
    ok("the service gone while the end is held: no at once", held && !l.poll(now) && l.wake_in_ms(now) == -1);
    offer(true);
    l.poll(now += 10000);
    l.poll(now += 10000);
    ok("back: not known until its events come, not subscribed twice", !l.poll(now) && std::string(asked()).empty());
    provider(0);
    state(2);
    ok("then yes", l.poll(now));
    l.stop();
    ok("stopped: unsubscribed, released, no route",
       std::string(asked()) == "unsubscribe 0002; unsubscribe 0015; release fb1a; stop" && !l.poll(now));
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
