// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* Whether BMW's own route guides (bmw_route.h): every pair of the two
 * fields from each answer before, a route from start to end with a
 * recalculation, a phone taking over, the service gone; a route's end held
 * for kEndHoldMs, with the car's own sequence of a stop added on the way. */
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
    ok("nothing known: no", !BmwRoute().guides(0));
    /* every pair, from no route and from one that guides */
    for (const bool was : {false, true})
        for (int provider = -1; provider <= 3; provider++)
            for (int state = -1; state <= 3; state++) {
                BmwRoute r;
                if (was) {
                    r.set_provider(0, 0);
                    r.set_state(2, 0);
                }
                const bool before = r.guides(0);
                r.set_state(state, 10);
                r.set_provider(provider, 10);
                const bool want = provider == 0 && (state == 2 || (state == 1 && was));
                const bool held = provider == 0 && state == 0 && was;
                const std::string name = std::string(was ? "from a BMW route" : "from none") + ": state " +
                                         std::to_string(state) + ", provider " + std::to_string(provider) +
                                         (want ? ": yes" : held ? ": held, then no" : ": no");
                ok(name.c_str(), before == was && r.guides(10) == (want || held) && (r.end_ms() >= 0) == held &&
                                     r.guides(10 + BmwRoute::kEndHoldMs) == want);
            }

    BmwRoute r;
    int64_t t = 1000;
    r.set_provider(0, t);
    r.set_state(0, t);
    r.set_state(1, t);
    ok("a route being planned: not yet", !r.guides(t));
    r.set_state(2, t);
    ok("it guides: yes", r.guides(t));
    r.set_state(1, t);
    ok("recalculating on the way: still", r.guides(t));
    r.set_state(2, t);
    ok("and after", r.guides(t));
    r.set_state(0, t);
    ok("inactive alone: yes for a second, then no", r.guides(t + 999) && r.end_ms() == t + 1000 && !r.guides(t + 1000));
    r.set_state(1, t += 1000);
    ok("the next one being planned: not yet", !r.guides(t));

    r.set_state(2, t);
    r.set_provider(1, t);
    ok("CarPlay takes over: no", !r.guides(t));
    r.set_state(1, t);
    r.set_provider(0, t);
    ok("CarPlay done while BMW's calculates: not until it guides", !r.guides(t));
    r.set_state(2, t);
    ok("then yes", r.guides(t));
    r.clear();
    ok("the service gone: no", !r.guides(t) && r.state() == BmwRoute::kUnknown && r.provider() == BmwRoute::kUnknown);
    r.set_state(2, t);
    ok("back, active, the provider not known: no", !r.guides(t));
    r.set_provider(0, t);
    ok("the provider none: yes", r.guides(t));

    /* a stop added to the route (the car, 2026-12-17 20:15:54.576 to 58.023) */
    t = 54576;
    r.set_state(0, t);
    r.set_state(1, t);
    bool all = r.guides(t);
    for (int64_t at = t; at <= 58023; at++)
        all = all && r.guides(at);
    r.set_state(2, t = 58023);
    ok("inactive and calculating in the same ms, active 3.4 s later: yes all along", all && r.guides(t) && r.end_ms() < 0);

    r.set_state(0, t);
    const bool held = r.guides(t + 400);
    r.set_provider(1, t += 400);
    ok("inactive, then CarPlay within the second: held until then, no at once", held && !r.guides(t) && r.end_ms() < 0);
    r.set_provider(0, t);
    ok("CarPlay done, nothing of BMW's: no", !r.guides(t));

    r.set_state(2, t);
    r.set_state(0, t);
    r.set_state(1, t + 300);
    r.set_state(0, t += 800);
    ok("inactive, calculating, inactive: no a second after the last", r.guides(t + 999) && !r.guides(t + 1000));

    r.set_state(2, t += 5000);
    r.set_state(0, t);
    const bool first = r.guides(t + 999);
    r.set_state(1, t += 1500);   /* with no guides() asked at the end between */
    ok("calculating 1.5 s after inactive: ended, stays so", first && !r.guides(t) && !r.guides(t + 5000));
    r.set_state(2, t);
    ok("until active", r.guides(t));

    r.set_state(0, t);
    const bool before_gone = r.guides(t + 500);
    r.clear();
    ok("the service gone while its end is held: no at once", before_gone && !r.guides(t + 500) && r.end_ms() < 0);
    r.set_provider(0, t);
    r.set_state(2, t);
    r.set_state(0, t);
    const bool before_unknown = r.guides(t + 500);
    r.set_provider(BmwRoute::kUnknown, t + 500);
    ok("the provider not known while its end is held: no at once", before_unknown && !r.guides(t + 500));
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
