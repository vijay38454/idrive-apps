# Changelog

## Unreleased

The log records, second by second, how the connection to the cluster keeps up
with the map's upload and how fast the cluster answers.

Maps on cluster can send just the changed parts of a moving map, share
repeated colours and details within a frame, and restore the sharp picture
in stages when bandwidth is tight.

The renderer reports an invalid upload cap, floor or step at startup so a
typo cannot silently disable the upload limit. An explicit cap of 0 still
means no limit.

The log file on the head unit's flash takes at most 512 bytes a second (64 KB in reserve), so no run of repeated lines can wear it; the journal still gets every line. A display that keeps refusing writes or flushes is logged at most once every 10 s, and the RAMSES lines past 30 a minute are counted in one line with the next line kept.

The turn-card holds stay held while the cluster drops our map for ~2 s just after our own republish (3 s at most), so BMW's turn card no longer blinks in at start-up.
On iDrive 7, the instrument cluster gets new app shaders in bursts of up to 16 and the rest a few at a time, so a theme with many shaders, or the cluster coming back after a restart, no longer stalls it into another restart; an app with up to 16 shaders of its own shows at once.
On iDrive 7, an app whose layers keep making the cluster and the HUD restart is kept off them until the next ignition cycle, and the other apps keep drawing; it gets a `quarantine` event with the reason.

## 0.8.25

When the cluster keeps failing to load the map or HUD (as after the cluster restarts with the head unit), the renderer offers the picture again and reconnects to the cluster, instead of asking again forever with nothing on screen.

## 0.8.24

The remembered upload ceiling is kept per head-unit software version only.

On head-unit software without vsomeip 3 (2019 software), the service stays idle and answers every app with Not supported, instead of failing at each start.

## 0.8.23

On iDrive 7, the HUD map steps aside for all of BMW's HUD pop-ups, not only its lists: calls, apps' pop-ups such as Traffic Camera Information, and the xOffroad and M Drift widgets stay on the HUD while they show, and the map comes back 1.5 s after they go. Keep HUD map over BMW's pop-ups keeps the map shown over them, and on the standard HUD `hud_yield_slots = 0x322` in the local conf gives way to the lists alone.

## 0.8.22

On iDrive 7, the map on the cluster steps aside while the cluster shows BMW's assisted driving view (cruise control, Driving Assistant), as BMW's own map does, and comes back 1.5 s after the view goes. `map_yield_slots =` (empty) in the local conf keeps the map shown under the view.

## 0.8.21

On iDrive 7, the cluster map no longer stays black after a head-unit restart: when BMW's navigation map fails to load into the map area, which makes the cluster hide that area, the map is mapped again and shows.

Test copy 0.8.20-main16: our republish when BMW's navigation wakes behind the map is a setting, `wake_republish` (0 or 1), shipped `0` (off), so the map coming back above handles the black map alone. `wake_republish = 1` in the local settings and a restart of cluster-render turn it back on. The start logs which way it is set; any other value stops the service with the setting named.

