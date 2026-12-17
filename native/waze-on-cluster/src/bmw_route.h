// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* Whether BMW's own route guides, from two fields of the navigation's
 * Guidance service (bmw_route_link.h): guidanceState (0 inactive, 1
 * calculating, 2 active) and guidingProvider (0 none, 1 CarPlay, 2 Android
 * Auto, ...: the phone whose guidance the navigation shows).
 *
 * Only the state active with no phone named says yes. Calculating keeps the
 * answer there was, so a recalculation on the way changes nothing and a
 * route still being planned is none yet. A stop added on the way comes as
 * inactive and calculating in the same millisecond (VERIFIED on the car; a
 * route's end is inactive alone), so inactive ends a route only once it has
 * lasted kEndHoldMs. Anything else, and either field not known, is no at
 * once: the phone's map stays. */
#ifndef WOC_BMW_ROUTE_H
#define WOC_BMW_ROUTE_H

#include <stdint.h>

namespace woc {

class BmwRoute {
public:
    static const int kUnknown = -1;
    static const int64_t kEndHoldMs = 1000;

    void set_state(int state, int64_t now_ms)
    {
        state_ = state;
        follow(now_ms);
    }
    void set_provider(int provider, int64_t now_ms)
    {
        provider_ = provider;
        follow(now_ms);
    }
    /* The service gone: neither field known. */
    void clear()
    {
        state_ = provider_ = kUnknown;
        guides_ = false;
        end_ms_ = -1;
    }
    int state() const { return state_; }
    int provider() const { return provider_; }
    bool guides(int64_t now_ms) const { return guides_ && (end_ms_ < 0 || now_ms < end_ms_); }
    /* When an inactive route held on ends; -1: none is. */
    int64_t end_ms() const { return end_ms_; }

private:
    void follow(int64_t now_ms)
    {
        guides_ = guides(now_ms);
        if (guides_ && provider_ == 0 && state_ == 0) {
            if (end_ms_ < 0)
                end_ms_ = now_ms + kEndHoldMs;
            return;
        }
        end_ms_ = -1;
        guides_ = provider_ == 0 && (state_ == 2 || (state_ == 1 && guides_));
    }

    int state_ = kUnknown, provider_ = kUnknown;
    bool guides_ = false;
    int64_t end_ms_ = -1;
};

}  // namespace woc

#endif
