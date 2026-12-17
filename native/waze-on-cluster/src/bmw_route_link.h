// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* Reads whether BMW's own route guides (bmw_route.h) from the navigation's
 * Guidance service over SOME/IP, for the map to step aside
 * (MapFeeds::set_bmw_route): 0xFB1A major 7, instance 0x0080, its
 * guidanceState (event 0x8002 in eventgroup 0x0002) and guidingProvider
 * (event 0x8015 in eventgroup 0x0015), each a big-endian u32.
 *
 * A vsomeip application of this process ("woc-bmw-route", not one of the
 * unit's fixed client ids) with the unit's own /etc/vsomeip, whose security
 * policy allows uid 5000 the service. It only reads: no method is called,
 * nothing is offered, no other service is asked for.
 *
 * vsomeip is the unit's libvsomeip3.so.3, loaded at start(): the binary does
 * not link it, so it starts on head-unit software without it too.
 *
 * The events are requested with no type of their own (ET_UNKNOWN) and
 * subscribed only once the service has been offered for kSettleMs: a request
 * that comes before the provider's registration, and names a type, can stand
 * in the routing manager's table in its place. vsomeip's thread takes the
 * events; the main loop calls poll() each pass, which hands them to the rule
 * in the order they came. The log has each change of the two values, and
 * when a route's end is held and was a recalculation. */
#ifndef WOC_BMW_ROUTE_LINK_H
#define WOC_BMW_ROUTE_LINK_H

#include <stdint.h>

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "bmw_route.h"

namespace vsomeip_v3 { class application; class message; }

namespace woc {

class BmwRouteLink {
public:
    static const int64_t kSettleMs = 5000;

    BmwRouteLink();
    ~BmwRouteLink();

    /* Starts the application and its thread. false (and why) if lib cannot
     * be loaded or the application does not initialise: poll() then says no. */
    bool start(std::string *err, const char *lib = "libvsomeip3.so.3");
    void stop();

    /* Readable when an event came or the service went; -1: none. */
    int fd() const { return wake_[0]; }
    /* On the main loop: subscribes once due; whether BMW's route guides. */
    bool poll(int64_t now_ms);
    /* How long until poll() ends a route held on; -1: none is. */
    int64_t wake_in_ms(int64_t now_ms) const;

private:
    void wake();
    void on_availability(bool up);
    void on_event(const std::shared_ptr<vsomeip_v3::message> &msg, bool provider);

    int wake_[2] = {-1, -1};
    std::shared_ptr<vsomeip_v3::application> app_;
    std::thread thread_;

    /* A value that came, or the service gone. */
    struct Event {
        enum Kind { State, Provider, Gone } kind;
        int value;
    };
    std::mutex mutex_;   /* up_, last_, events_: written by vsomeip's thread */
    bool up_ = false;
    int last_[2] = {BmwRoute::kUnknown, BmwRoute::kUnknown};   /* by Kind */
    std::vector<Event> events_;   /* for poll() */

    /* the main loop's */
    BmwRoute route_;
    int64_t up_since_ms_ = -1;
    bool subscribed_ = false;
};

}  // namespace woc

#endif
