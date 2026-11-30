// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
/* A library preloaded after libwocpatch.so, so its constructor runs first:
 * it maps a page at the main program's base + 0x400000, where
 * preload_test.sh's option puts its payload (the payload's address taken). */
#define _GNU_SOURCE
#include <link.h>
#include <sys/mman.h>

static int base_of(struct dl_phdr_info *info, size_t size, void *data) {
    (void)size;
    *(ElfW(Addr) *)data = info->dlpi_addr;
    return 1;
}

__attribute__((constructor)) static void take(void) {
    ElfW(Addr) base = 0;
    dl_iterate_phdr(base_of, &base);
    mmap((void *)(base + 0x400000), 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
}
