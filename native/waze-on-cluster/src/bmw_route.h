// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* Whether BMW's own route guides, from two fields of the navigation's
 * Guidance service (bmw_route_link.h): guidanceState (0 inactive, 1
 * calculating, 2 active) and guidingProvider (0 none, 1 CarPlay, 2 Android
 * Auto, ...: the phone whose guidance the navigation shows).
 *
 * Only the state active with no phone named says yes. Calculating keeps the
 * answer there was, so a recalculation on the way changes nothing and a
 * route still being planned is none yet. Anything else, and either field not
 * known, is no: the phone's map stays. */
#ifndef WOC_BMW_ROUTE_H
#define WOC_BMW_ROUTE_H

namespace woc {

class BmwRoute {
public:
    static const int kUnknown = -1;

    void set_state(int state)
    {
        state_ = state;
        follow();
    }
    void set_provider(int provider)
    {
        provider_ = provider;
        follow();
    }
    /* The service gone: neither field known. */
    void clear()
    {
        state_ = provider_ = kUnknown;
        follow();
    }
    int state() const { return state_; }
    int provider() const { return provider_; }
    bool guides() const { return guides_; }

private:
    void follow() { guides_ = provider_ == 0 && (state_ == 2 || (state_ == 1 && guides_)); }

    int state_ = kUnknown, provider_ = kUnknown;
    bool guides_ = false;
};

}  // namespace woc

#endif
