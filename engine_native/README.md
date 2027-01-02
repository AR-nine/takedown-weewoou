# Takedown Native for Wii U

This is an experimental, standalone racing prototype. It shares user data with the
[reference port](../README.md) and has its own simulation, renderer and entry
point. Neither the XBE nor a generated game library is linked. The prototype
cannot run the original campaign or reproduce the original Crash 1 event.

## Build and launch

Place the two repositories side by side. Install devkitPPC, wut, elf2rpl and
wuhbtool with devkitPro. In a devkitPro MSYS shell run

```sh
cd takedown-weewoou/engine_native
export PATH="$DEVKITPPC/bin:$DEVKITPRO/tools/bin:$PATH"
make -j2
```

The default output directory is `../../build-native`. The build never writes to
the reference port's packages. Use `make elf` for a link-only check.

| File | Input | Diagnostics |
| --- | --- | --- |
| takedown_native.wuhb | Manual | SD log |
| takedown_native_lan.wuhb | Auto-drive until the first button, trigger or stick input above the dead zone | SD log and XR1 UDP to the receiver PC at 10.10.10.51 port 44052 |

Both packages omit the guest function profiler. Load one WUHB in Cemu, or place
it under `sd:/wiiu/apps/` for Aroma. The Windows helper
`send-wiiu-native.cmd` uses devkitPro Wiiload and targets **the console**
at 10.10.10.119. It sends the LAN package by default. Pass `--release` to
select manual control. Append `--check` to either command to check local files
without connecting. The sender keeps its window open and writes Wiiload output
and the exit code to `send-wiiu-native.log` beside the selected package when
writable. Use `--no-pause` for automation. A detached copy of the script also
checks `%USERPROFILE%\Documents\bur3\build-native`. A ping response does not
confirm that the Aroma plugin accepts TCP connections on port 4299.
To change the network addresses edit the helper and
`core/log.c` respectively. Wiiload only transfers the application.

## Data and coverage

Keep your own extracted data and [prepared cache](../ASSETS.md) under
`sd:/wiiu/apps/takedown_weewoou/`. The application reads them in place.
No game content is bundled. This implementation targets a specific set of
resource layouts. Other regions and revisions have not been tested.

* The C3_V1 loader reads vertices, triangle strips, UVs and material
  groups for 36 sectors from `game/Tracks/US/C3_V1/streamed.dat`. Descriptor
  5 of the C3 route block in `Gamedata.bgd` supplies 1,013 pairs of edge
  indices. Their midpoints, widths and cross slopes define a closed route
  with 6,412 m of horizontal distance. North and South select different
  starting stations. Visibility now uses the nearest point of the XZ
  vertex bounds. Testing the archive origin alone could reject geometry
  less than 840 m away. The unlit BC3 road material in C3 slot 111 now
  draws opaque even when the reflection mask has low alpha. An unsupported route stops loading. Only the header
  of `CRASH1.RWS` is validated. Its original event script is not executed.
* Wheel and wall rays query an 8 m spatial grid of triangles from the
  sector draws. Decals are excluded. Wheel rays use the route elevation to
  select a deck and fall back to the banked BGD surface if there is no hit.
  When the adjacent bands in descriptors 4 and 6 share a road edge, the
  side probes search out to the far edge of the shoulder for a barrier.
  Beyond the last intersection test the BGD boundary limits travel.
  This is a collision proxy built from visible geometry. The original
  game's dedicated collision flags and all traffic paths remain unverified.
* The material table in `static.dat` supplies 167 base textures. The
  loader expands compressed blocks once and treats gloss and opacity
  separately. The renderer draws projected shade and road markings after
  opaque surfaces. Clouds and the reflection map come from `enviro.dat`.
  `game/Data/Global.txd` supplies shadow and smoke sprites through the
  texture cache or a BC3 fallback.
* The tested `game/pveh/` folders contain 67 playable BGV and 40 traffic
  BTV files. The garage cycles through loaded player cars. A race uses
  20 vehicles. The loader assembles separate body panels, paletted paint
  and wheel mounts. The 107 hulls supply face indices and points for
  projected convex overlap tests with vertical rejection. Of the 40 traffic
  models, 32 have both a usable wheel mesh and suspension data. Only these
  enter the traffic pool. Lamps use a bright material. An environment map
  approximates reflections on undamaged body panels and glass.
