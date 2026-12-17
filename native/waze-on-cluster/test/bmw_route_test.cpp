// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* Whether BMW's own route guides (bmw_route.h): every pair of the two
 * fields from each answer before, a route from start to end with a
 * recalculation, a phone taking over, the service gone. */
#include <cstdio>
#include <string>

#include "bmw_route.h"

using woc::BmwRoute;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

int main()
{
    ok("nothing known: no", !BmwRoute().guides());
    /* every pair, from no route and from one that guides */
    for (const bool was : {false, true})
        for (int provider = -1; provider <= 3; provider++)
            for (int state = -1; state <= 3; state++) {
                BmwRoute r;
                if (was) {
                    r.set_provider(0);
                    r.set_state(2);
                }
                const bool before = r.guides();
                r.set_state(state);
                r.set_provider(provider);
                const bool want = provider == 0 && (state == 2 || (state == 1 && was));
                const std::string name = std::string(was ? "from a BMW route" : "from none") + ": state " +
                                         std::to_string(state) + ", provider " + std::to_string(provider) +
                                         (want ? ": yes" : ": no");
                ok(name.c_str(), before == was && r.guides() == want);
            }

    BmwRoute r;
    r.set_provider(0);
    r.set_state(0);
    r.set_state(1);
    ok("a route being planned: not yet", !r.guides());
    r.set_state(2);
    ok("it guides: yes", r.guides());
    r.set_state(1);
    ok("recalculating on the way: still", r.guides());
    r.set_state(2);
    ok("and after", r.guides());
    r.set_state(0);
    ok("the route ended: no", !r.guides());
    r.set_state(1);
    ok("the next one being planned: not yet", !r.guides());

    r.set_state(2);
    r.set_provider(1);
    ok("CarPlay takes over: no", !r.guides());
    r.set_state(1);
    r.set_provider(0);
    ok("CarPlay done while BMW's calculates: not until it guides", !r.guides());
    r.set_state(2);
    ok("then yes", r.guides());
    r.clear();
    ok("the service gone: no", !r.guides() && r.state() == BmwRoute::kUnknown && r.provider() == BmwRoute::kUnknown);
    r.set_state(2);
    ok("back, active, the provider not known: no", !r.guides());
    r.set_provider(0);
    ok("the provider none: yes", r.guides());
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
