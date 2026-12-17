# Changelog

## Unreleased

While BMW's own navigation guides a route, the map is off on the cluster and
the HUD, so they show BMW's map and turn box; it comes back a second after
the route ends, and stays away while the route is recalculated, as when a
stop is added. A CarPlay or Android Auto route never hides it. `bmw_route_yield = 0`
keeps the map shown.

Save logs' wifi-power.txt also holds connman's errors when the car's P2P
(wireless CarPlay and Android Auto) fails to start, and the Wi-Fi chip's
failures: a hung or crashed chip, firmware that did not load, commands that
timed out.

Save logs adds wifi-power.txt: connman's lines about powering the car's
Wi-Fi and P2P on and off, and the Internet uplink's about taking and giving
back the car's Wi-Fi, over the current boot. They show when the car switched
its own Wi-Fi off just after starting it, which stops wireless CarPlay.

CarPlay and Android Auto maps skip extra picture conversions above 30 fps
by default and ask the renderer to reduce map traffic on the cluster link.

The shutdown checks for CarPlay and Android Auto run together and wait up to a second for service status. A slow check leaves the other service’s recovery record intact.

The log file on the head unit's flash takes at most 512 bytes a second (64 KB in reserve), so no run of repeated lines can wear it; the journal still gets every line.

Boot recovery's watcher and the journal keeper, which run all the time, are native (Rust): each needs a few MB of memory where it needed about 50, less CPU, and keeps the same files. So are the boot checks that run before CarPlay and Android Auto start, which take milliseconds instead of starting Node.

Experimental, off by default: two-finger touch in CarPlay (pinch and
rotate in CarPlay maps) on CarPlay 22.28.3, with `multitouch = 1` in
features.conf, read at each CarPlay start. It is MareXcodemaster's
idrive7-carplay-multitouch (MIT), applied in CarPlay's memory with the
map patch instead of as a patched copy of CarPlay; with the switch off,
CarPlay gets exactly the edits it had before.
Two-finger touch no longer leaves a finger held down when the centre
screen drops a lifted finger without its lift: that finger is let go at
once, a finger the screen renumbers stays the same finger, and a lift is
sent where the finger was last down. When the screen leaves the last lift
out, the next touch starts where the finger lands, instead of dragging the
map there from where the earlier finger was. The payload is now built from
its source in the repository (`patch/multitouch/`, `make test-multitouch`).
Android Auto started again after a crash keeps touch and iDrive controller input.

A patch stays on through normal drives and the Store's restarts: a start in which CarPlay or Android Auto ran its patch healthy for a minute counts as a good start, with or without a shutdown record and whatever the head unit's clock read, unless a crash restarted the head unit, and a restart the Store asks for never counts. Boot recovery turns a patch off after five failed starts (three for a patch not yet proven on the car), and at CarPlay's second crash it sees in one start (the first for a patch not yet proven). Restart loops are caught: crashes, restart records, and starts that reset before the patch ran a healthy minute.