* The binary file `game/Data/vdb.xml` contains 7,525 indexed values. The
  loader follows the registration order in `sub_00132D10`, builds the
  per-car key and uses the signed shift and signed lookup of `sub_001AF250`.
  Each of the 67 race cars resolves 59 fields, including mass, spring and
  damper coefficients, gear ratios, torque, RPM limits, steering and drift.
  The raw values stay on the SD card. The runtime uses a subset of them.
* The intro uses H264DEC with `wiiu_cache/video/f44bc161.264` and its
  companion `.idx`. Conversion from YUV to RGBA runs on the CPU. Missing
  video leaves the title screen. Audio loops one stereo PCM stream from
  `wiiu_cache/audio/0833f181.pcm` at 44.1 kHz and mixes an engine oscillator
  with `impactfata16` from `game/sound/g_crsh04.awd`. The loader resolves
  the named mono 24 kHz sample and its length from the AWD directory.
  Impact and pause hold the music cursor. Playback resumes at that cursor
  when driving resumes. The full sound bank and playlist are not implemented.

## Controls

Use A to continue, B to go back, and the D-pad or Y to change a selection.
On DRIVE press + on a second controller to toggle two-player mode. For a
single player the GamePad shows a rear view. With two players it shows the
second driver's view.

Steer with the left stick or D-pad. ZR accelerates, ZL brakes, A boosts,
X looks back and + pauses or resumes. B exits a paused race to the menu.
The shared HAL supplies GamePad, Pro, Classic, Remote with Nunchuk and
horizontal Remote input, including its tilt mapping. The game requests
rumble during impacts, slip and boost. The LAN pilot stays off after
manual takeover until relaunch.

## Runtime

* CPU2 advances 20 vehicles at a fixed 1/60 s tick with up to four catch-up
  ticks. The shift thresholds, hold times, torque curve, drive ratios
  and boost kick use the transmission code in `sub_00121560` as a reference.
  Each wheel keeps its own contact and strut history. The remaining force integrator,
  tire slip, boost budget, RPM limiter, race grid and traffic logic are
  approximations. No original per-frame trajectory comparison is available.
* Contacts transfer normal momentum using the two vehicle masses.
  Impact direction and impulse drive a weighted vertex displacement using
  four palette offsets and four weights per skinned vertex. The player can
  steer during slow motion. The impulse model, deformation amplitudes,
  camera timing, steering during impact and debris are local implementations.
  Original Aftertouch, Shunt, Slam and Takedown scoring are not implemented.
  Road Race lasts 150 simulation seconds. Crash Mode ends after one impact.
* CPU1 renders a snapshot while CPU2 works. Solo race and impact redraw the auxiliary camera every second TV frame.
  The HAL checks the retained DRC image identity and redraws on replacement.
  Menus and two-player mode redraw both views every frame. The scan rate
  stays unchanged. The two views reuse the same
  256-byte-aligned meshes and GX2 display lists. The HAL matrix shader
  transforms vertices. Paired Singles project relative positions for
  camera culling. WHB keeps the scan mode selected at boot. On 1080p
  consoles the menu, garage and two-player view use 1920x1080. Solo
  driving, impact and pause use a separate 1280x720 color/depth pair
  in MEM2 with direct TV scan copy. GamePad stays at 854x480. On allocation
  failure the renderer logs `native_target fallback=scan` and retains the
  boot target. An empty `native-720p.flag` at the SD root forces 720p
  throughout the session.
* After a late GX2 swap, the native target waits for the same submitted
  timestamp and yields between retries. A five-second window without
  retirement progress triggers the stall guard if the OS wait returns.
  The engine keeps the HAL's protection against reusing in-flight buffers.
* CPU0 loads the initial resources, streams PCM and feeds AX. The renderer
  uses the existing Wii U HAL and native culling code. No guest memory
  mapping, x86 register dispatcher or NV2A push buffer is needed.

### H264DEC memory

