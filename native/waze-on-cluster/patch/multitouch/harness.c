/* SPDX-License-Identifier: MIT
 * The multitouch payload's mt_report, the bytes that ship, run on recorded
 * touch sequences (x86-64 Linux; build.sh builds it):
 *   harness <payload.bin> <mt_report offset> <mt_metrics offset> dump|check
 * dump prints every report each sequence sends (to compare two payloads);
 * check also asserts what the iPhone must be told (README.md "Harness").
 * The payload is loaded afresh for each sequence, into read, write and
 * execute memory, as libwocpatch.so maps it; it is position independent.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

struct Contact { unsigned char id, pad; unsigned short x, y, pressure; unsigned gesture; };
struct Event { unsigned time, pad; const struct Contact *begin, *end, *capacity; unsigned source; };
enum { DOWN = 0, UP = 1 };   /* the display's gesture: 0 a finger on the glass, 1 its up */

static unsigned char *image, *payload;
static size_t length;
static unsigned long report_off, metrics_off;
static int check, fails;

static unsigned char reports[256][12];
static int nreports;
static int send_report(void *car, unsigned type, const unsigned char *out, unsigned long n)
{
    (void)car;
    if (type != 1 || n != 12 || nreports == 256) { printf("  bad send: type %u, %lu bytes\n", type, n); fails++; return -1; }
    memcpy(reports[nreports++], out, 12);
    return 0;
}
static void *vtable[0xc0 / 8 + 1];
static void *car_object[1] = { vtable };
static unsigned char sink[0x100];

typedef void (*Report)(void *, const struct Event *);

static void load(void)
{
    memcpy(image, payload, length);
    memset(sink, 0, sizeof sink);
    *(void **)(sink + 0x18) = car_object;
    nreports = 0;
}
static unsigned active(void) { unsigned a; memcpy(&a, image + metrics_off + 36, 4); return a; }

/* one event: n contacts, each { id, x, y, gesture } */
static void event(int n, const int (*c)[4])
{
    struct Contact cs[4];
    for (int i = 0; i < n; i++) {
        memset(&cs[i], 0, sizeof cs[i]);
        cs[i].id = (unsigned char)c[i][0]; cs[i].x = (unsigned short)c[i][1]; cs[i].y = (unsigned short)c[i][2];
        cs[i].gesture = (unsigned)c[i][3];
    }
    struct Event e = { 0, 0, cs, cs + n, cs + n, 0 };
    ((Report)(image + report_off))(sink, &e);
}
#define EV(...) do { const int c_[][4] = { __VA_ARGS__ }; event((int)(sizeof c_ / sizeof *c_), c_); } while (0)
#define EMPTY() event(0, NULL)

static void dump(const char *name)
{
    printf("%s: %d reports, active_contacts %u\n", name, nreports, active());
    for (int i = 0; i < nreports; i++) {
        const unsigned char *r = reports[i];
        printf("  [%d %d %4d,%3d] [%d %d %4d,%3d]\n", r[0], r[1], r[2] | r[3] << 8, r[4] | r[5] << 8,
               r[6], r[7], r[8] | r[9] << 8, r[10] | r[11] << 8);
    }
}
#define CHECK(c, ...) do { if (check && !(c)) { printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

/* transducer t (0 or 1) of report r: touching, x, y */
static int touch(int r, int t) { return reports[r][6 * t + 1]; }
static int rx(int r, int t) { return reports[r][6 * t + 2] | reports[r][6 * t + 3] << 8; }
static int ry(int r, int t) { return reports[r][6 * t + 4] | reports[r][6 * t + 5] << 8; }
static int is(int r, int t, int down, int x, int y) { return r >= 0 && r < nreports && touch(r, t) == down && rx(r, t) == x && ry(r, t) == y; }