The cluster map comes back by itself, after a blink of about half a
second, when the phone changes its video stream (for example as a route
starts); before, it could stay black until the cluster was switched off
and on.
CarPlay on the high panel: the patch asks the phone for the cluster map at
30 pictures a second, as Cast does, in place of 60 (`--fps 30`, a default
of patchd's plan, the Patch button, an install and boot recovery); the
centre screen's rate is unchanged, and a CarPlay build without that site
gets the other edits without it. A plan without `--safe` writes the same
safe area as the default (504x380 at 286,0). patchd's status says the
start page, the ShowUI URL, the physical size and the frame rate, so the
app can show `Update needed` on a car on an older setup. The cluster map's
updates go as packed blocks by default (`always_packed = 1`;
`always_packed = 0` in features.conf turns it off). The receive queue keeps
1024 packets, not 4096, about 4 MB less memory held.

CarPlay on the high panel: with nothing typed, the patch (patchd's own
plan, CarPlay's Patch button, an install and boot recovery) asks the phone
for its full cluster page without the arrival-time bar, at Cast's 200x88
mm, with the safe area at the very top of the map (504x380 at 286,0): the
phone's own turn card, small at the top. The options `--start-page`,
`--phys`, `--showui` and `--safe` still override it; the mid panel is
unchanged. The app shows `Update needed` on a car patched before; one press
of Patch plans it. The cluster picture is exact by default
(`tex_level_bits = 0`).

CarPlay: Apple's turn card sits at the top of the cluster map instead of
over its middle, so the road ahead stays in view. The safe area the patch
gives the phone now starts 8 rows below the map's top (504x432 at 286,8,
was 504x368 at 286,72); the width and the bottom are unchanged. A car
patched before shows `Update needed` in the app; one press of CarPlay's
Patch button and a head-unit restart move the card up.
## 0.14.25

When the car's clock is behind the time the deploy tool last wrote the head unit's restart list (the clock was set back, or reset by a battery disconnect), CarPlay starts again after something other than the tool killed it (such as running out of memory), and Android Auto after it ends, instead of staying off until the next start.

## 0.14.24

On cold starts where the head unit's wall clock is set a few seconds into boot, boot recovery waits briefly for the clock before counting the previous start and arming the patch, so normal parked stops with no shutdown record stay recognised and do not remove a working CarPlay or Android Auto patch.

## 0.14.23

The cluster and HUD map flush late paced frames and idle frames on time on iDrive 7 instead of waiting for the next packet to arrive.

## 0.14.22

Maps on the cluster and HUD use less CPU, memory, and flash wear while streaming and idling, with faster HUD and hosted-map scaling, smaller installed binaries, and fixes for mismatched-size frames, hosted-map scaling warnings, and Save logs memory spikes.

## 0.14.21

The cluster and HUD map update with lower latency and less CPU and flash wear, and installing or updating patches runs faster and handles clock jumps more reliably.

## 0.14.20

Android Auto reads the copy of aapd.conf with the cluster geometry in
place of `/etc/aapd.conf` without a change to aapd's code, so an aapd
build whose path to that file looks different is no longer refused.
Android Auto is refused only where a part the map needs is not found;
an aapd build whose place to ask for the map again on reconnect is in a
form the patch does not know is patched without it. A downgrade to an
earlier release leaves Android Auto as it ships until that release plans
its own patch.

## 0.14.19

A car whose cluster coding cannot be read is patched as a car coded 7,
on trial. A car coded otherwise is not patched and its Status says why:
on a cluster coded 9 or 10 CarPlay and Android Auto show the map
themselves (`Built in`; an earlier patch of ours goes back so theirs
takes over), a car coded 0 has no cluster display, and on any other
cluster the map's slot, made for the one coded 7, does not fit. A patch
made for another coding than the car now reads is planned again at the
next head-unit start, and on such a car it goes. After a car software
update replaces CarPlay or aapd, they run as they ship until the next
install or Patch, which drops an earlier release's backup of the
replaced build and patches the new one.

Android Auto is patched on aapd builds without the place where the map
is asked for as the phone sets the cluster display up. There, the map
does not come back after the phone reconnects until a route starts it.

## 0.14.18

On a car not coded for the CarPlay cluster map, a map patch that CarPlay's
Patch button applied with a release before 0.11.0 stays on after updating;
it showed `Not supported on this car` until Patch was pressed again.

A patch stays on when the head unit goes off with no shutdown record (a
power cut, or a switch-off whose record was lost) and stays off 3 minutes
or more, also after a short drive; a patch that keeps the head unit
restarting is still removed. Save logs includes a log of how
each head-unit start was counted, kept across restarts.

## 0.14.17

While the map is not seen (the cluster showing other content in its
slot or the slot locked, the HUD giving way to BMW's lists, or the app
hosting it hiding it, also a cluster theme on a page without the map),
the head unit makes one map picture a second instead of one for every
frame and sends none, and the HUD map is not scaled. The phone's stream is
still decoded, so the map is back with its newest picture the moment it
is seen again; with the cluster-render released with it, that picture is
the first one the cluster draws.

## 0.14.16

A map setting the app saves for one driver profile goes into that
profile's settings only; one made for another driver than the one in use
is not saved. While any driver has own settings, a map setting from an
earlier Maps on cluster is not saved either: update the app. Settings
saved by earlier versions stay as they are.

## 0.14.15

The map service runs in the head unit's slice for standard services, level
with the HMI.

## 0.14.14

Android Auto: Patch, Remove patch, Zoom and the turn card take effect at
the next head-unit start (**Restart head unit**), so Android Auto's
touchscreen and iDrive controller keep working after them. Several can be
changed before that restart; changing one back to what already runs leaves
nothing waiting.

## 0.14.13

The patch and recovery services run in the head unit's slice for standard
services, and the journal keeper in its slice for background work, so none
of them takes CPU time ahead of the HMI.

## 0.14.12

The tests build with the cluster renderer's iDrive 7 log-level handling
left out, as the map feed test does not use it. Nothing changes on the car.

## 0.14.11

The map's frames go to the cluster renderer through shared memory where
the renderer takes them, which takes less CPU for each frame. The receive
and decode threads wait without waking while no stream comes.

## 0.14.10

The tests run at once: `make test` takes about a minute and a half instead
of about 18, with the same checks. Nothing changes on the car.

## 0.14.9

Building from source retries a failed package download and shows its
error.

## 0.14.8

The tests remove their temporary files and stop the processes they start
however a run ends, also when it fails or is interrupted.

## 0.14.7

CarPlay's cluster map works on cars where removing or updating
another CarPlay safe-area tool left `Changed by another tool`; restart the
head unit after updating.

## 0.14.6

Uses about 10 MB less of the head unit's memory: the diagnostic DLT
capture now runs inside the patch service instead of a service of its own.
Boot recovery and the journal keeper stay separate.

## 0.14.5

A cluster theme app that draws with layers only can show the map inside its
theme, under its frame and readouts, with a cluster-render release after 0.8.1. The
map goes back to its own place when the theme hides, ends it or exits.
The map's layer says it is the hosted map, so the theme's frame stays over
it. A host whose place the map cannot be drawn in leaves the map in its
own place. Nothing else changes.

## 0.14.4

The rollback and Android Auto tests pass when run side by side or on a busy
machine, and the rollback test also checks this version as the release it
becomes.

## 0.14.3

The patch checks the places it edits, not the whole file: a carplay or
aapd of a known version whose file differs only elsewhere, as on another
firmware image, gets the cluster map like any other. Save logs shows which
part of such a file differs.
A patch you removed with Remove patch stays removed after a car software
update too, until you press Patch. A version whose patch fails its own
check is not tried again at each head-unit start.

## 0.14.2

Installing or updating turns the CarPlay and Android Auto map patches on
by itself for every car software version it can check, with no Patch press
and no more `Untested version`; a version new to your car is removed again
by itself if the head unit then fails to start. A patch you removed stays
removed.

## 0.14.1

The Wi-Fi band test waits for each sample to finish, so it passes on a
busy machine too.

## 0.14.0

Android Auto: the cluster map starts at every connection, also after you
leave the car and get back in, without a route planned.

## 0.13.0

Android Auto's cluster map patch is applied in aapd's memory each time it
starts, as CarPlay's is: `/usr/bin/aapd` and `/etc/aapd.conf` stay as they
ship. Updating from an earlier version puts the original files back and
keeps the map, your zoom and turn-card settings included.

## 0.12.1

The rollback tests treat 0.11.0 and later as releases that patch CarPlay in
memory.
A map shown inside another app's scene on the cluster appears as soon as
its picture is ready, including when that app shows it again while the map
is still.

## 0.12.0

While another app's content on the cluster asks for upload bandwidth
(cluster-render's `others_fps`), the map runs at the lower frame rate it
asks for and makes no more pictures than that, and goes back to its own
rate when that app hides its content or exits.

## 0.11.0

CarPlay's cluster map patch is applied in CarPlay's memory each time it
starts, and `/usr/bin/carplay` stays as it ships: no write of the system
partition to patch, remove or recover it. Updating from an earlier version
puts the original file back and keeps the map, with at most one head-unit
restart; where CarPlay already runs the earlier patch, none.

## 0.10.12

The diagnostic journal is kept in memory and written to storage only around
failures and at shutdown, which greatly reduces writes to the head unit's
storage.