Before InitParam the loader checks the workspace, input and three NV12
buffers with H264DECCheckMemSegmentation when exported by Cafe OS.
On rejection it retains the rejected range during the next allocation
attempt to avoid immediately reusing it. The first retry uses a power of
two larger than the requested length. A failure still falls back to the
title. See the [hardware report](https://github.com/haimbilia/uFlow/blob/main/docs/VIDEO_BUILD.md)
on error 0x01060000. Cemu cannot establish physical placement on a console.
The current player opens only the cached intro.

## Host checks

Run this from `engine_native` with the extracted game path. Use a C11
compiler with SSE on x86 for the optional bit comparisons. Keep assertions
enabled. The test uses the scalar spring path on a PC.

```sh
HAL=../../xboxrecomp-wiiu/wiiu-hal
cc -std=gnu11 -O2 -DTD_HOST -I. -I../src -I"$HAL/include" tools/drive_check.c assets/loader.c physics_ai/contact.c physics_ai/sim.c "$HAL/src/texture_bytes.c" -lm -o ../../build-native/drive_check
../../build-native/drive_check /path/to/game
```

The C3 surface check matched all 1,013 downward probes. Of 2,026 horizontal
probes at a height of 0.40 m, 532 found a barrier inside the route boundary.
The remaining probes used the BGD limit. These counts describe this track.

The test checks hull overlap and separation, eight speed inputs per car,
and a full automated race with impact and music-hold transitions. The 536
bit comparisons cover only the scalar SSE torque multiplier at the branches
around `0012183F` and `00121A00`. They do not establish whole-car equivalence.

## Checking a run

The SD root file `takedown-native.log` is replaced on launch. For a complete
uninterrupted LAN race with the local data installed, run

```sh
python tools/check_run.py /path/to/takedown-native.log
```

The checker requires the state transitions through results, valid asset
counters, both view sizes in race and impact, H264 startup and nonzero AX
delivery without underruns. Timing records are cumulative per mode. FPS
counts frame-loop completions over measured wall time, including waits.
Inspect both Cemu windows as well. Vulkan readback can report zero pixels
on both targets even while the windows show distinct images.

### Differential transmission checks

With the matching local generated C and game executable, run from
`engine_native` on an x86 host with SSE. Set GAME to the extracted folder.
Keep the generated include outside the repository.

```sh
HAL=../../xboxrecomp-wiiu/wiiu-hal
OUT=../../build-native
python tools/reference.py ../../game_recomp/gen/recomp_0011.c "$GAME/default.xbe" "$OUT/reference.inc"
cc -std=gnu11 -O2 -ffp-contract=off -DTD_HOST -DTD_REFERENCE -I"$OUT" -I. -I../src -I"$HAL/include" tools/drive_check.c assets/loader.c physics_ai/contact.c physics_ai/sim.c "$HAL/src/texture_bytes.c" -lm -o "$OUT/drive_check"
"$OUT/drive_check" "$GAME"
```

The test isolates four blocks of `sub_00121560` with local register and
memory fixtures. The reference consumes scalar constants at the original
XBE addresses. It compares output bits over eight inputs per car.

| Original address | Compared output |
| --- | --- |
| 0x00121912 | Engine speed at ESI + 0x54 |
| 0x0012183F and 0x00121A00 | Torque curve multiplier |
| 0x00121A69 | Timed or instantaneous boost multiplier |
| 0x00121AEA through 0x00121B04 | Both updated seed words |

The native caller only supplies timed boost. It derives elapsed time from
the local timer. Register fixtures do not validate that caller, the rest
of the transmission or the live Xbox vehicle layout.

### Steering, drift and suspension reference slices

The same command reads `recomp_0010.c` beside `recomp_0011.c`. Each of
67 cars supplies eight input fixtures. Steering and drift produce 536
comparisons each. The host also checks 536 projected directions and 2,144 cases each for strut travel and force.
These tests target isolated host arithmetic with floating-point contraction
disabled. They do not check a PowerPC trace against an Xbox recording.

* `sub_00132D10` registers the five steering fields at +148..+158 (hex).
  `sub_00134710` copies them to +1378..+1388. The normal branch of
  `sub_0011ECF0` at 0x0011F26A limits the angle and the per-update input
  change. The output at 0x0011F36A uses the sign convention of the original
  X axis. The native adapter mirrors it for the existing scene coordinates.
  Forced steering lock and the full state machine are not ported.
* The active drift branch calls the slide calculation at 0x0011F593.
  The host checks the preceding 0x0011F54C dot product with equivalent
  lane-space inputs. The scale is the cosine of Max Drift Angle from
  +1A0, written to +13D0 by `sub_00134710`. The fixture uses host cos
  for x87 FCOS. The native adapter projects velocity using the local
  hull yaw. It still uses the prototype drift gate and response.
  `sub_00118410` reads independent channels +9C and +A0. The port maps
  these to brake and Xbox B pressure during driving. This mapping has
  not been validated against recorded controller data.
* `sub_00124080` at 0x00124140 clamps spring length to a quarter of rest
  length. The normal timestep path at 0x0012420A computes extension and
  compression rate. At 0x00124288 the game combines spring and damper
  contributions. The native adapter uses the previous length of each
  wheel, discarding stale samples when a vehicle leaves the active set.
  The local mass integrator remains. Tests exclude the special +210
  override and the scaled timestep branch. Runtime wheel hits retain
  triangle elevation and an upward unit normal. A missing hit retains
  the BGD height with a zero normal. The solver currently uses height.

### Source mapping still under investigation

When Data/vdb.xml is beside the XBE, reference.py verifies three keys
registered by `sub_00190430` under Score/Boost/Takedowns. In the tested
data B907FD65 gives a two-second crash wait, EE6A2EEE a one-second
no-slam wait and 640EA714 a 0.1-second no-slam contact minimum. These
values do not establish which participant caused a crash. They are
not used as substitutes for the scoring or camera state machines.

### Camera pitch and attack selection

The host reference test compares the following slices to local generated C.

* `sub_0015E550`, 0x0015E5DC through 0x0015E734 and 0x0015E8B1,
  passed 64/64 normal-clock pitch cases. Race follow uses the vehicle
  forward axis and the spring default registered by `sub_00160840`.
  Camera position, boost FOV, shake and the crash view remain unverified.
* `sub_00194A80`, 0x00194C37 and 0x00194C61 through 0x00194C88,
  passed 64/64 duration and expiry cases. The runtime samples existing
  hull contacts between the five race entrants. Civilian traffic has
  no race slot. The tested database expires an absent contact strictly
  after one second and requires more than 0.1 seconds of contact.
* `sub_00197430`, 0x00197470 through 0x0019752C, passed 192/192
  cases including destination fields +15A8, +15C0 and +15C6.
  These are a timestamp and two flags. The race uses the ordinary
  no-owner branch with native race time and sampled positions.
  The original +5B8 owner event, +134C mode and +18FA exclusion are
  only available as host fixtures. Masks are provisional.
* `sub_00197F90` returned matching types for 256/256 transform pairs
  including all four types. The host oracle uses generated math from
  `sub_000FF160`, `sub_000FF0E0` and `sub_00011640`. It omits feedback
  from `sub_00141700`. The LAN preview uses native body transforms.
* `sub_001989A0`, 0x00198ABF through 0x00198B1A and 0x00198B63
  through 0x00198B81, matched 128/128 flag cases and 16/16 BP lookups.
  The two four-entry arrays are at VDB keys 94CC99C6 and 2D5067AD.
  The inline burning bonus is at 415AAE79. Only the host test supplies
  the burning flag. The LAN preview reports both unmodified alternatives.

`native_candidates` records eligibility at the time of the prototype crash.
The original dispatcher also checks the crash object and +18FA, +1920
and +27D0 before calling `sub_00197680`. Until that state is mapped,
a preview cannot establish the attacking player or an earned score.
The original Aftertouch string comparison at 0x0004DFE0 and the camera
shake registration at 0x001618A3 do not specify per-frame controls.
The existing BGV weights describe mesh influences. They do not specify
the original deformation transforms.

Collision impulses, spin, Takedown/Shunt/Slam rules, BGV deformation,
Aftertouch control, AWD triggering and music transitions have no complete
reference match. Existing experimental paths remain in place.

### Road query budget

A compact index groups driveable triangles by hashed 8 m cell and checks
exact cell coordinates. Precomputed edges and normals occupy 12,061,952
bytes on C3 including the other triangle fields. The original mesh query
remains available if allocation fails. Hit status, height and normal matched
the previous native query bit for bit across 271,484 probes (1,013 stations,
67 vehicles, four wheels). This tests regressions against the port only.

Five LAN timing batches of 4,096 four-wheel queries averaged 9.718 us per
vehicle in Cemu. The slowest batch averaged 13.153 us. Individual worst-case
latency and console performance are unknown.

### Screenshot workflow

Follow [the paired capture rule](../AGENTS.md) for visual and architecture
changes. Capture the final integrated build in a visible Cemu window with
the GamePad window open. Use F12 with screenshot saving enabled. The optional
LAN flag `native-capture.flag` at the SD root extends the DRIVE menu to 25 s
and applies a brief brake and steer input during the test drive.
Remove it for normal runs. From the project root import three TV PNGs with
their GamePad companions and check the gallery.

```sh
python engine_native/tools/gallery.py --menu MENU.png --race RACE.png --crash CRASH.png
python engine_native/tools/gallery.py
```

The importer preserves the original Cemu pixels and rejects wrong dimensions.
