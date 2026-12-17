/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Robert Nisipeanu */
/* The shipped waze-on-cluster.conf against the keys src/main.cpp itself
 * defines: a key it does not define stops the service at its start. */
#include <cstdio>
#include <string>

#include "config.h"

void define_keys(cld::Config *cfg);   /* src/main.cpp */

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

int main()
{
    cld::Config c;
    define_keys(&c);
    std::string err;
    ok("the shipped waze-on-cluster.conf loads", c.load("waze-on-cluster.conf", &err));
    if (!err.empty())
        std::printf("     %s\n", err.c_str());
    ok("map_updates on, always_packed on, at most 30 pictures a second as shipped",
       c.str("map_updates") == "1" && c.str("always_packed") == "1" && c.str("picture_fps") == "30");
    ok("bmw_route_yield on as shipped", c.str("bmw_route_yield") == "1");
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