When BMW's own navigation wakes while our map is shown (the first Apple or
Google route change after a head-unit start: its navigation joins our
RAMSES client), our map is published again once it is quiet, 4 s after the
first connect at most, at most once in 30 s, logged with
what set it off: until then the KOMBI kept our map and drew nothing. Not
when our map is no longer shown or wanted (the phone gone: BMW's map stays).

The upload cap never goes below 5500 KB/s (`upload_floor_kb_per_s` is now
5500, the same as `upload_kb_per_s`), and a lower ceiling remembered from
earlier drives is no longer used: the file is removed at start. A shown map
the cluster removes within 2 s of our own resend is not counted against the
upload limit. Real removals are still logged as INCIDENT with the cap.

A client can ask for its shown map to be sent whole to the cluster again
while it stays in its slot (the `resend` op, hello `resend 1`): the scene
is published again in place, never released, so BMW's own map cannot take
the slot in between.

After a crash cluster-render restarts without first writing a large core
dump (`LimitCORE=1`, as waze-on-cluster's services have), so the cluster map
comes back sooner. Warnings, errors and INCIDENT lines reach the log file
before the call returns, so a crash right after one still leaves it there;
lines dropped when more than 256 wait for the file are counted in a line of
their own. The TCP send queue is read every 5 s instead of every second
while the map uploads, less work on the render thread.

The guide hold also hides BMW's turn box in its top layout (0x01000314,
shown while a warning disables slots 0x101/0x102): `guide_take_over` is
now `0x01000310,0x01000314`, and 0x01000314 is no longer refused there.
While those slots are disabled the KOMBI shows only content of class 1024
there, so the hold maps a second empty scene of that class in the same
slot (`guide_small_scene_id`, 0x010004f9, added to `scene_ids_allowed`),
beside the first. 0x01000314 is unmapped for it
only once ours is parked and its renderer subscribed 300 ms, and again
1.5 s apart while it is still or again in front, at most 3 times until
ours is shown, so it no longer blinks or stays, and the hold is not given
up or slowed by it: after the warning the middle is clean at once. Without the small scene
0x01000314 is never unmapped. The small scene stays mapped the whole time
the map is shown with the hold allowed, box or not (in 0x103 until the box
is seen, then in the box's slot), so BMW's top layout no longer flashes
when Apple Maps restarts its route; refused or its slot disabled, it is
asked for again when the slot's status changes, never counted as a loss.
When the warning ends, BMW's box (0x01000310) parked beside the hold's
scene is unmapped at once as the first of slots 0x101/0x102 comes back,
before the KOMBI shows it in the middle (it did for ~0.3 s): once per
warning end, not a take-over, never a loss; shown anyway, it is taken
over as before.

With `guide_slots = auto` the hold's own scene no longer follows the box
either: it stays mapped the whole time the map is shown with the hold
allowed (in 0x103 until the box is seen, then in the box's slot; the
first move is not a loss), so when Apple Maps restarts its route the box
comes back parked behind it instead of showing for ~0.2 s in the middle.
Refused before the box is seen, it is asked for again when the slot's
status changes. A hold on a listed slot still follows the box.

The KOMBI removing one of the guide hold's blank scenes no longer lowers
the upload cap or the remembered ceiling: they upload nothing, so the map
keeps 5500 KB/s after a warning instead of being slowed to 5000 and
remembered at 5000 for later drives. The map's removals count as before.

A hold that yields to BMW's own content in its slot (content not in
`guide_take_over`) no longer counts that as a loss, so it no longer gives
up over it. A hold that has given up is asked for again when the target
it follows lets it hold again (Hide BMW's turn box off and on), without a
restart. A hold parked again behind such content, then yielding to it, no
longer counts that as a loss either; parked again behind BMW's turn box
still counts.
No runtime change; build checks guard against timed-wait clock mismatches on iDrive 7.
On iDrive 7, the HUD can be the older HUD's slot 0x373 (seen on a 1 Series F40), set by hand in the local conf: `hud_slot = 0x373`, `hud_size = 480x240`, `hud_yield_slots = 0x371,0x372`. The default stays 0x323.

## 0.8.20

When the cluster's display service goes away while the map or another app's
layers are shown, the log keeps the 30 s before it second by second, as it
does for a removal.

## 0.8.19

Build checks guard against timed-wait clock mismatches on iDrive 7.
On iDrive 7, apps can open windows through every layer on the cluster with the new `cutout` op, so the cluster's own pop-ups (Check Control messages) show through a layout that covers the panel.

## 0.8.18

The cluster keeps every app's layers on screen again on iDrive 7, instead of dropping them about 10 seconds after they appear and showing them again 30 seconds later.

## 0.8.17

Cluster video, text, and scene rendering use less CPU, GPU, and memory while drawing and idling, with smaller installed binaries and fixes for animation cleanup on iDrive 7 and logging/shutdown races.

## 0.8.16

A drive that starts at an upload ceiling remembered from earlier drives writes within that ceiling from the first frame, which keeps the cluster from dropping the map every minute or so.

## 0.8.15

The cluster renderer uses less CPU and memory while drawing and idling, writes logs without stalling frames, and installs a smaller package.

## 0.8.14

A host from layers sent with `hide` and `shown` 0 hides the hosted picture
while its target is on screen with a layer of the app drawn there, rather
than putting it back on its own slot under the app's layers: a cluster
theme on a page without the map widget then has the map shown nowhere,
and Maps on cluster sends no frames for it. Any app's shown host of the
same picture wins over it, on any target. It goes back to its own slot, as
without `hide`, when that target leaves the screen, the app's layers there
all hide, or the host ends. The hello's `host_hide` 1 says the service
takes it.

A video layer's `fresh_ms`: when its target is written again after it was
not, a frame that came before waits up to that long for a newer one, so a
map shown again is drawn with its newest picture first; the target's
other layers are written meanwhile. The hello's
`fresh_ms` 1 says the service takes it.

## 0.8.13

The service runs in the head unit's slice for standard services, level
with the HMI.

## 0.8.12

`--skip` shows a scene file's animation sequence at its end on iDrive 7: at
once in an animation system without a clock of its own, also when nothing
plays in it, and within 250 ms in a real-time one (its last 250 ms play; one
already in its last 250 ms, or ended, is left as it is).

## 0.8.11

Text layers: an app sends a font once (an `r8` atlas and its glyph table)
and then only its strings; the service lays each line out (advances,
kerning, alignment, UTF-8) and draws each glyph as two triangles, so a
line holds up to 256 glyphs (64 by default) instead of 14, a change sends
the string alone, and a frame samples the atlas once for each pixel a
glyph covers. Fonts may be distance fields, sharp at any size. The text
helpers of both clients use them; the hello's `text` 1 says the service
takes them.

## 0.8.10

A scene file's layers can have a band of their own above the file: the
`scene` field `over_order` draws the `overlay` and `alert` layers in passes
from that render order up, while `ambient` and `content` layers stay at
`layers_order`. A file can then draw its own artwork between hosted content
and an overlay. Without the field nothing changes; the hello's `over_order` 1
says the service takes it.

## 0.8.9

On iDrive 7, the service keeps seeing which of its scenes the cluster draws
while the car's DLT logging is off, so a map the cluster stops drawing at a
route's start is asked for again within about 2 seconds instead of staying
black.

A scene file's own animations can be played: the edit line `--play NAME`
starts the animation sequence `NAME` the file was saved with and `--skip
NAME` shows its end at once. In an animation system without a clock of its
own, the service sets its time once a tick, so the play never depends on the
display's clock. These lines are applied once and never kept; the hello's
`scene_anim` 1 says the display can play them.

## 0.8.8

A video layer's frames go to the service through memory both share instead
of through its socket, which takes less CPU for each frame. Clients and
services without it keep sending and taking whole frames on the socket.

With nothing shown, requested or due, the service wakes less often, and on
iDrive 8 it dispatches the cluster's events less often while it offers
nothing. The status file is written only when its text changes.

## 0.8.7

On iDrive 7, a cluster app's finished animations no longer stay in memory
after its session ends: they used to pile up across sessions, a few hundred
KB each, until a later app animated enough to replace them. Once the cluster
has nothing of an app's to show, the service also gives the memory it freed
back to the system, about 1.5 MB after a session.

## 0.8.6

Mesh parts can draw instances on iDrive 7 as shipped: the cluster draws
GLSL ES 3.00 and instanced draws. `instancing = 0` in `cluster-render.conf`
turns them off. On iDrive 8 they stay off unless `id8_instancing = 1`.

## 0.8.5

A text helper for both client libraries: an app sends a font once (from
glyph bitmaps, a monospace grid or a BMFont) and draws strings from it in
effect layers, laid out with the font's advances and kerning, each change
of string under 700 bytes.

Shared values: an app's float or vector that uniforms of several of its
layers and mesh parts follow, set or animated once for all of them, so a
glow, a colour or a level drawn in many places stays in step.

Cube maps: an asset of six square faces that effect layers and mesh parts
sample by direction, for reflections and environment lighting, sent once.

A mesh part can draw lines, a line loop, points or a triangle strip as well
as triangles, and draw its geometry up to 256 times at once (instances),
for gauge ticks, star fields or rows of identical shapes sent once. What
the mesh layers on a target draw is bounded: a part's indices times its
instances, a layer's parts together and every mesh layer on the target.
Effect layers and mesh parts take GLSL ES 3.00 shaders.

Animations can be eased (`ease_in`, `ease_out`, `ease_in_out`) or follow a
smooth curve through their keys, played by the cluster with nothing sent
per frame. A mesh part can follow another part or a pivot that draws
nothing, so one animation moves everything attached to it. On iDrive 7,
replacing or stopping an animation (a needle sent a new value) no longer
makes every animation on the cluster again each time: a replacement sends
its own keys, and only once the replaced and stopped ones' keys outnumber
the live ones' are the live ones made again, a few at a time. Animation keys
go within a share of the upload cap of their own, split between the
targets, so animations and writes never wait on each other, and together
stay within the cap.

## 0.8.4

The cluster map no longer keeps disappearing about 2 seconds after it shows,
which could go on for minutes after a head-unit restart with a cluster theme
installed. The service no longer takes the map down as not drawn while the
car's logging has RAMSES's messages turned off, since it cannot see then
whether the cluster draws it.

The C++ client library sends every repeated map frame to a service without
repeats, also one that comes while the frame before is still being sent;
it used to drop it.

## 0.8.3

Canvases: an app's effect and mesh layers can draw into an off-screen
picture of its own, which its layers on screen then show like an asset.
A canvas can have its own depth and stencil buffer, for masks and depth
tests that never touch the display's, and can be drawn once and kept until
something it shows or samples changes. A canvas drawn every frame is
skipped while nothing shown samples it. The client libraries send canvases
only to a service that takes them.

## 0.8.2

An app that draws the cluster with layers only, such as a cluster theme,
can show another app's picture (Waze's map) inside it with no scene file:
`host` with `into`. The picture is drawn under the app's layers, and goes
back to its own place when the app hides its layers, ends the host
(`unhost`) or exits, or the panel is taken. Of several such apps the one
drawn highest over the picture wins, and an app showing a scene file that
hosts the picture wins over them; the `hosting` event tells each app why it
waits.

## 0.8.1

Effect layers and mesh parts choose how they blend (presets such as
`premultiplied`, `max` and `subtract`, or their own factors and
operations) and which colour channels they write, and a part its depth
test. Assets can be sampled with mipmaps (the service makes the levels of
`rgba8` and `r8` assets; a compressed one brings its own), mirrored, with
each axis wrapped its own way and anisotropically. A shader is at most
64 KB.

## 0.8.0

A layer can ask for upload bandwidth while it is shown (`others_fps`): the
other apps' videos are then written at most that many times a second, 15
at the least, until the layer is hidden or goes or its app exits. The apps
held are told (`fps_cap`).

## 0.7.0

A layer can ask for its target's scene to stay loaded on the cluster while
nothing shows it, so the target appears without loading again when a layer
wants it (`preload`).