int main(int argc, char **argv)
{
    if (argc != 5) { fprintf(stderr, "usage: harness <payload.bin> <mt_report off> <mt_metrics off> dump|check\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    static unsigned char buf[1 << 16];
    length = fread(buf, 1, sizeof buf, f);
    fclose(f);
    payload = buf;
    report_off = strtoul(argv[2], NULL, 0); metrics_off = strtoul(argv[3], NULL, 0);
    check = !strcmp(argv[4], "check");
    if (report_off >= length || metrics_off + 96 > length || memcmp(buf + metrics_off, "MGUMT01", 8)) { fprintf(stderr, "not the payload's offsets\n"); return 2; }
    image = mmap(NULL, 1 << 16, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (image == MAP_FAILED) { perror("mmap"); return 2; }
    vtable[0xc0 / 8] = (void *)send_report;

    /* (c) a tap, then a drag: one finger, transducer 1 */
    load();
    EV({ 1, 300, 200, DOWN }); EV({ 1, 300, 200, UP });
    dump("tap");
    CHECK(nreports == 2 && is(0, 0, 1, 300, 200) && is(1, 0, 0, 300, 200) && !touch(0, 1) && !touch(1, 1) && active() == 0, "a tap: down, then up where it was");
    load();
    EV({ 1, 300, 200, DOWN }); EV({ 1, 320, 210, DOWN }); EV({ 1, 340, 220, DOWN }); EV({ 1, 340, 220, UP });
    dump("drag");
    CHECK(nreports == 4 && is(0, 0, 1, 300, 200) && is(1, 0, 1, 320, 210) && is(2, 0, 1, 340, 220) && is(3, 0, 0, 340, 220)
          && active() == 0, "a drag: each move, then up at its end");

    /* a lift reported where the finger was last down, not where the up event puts it (best-practice.md) */
    load();
    EV({ 1, 300, 200, DOWN }); EV({ 1, 330, 215, DOWN }); EV({ 1, 345, 228, UP });
    dump("lift elsewhere");
    CHECK(nreports == 3 && is(2, 0, 0, 330, 215) && active() == 0, "the up at the last down position 330,215");

    /* (b) a plain pinch with both ups: the first finger's up while the other stays listed, then the other's */
    load();
    EV({ 1, 800, 300, DOWN }); EV({ 1, 800, 300, DOWN }, { 2, 1000, 400, DOWN });
    EV({ 1, 790, 290, DOWN }, { 2, 1010, 410, DOWN }); EV({ 1, 780, 280, DOWN }, { 2, 1020, 420, DOWN });
    EV({ 1, 785, 285, UP }, { 2, 1025, 425, DOWN }); EV({ 2, 1030, 430, DOWN }); EV({ 2, 1030, 430, UP });
    dump("pinch");
    CHECK(nreports == 7 && is(1, 0, 1, 800, 300) && is(1, 1, 1, 1000, 400) && is(2, 0, 1, 790, 290) && is(2, 1, 1, 1010, 410)
          && is(3, 0, 1, 780, 280) && is(3, 1, 1, 1020, 420), "a pinch: both fingers' positions in every report while both are down");
    CHECK(is(4, 0, 0, 780, 280) && is(4, 1, 1, 1025, 425), "the first finger's up at its last down position (not the up event's), the second still down");
    CHECK(is(5, 0, 0, 780, 280) && is(5, 1, 1, 1030, 430) && is(6, 1, 0, 1030, 430) && active() == 0,
          "the second finger keeps transducer 2 after the first lifts (no swap), up at its last position");

    /* (a) the car's sequence (jumpy-findings.md, CAR TEST): two fingers down, the first dropped from the list with no
     * up, the second moves alone, then its up in a one-contact event, and no empty event */
    load();
    EV({ 1, 930, 501, DOWN }); EV({ 1, 930, 501, DOWN }, { 2, 570, 372, DOWN }); EV({ 1, 930, 501, DOWN }, { 2, 573, 372, DOWN });
    int before = nreports;
    EV({ 2, 575, 372, DOWN });
    int dropped = before;
    EV({ 2, 578, 368, DOWN }); EV({ 2, 578, 365, DOWN }); EV({ 2, 578, 365, UP });
    dump("ghost");
    CHECK(is(dropped, 0, 0, 930, 501) && is(dropped, 1, 1, 575, 372),
          "the dropped finger is let go once, not touching, at its last position, as the other moves");
    int one = 1;
    for (int r = dropped; r < nreports - 1; r++) if (touch(r, 0) || !touch(r, 1)) one = 0;
    CHECK(one && is(nreports - 2, 1, 1, 578, 365), "after the drop, the second finger's moves go as one finger, on transducer 2");
    CHECK(is(nreports - 1, 0, 0, 930, 501) && is(nreports - 1, 1, 0, 578, 365) && active() == 0,
          "the hand off the glass: no finger down (active_contacts %u)", active());

    /* (d) a renumbered remaining finger: one finger, then the same finger under another id (mgu-render: "a report of
     * one finger while one is down is that finger, whatever its id") */
    load();
    EV({ 1, 200, 200, DOWN }); EV({ 5, 210, 200, DOWN }); EV({ 5, 220, 200, DOWN }); EV({ 5, 220, 200, UP });
    dump("renumbered");
    CHECK(nreports == 4 && is(0, 0, 1, 200, 200) && is(1, 0, 1, 210, 200) && is(2, 0, 1, 220, 200) && is(3, 0, 0, 220, 200)
          && !touch(1, 1) && !touch(2, 1) && active() == 0, "the renumbered finger goes on as the same finger, no lift between");
    /* after a pinch: the first finger's up, then the remaining one under another id */
    load();
    EV({ 1, 800, 300, DOWN }, { 2, 1000, 400, DOWN }); EV({ 1, 800, 300, UP }, { 2, 1010, 400, DOWN });
    EV({ 7, 1020, 400, DOWN }); EV({ 7, 1030, 400, UP });
    dump("renumbered after a pinch");
    CHECK(nreports == 4 && is(2, 1, 1, 1020, 400) && !touch(2, 0) && is(3, 1, 0, 1020, 400) && active() == 0,
          "the remaining finger renumbered keeps transducer 2, no lift between");

    /* an empty event still lets every finger go (his rule, unchanged) */
    load();
    EV({ 1, 800, 300, DOWN }, { 2, 1000, 400, DOWN }); EMPTY();
    dump("empty");
    CHECK(is(1, 0, 0, 800, 300) && is(1, 1, 0, 1000, 400) && active() == 0, "an empty event: both up where they were");

    if (check) printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
