# Takedown Native for Wii U

The `native-engine` branch contains a standalone C racing prototype. It runs
a fixed 60 Hz simulation and draws two views directly in GX2. The original
port remains on `main`. See the [native build and SD setup](engine_native/README.md)
and [asset preparation guide](ASSETS.md). Supply your own extracted data.

## Screenshots

Cemu 2.6, native render targets, January 2, 2027. Open an image for its
original resolution. The GamePad switches to a rear view during solo driving.

| TV (1080p menu, 720p driving and impact) | GamePad · 854×480 |
| --- | --- |
| ![Garage menu on TV](docs/screenshots/tv_menu.png) | ![Garage menu on GamePad](docs/screenshots/gamepad_menu.png) |
| ![Driving on C3](docs/screenshots/tv_race_720p.png) | ![C3 rear view](docs/screenshots/gamepad_rear.png) |
| ![Impact Time](docs/screenshots/tv_crash_720p.png) | ![Rear camera during impact](docs/screenshots/gamepad_crash.png) |
| ![Finish after six impacts](docs/screenshots/tv_finish.png) | ![Finish on GamePad](docs/screenshots/gamepad_finish.png) |

### Xbox and Wii U

| Xbox in xemu | Native build in Cemu |
| --- | --- |
| ![Original Xbox game](docs/screenshots/xbox_reference.png) | ![Native driving](docs/screenshots/tv_race_720p.png) |

The cars and locations differ. These captures illustrate the two builds
and cannot establish visual or physical equivalence.

## Native driving test

The C3 route uses 1,013 cross sections from `Gamedata.bgd` and 36 rendered
sectors with 167 material textures. The engine loads 107 vehicle hulls and
looks up 59 physics values per selectable car in the player's binary
`Data/vdb.xml`. Four wheel probes follow the road. Collision impulses drive
weighted body deformation and trigger an impact sound from the AWD bank.

The [implementation notes and checks](engine_native/README.md) distinguish
the recovered transmission calculations from the custom handling, traffic,
collision response and camera. The original campaign, Crash 1 script and
Takedown rules remain incomplete.

### Original code coverage

| Original function | Scope | In the race |
| --- | --- | --- |
| `sub_00132D10`, `sub_001AF250` | Property registration order and lookup | Yes |
| `sub_00134710` | Field mapping for steering and both axles | Used as layout reference |
| `sub_00121560` | Four transmission blocks | Yes, timed boost branch |
| `sub_0011ECF0` | 0x0011F26A and 0x0011F33B ordinary steering | Yes |
| `sub_0011ECF0` | 0x0011F593 slide target | Yes, local lane inputs |
| `sub_00124080` | 0x00124140 length stop, 0x0012420A travel and 0x00124288 force | Yes, local integrator |
| `sub_0015E550` | Normal-clock camera pitch | Yes, solo race follow view |
| `sub_00194A80` | Pair contact timers | Ordinary racer contacts |
| `sub_00197430` | Candidate selection and timestamp/flag writes | No-Slam branch only |
| `sub_00197F90` | Four geometric attack types | LAN diagnostics only |
| `sub_001989A0` | Slam BP lookup and flag tests | LAN preview, flag tested on host |

The second crash in the capture demonstrates the distinction. The car
in contact was slot 2. The prior contact history identified slot 1 as a
candidate. The preview for that pair read 50 normal or 80 Super Slam
points from the database. The prototype does not award either amount.
See [attack checks and limitations](engine_native/README.md#camera-pitch-and-attack-selection).

The [host checks](engine_native/README.md#steering-drift-and-suspension-reference-slices)
matched 536 steering cases, 536 slide targets, 536 projected directions,
2,144 wheel motion cases and 2,144 force cases. All 1,013 C3 route probes
returned upward unit normals. The active wheel rays query rendered triangles.
Original collision flags, vehicle impulses, Takedown scoring, deformation,
follow camera, drift transitions and Aftertouch still lack equivalent
end-to-end implementations.

### Verified transmission blocks

The host differential check compared four blocks of `sub_00121560` against
the locally generated C for 67 cars and eight inputs each. All 2,144 block
comparisons passed. They cover engine speed slew (0x00121912), the torque
curve (0x0012183F and 0x00121A00), boost multiplier (0x00121A69) and seed
updates (0x00121AEA). They do not verify the whole transmission, full steering state machine,
suspension, collisions, camera or Aftertouch. See the [reference test](engine_native/README.md#differential-transmission-checks).

### Cemu 2.6 verification

The January 2, 2027 visible Vulkan LAN run finished with six impacts,
36 sectors, no logged GX2 fence waits and no AX underruns. All four
wheels hit the mesh at tick 190 (boost) and 379 (turn under braking).

| Mode | Frames | Mean FPS | Mean frame time |
| --- | ---: | ---: | ---: |
| Menu | 1,484 | 59.32 | 16.858 ms |
| Garage | 101 | 59.93 | 16.687 ms |
| Driving | 8,410 | 59.94 | 16.684 ms |
| Impact | 589 | 59.78 | 16.727 ms |

The last sampled counters show 8,880 TV draws and 4,440 rear draws.
The rear camera averaged about 30 updates per second. Four-wheel
queries averaged 9.718 microseconds per vehicle. The internal pixel
probe returned zeros. The menu, driving, impact and finish pairs above
are unmodified Cemu F12 captures from this run.

This is an emulator result. The preceding build measured 30.92 FPS
driving and 31.23 FPS during impacts on Wii U. This build has not yet
been timed on hardware.

## Reference port

Experimental, unofficial Wii U port launcher for Burnout 3: Takedown. This repository contains build glue and game-specific native hooks only. It links the external [xboxrecomp-wiiu](https://github.com/AR-nine/xboxrecomp-wiiu) runtime (tested in Cemu with 22f3bb3). No disc, game executable, generated game code, keys or runtime sources are distributed here. Keep all generated sources, binaries, logs and analysis files private. The Git ignore list allows only reviewed paths.

## Native renderer and two-screen validation

The port checks all four material stages together and forwards mesh
arguments in one validated stack window. The runtime can process adjacent
native records together. World and vehicle topology have separate caches.
Reusing a resident mesh requires matching source bytes and dense indices.
A hit avoids building another 32-byte vertex stream. Both screens share
immutable geometry until the frame fence. Unsupported draws still have
the checked fallback.

Use the visible LAN race log and the reports from the same build.

```powershell
python tools/report_routes.py race.log
python tools/check_release.py reports race.log --latte --native --packets
```

The native check requires measured increases in early cache hits, index
reuse and CPU1 snapshots during the race. The Latte check samples the
alternating rear view. Physical controller coverage is separate.

### Shared sector commands and native timings (Cemu 2.6, run 10027)

The LAN pilot drove three runs on crash1.rws. The first two selection
policies measured 5.75 and 5.90 FPS over the first 1200 race frames.
The final policy keeps streams below 192 vertices in the shared frame
arena. A larger eligible mesh is cached when it is first submitted.
CPU1 records an indexed draw for reuse by the TV and rear cameras.
Earlier runs, including 9914, are historical comparisons. Traffic and
impact duration can vary. This is local emulator telemetry.

| Measurement | 9914 | 10027 |
| --- | ---: | ---: |
| FPS within the first 1200 race frames | 6.27 | 6.34 |
| Impact intervals, FPS | 6.48 | 5.73 |
| Guest CPU, ms/frame | 62.23 | 50.21 |
| NV2A, ms/frame | 84.34 | 95.27 |
| Vertex unpack, ms/frame | 29.94 | 42.92 |
| Vertex submission, ms/frame | 33.69 | 32.46 |
| GX2, ms/frame | 38.72 | 36.83 |
| Scalar methods over 1980 flips | 24,890,783 | 23,569,986 |
| Tagged meshes over 1980 flips | 1,933,063 | 1,867,238 |

The five CPU timers use samples inside the first 1200-frame window.
Unpack and submission are included in NV2A. Impact FPS uses all
emitter-active intervals after race frame 300. Race-wide texture
preparation was 14.23 ms/frame, including 3.30 ms binding. The higher
unpack cost and lower impact FPS remain open performance regressions.

Run 10027 covered flips 3060–5100 with 1,922,182 tagged meshes, zero
scalar draw completions and zero legacy indexed meshes. It reached
5106 presentations and 302,710,011 accepted methods from launch.
There were no rejected methods, render errors, drops, queue overflows
or AX underruns. Both camera exits resumed the radio. Active playback
samples reached 1.000x. TV was 1280x720 and the 854x480 rear view had
sky and traffic. Physical controllers and console timing still need
separate validation.

Native material and draw wrappers retain ordered NV2A methods and
fallback. Latte transforms eligible expanded particle vertices. Particle
motion still runs on CPU. Scene traversal, physics, collisions and traffic
use optimized portions of the existing native implementations. This
release does not replace the entire simulation or the command processor.
The five td_intervals counters are inclusive. Driver time includes
work and synchronization, and overlaps rendering. Do not add these
durations or interpret guest_wait_us as idle CPU time.

The 16 visible Cemu suites passed 22,830 checks. The indexed suite
reported zero mismatches across 9352 checks. Synthetic tests cover
512 MiB pressure, repeated allocation, hotplug and XID rumble.
The live race reported only hc=0. From the port directory run

```powershell
python tools/check_release.py reports race.log --native --latte --packets --resident
python tools/check_packages.py ../build-td-port --published ../build-takedown
```

The second command verifies both published RPX and WUHB files against
the local build, including section CRCs. Both ship with Top-10 disabled.
Only the LAN build includes the pilot and manual takeover.

### Packet submissions on Cemu 2.6 (run 9914)

The release check with `--packets` requires at least 1,980 race flips,
a sample every 60 flips from boot, both complete and split work,
and zero scalar ENDs or replayed indexed meshes. Use the full local log.
UDP gaps make it unsuitable for this check. From the runtime repository
run `python tools/profile_draws.py race.log --race --frames 1980` for a
breakdown of any remaining scalar ENDs.

| Two 1,980-flip windows | 9814 | 9914 |
| --- | ---: | ---: |
| Scalar ENDs | 157,198 | 0 |
| Legacy indexed meshes | 0 | 0 |
| Tagged meshes | 2,020,081 | 1,933,063 |
| FPS within first 1,200 race frames | 7.47 | 6.27 |
| Impact FPS | 7.51 | 6.48 |
| Vertex submission, ms/frame in first window | 30.51 | 33.69 |
| GX2, ms/frame in first window | 33.44 | 38.72 |

Flips 3180–5160 in 9914 included 52,224 strip, 21,688 triangle,
10,034 quad and 3,494 line groups, plus 931 split submissions (40 with
shader 0x61). Empty pairs (63,434) generated no raster work. Points
were independently observed by the GX2 shader checks. Fans were covered
by the connected test. The 157,198 figure in the older log includes empty
pairs. That log has no per-layout breakdown. A separate instrumented
baseline (9900) counted 160,865 ENDs including 35,268 empty pairs.
Writer hints are diagnostic only because FIFO addresses can be reused.

The packet sink consumes validated draw ranges on CPU1. NV2A still
parses the FIFO and handles state, including 24,890,783 scalar methods in
this interval. Zero scalar ENDs does not imply zero NV2A time or complete
engine-level interception. Race trajectories and impact timing vary.
9914 did not meet the 18 ms submission or 22 ms GX2 targets.

The accepted run reached 5,191 presented frames and 289,370,363 accepted
NV2A methods with no rejections, render errors, drops or AX underruns.
Impact intervals covered 1,208 frames. Post-impact intervals averaged
7.03 FPS. TV at 1280×720, the rear 854×480 scene with sky and radio
resumption passed. An earlier attempt (9914a) had one queue overflow and
did not demonstrate radio resumption. The release check rejected it.
All 16 visible Cemu suites passed 22,800 checks, including 18 differential
draw cases, 512 MiB MEM2 pressure, forced RGBA8 and virtual OHCI ports.
Only hc=0 reported during the game. No console FPS claim is made.

### Cemu 2.6 results for run 9814

| Metric | Previous 4,388-frame run | New 5,487-frame run |
| --- | ---: | ---: |
| Heartbeat FPS within the first 1,200 race frames | 7.22 | 7.47 |
| Profiled frames within that window | 1,138 | 1,129 |
| Vertex unpack, ms/frame | 41.70 | 29.30 |
| Vertex submission, ms/frame | 27.39 | 30.51 |
| NV2A, ms/frame | 87.92 | 79.42 |
| GX2, ms/frame | 32.02 | 33.44 |
| Guest, ms/frame | 39.27 | 41.17 |

These counters overlap. Collision timing varied across runs. Another
baseline run reached 6.78 FPS. New impact intervals averaged 7.51 FPS
over 1,227 frames. Race sample deltas included 81,879 early resident
hits, 819,729 remap hits and 1,435 CPU1 snapshots. There were 2,020,081
tagged meshes and no legacy indexed meshes between flips 3480 and 5460.
The ordered reader still handled 157,198 scalar draws. Console timings
require a separate measurement.

All 16 contract suites passed 22,572 checks, including the 512 MiB MEM2
reservation and forced RGBA8 tests. The runtime suite passed separately
after correcting the expected totals for eight additional 32-byte
submissions (42 accepted buffers, 762 methods). The visible Cemu run
recorded 296,219,036 accepted NV2A methods, zero rejections, zero render
errors, zero dropped frames and zero AX underruns.

## Two controllers

Pair the remote with Wii U. With GamePad connected it remains
player one, and a Classic / Classic Pro, Nunchuk, sideways Wii Remote or
Pro Controller on any KPAD channel can use XID 1. In single view the remote
also drives player one after 350 ms without GamePad input. Two-view mode
keeps the latches independent. Physical input permanently cancels the LAN
pilot for that run. The release package has manual control from boot.

Check a single boot log for `xid_sources` with a nonzero `kpad_mask`,
`xid_connected hc=1` and `xid_input hc=1`. These show the physical
source, USB attachment and a guest transfer in that order. A neutral
report still counts. Verify independent input in the two-player menu
on hardware. USB attachment alone does not force a split view.

## Reproducing a two-screen timing run

Use a normal visible Cemu session and the LAN build. Wait for a race,
a collision and resumption of the radio. Keep the per-run log separate
from hardware measurements. From the port directory run

```powershell
python tools/report_routes.py race.log
python tools/race_profile.py race.log --phases-only --impact-only
python tools/check_release.py reports race.log
```

Supply the actual reports directory and race log paths. A profiling build uses
`--impact-only` without `--phases-only`. The timing window begins after
the first point draw and ends at the camera-exit event. The frame checker
instead groups heartbeat intervals by the change in the effects counter.
A spark by itself cannot establish an impact-camera transition.

The hot-path updates cover prebound sector and vehicle streams, packed HUD
records and signed ordering of collision endpoints. The short records still
share DMA ordering with Kelvin state and exceptional draws. The native
helpers cover parts of the contact, route and force calculations. Virtual
callbacks, general physics, voice scheduling and unsupported rendering
states still use the existing runtime. The direct SFX mixer has a linear
unit-rate loop. Music cache policy is unchanged.

### Cemu 2.6, 2 January 2027

The visible LAN session (9729) reached 4,388 presentations, with
192,188,092 accepted NV2A methods and zero rejections, render errors,
dropped frames or AX underruns. TV output was 1280×720 and the rear
camera was 854×480 with sky and vehicles. The rear image looked darker.
The camera exited IMPACT TIME and radio playback advanced afterwards.
H264DEC started six times. No video fallback was logged. Physical
KPAD input was absent during this run.

Across the first 1,200 race frames the heartbeat rate was 7.22 FPS
versus 7.18 in session 9512. The first point draw occurred at different
times, so this small difference is inconclusive. Over flips 3120–4380
the route report measured Guest CPU 39.76 ms, NV2A 87.31 ms (vertex
unpack 40.75 ms and submission 27.38 ms) and GX2 32.31 ms per frame.
It counted 1,274,695 tagged meshes, zero legacy meshes and 74,602
scalar draws. The native path still uses the ordered command reader.

All 16 Cemu suites passed 22,379 checks (9731), including the 512 MiB
MEM2 hold, RGBA8 chains and two signed endpoint functions with eight
differential cases each. The additional `--latte` sampling check failed
on 9729. The rear view was refreshed on odd frames while the 60-frame
samples reported zero rear vertices. The earlier 9716 run covered the
rear shader. The sampled result for 9729 remains unverified. Physical
USB enumeration and Espresso timing require a new Wii U measurement.

## Which commands still use NV2A?

Use the full local log from one boot. The second command requires two
controllers. UDP captures may lack individual messages.

```sh
python tools/report_routes.py xr-default-main.log --sites
python tools/report_routes.py xr-default-main.log --require-pair
```

The report lists scalar offsets and packet starts with their first observed
length. It uses counter differences between the first and last sampled
flips after pilot phase 6 or across the capture when phase 6 is absent.
Profile intervals are weighted by frame count.

| Entry or pass | Fast path | Remaining device work |
| --- | --- | --- |
| `001D7040` | Skip a clean material bind when cached units agree | Dirty texture, blend, depth, scissor and shader state |
| `001D7D10` and selected atomic callbacks | Validated indexed sectors and vehicles | Buffer refill, fences and unknown callers |
| `001D7D30` | Prepared array draws before the D3D wrapper | Unsupported layouts and pending state |
| `0034FD80` and points | Packed inline strips, HUD and particle centres | Irregular payloads, Z-pass reports and ordering |
| Glass and body `0x61` | Shared topology with independent vertex data and rear replay | Exact translucent glass shading and reflection updates |

Tagged records still travel in order alongside guest packets. Folded
batches start as ordinary guest commands. Neither count implies a complete
NV2A bypass. The GPU reads stable attribute snapshots because the game
can overwrite its streams while the other core is still rendering.
Large opaque meshes qualify for the resident cache. Small draws share
the arena to avoid switching the attribute buffer on each strip.

## Cemu 2.6 validation, run 9512

All 22,070 checks passed in 16 suites. The contract run covered both
emulated USB controllers, a 512 MiB MEM2 reserve and RGBA8 mip chains.
Only a GamePad was present in the separate race profile. Physical two-player
input still needs a Wii U test. Both RPX files passed section CRC checks.
Top-10 was disabled in both packages and only the LAN build included the pilot.

The race reached 4,234 presented frames overall with 224,398,763 NV2A
methods accepted. The log checks covered 1280x720 TV, 854x480 rear
output with sky, collisions and radio recovery. No rejected methods,
render errors, dropped frames or AX underruns were reported. These
checks cannot establish the appearance of glass or controller response.

Across the first 1,200 race frames, the heartbeat rate fell from 8.44 FPS
in run 9323 to 7.18 FPS. The entire new race window averaged 6.87 FPS.
This is a performance regression in Cemu. The runs had different traffic
and impact timing. There is no measurement on Espresso for this build.

| Phase | Frame-weighted Cemu time |
| --- | ---: |
| Guest | 44.77 ms |
| NV2A total | 90.45 ms |
| Vertex unpack / submit | 38.79 / 30.86 ms |
| Packet parse / state | 12.10 / 5.96 ms |
| GX2 total / target | 30.67 / 2.50 ms |
| Other GX2 work | 24.72 ms |
| TV residual / DRC / scanout / finish | 17.55 / 2.49 / 4.62 / 0.06 ms |

Between sampled flips 2,880 and 4,200 the runtime consumed 1,294,675 tagged
meshes and 56,762 tagged batches. It also folded 37,935 legacy batches and
processed 93,223 scalar ENDs. State and payload processing remains substantial.
The timing rows include nested phases and must not be added together.

## Latte projection in Cemu 2.6

The runtime projects eligible scene, screen and particle vertices on Latte. The TV and rear camera reuse the same particle coordinates. To verify the paths, use the complete local runtime log from an autopilot run with collisions and a radio restart. UDP logs can omit samples.

```sh
python tools/check_geometry.py xr-default-main.log --mode final --dual --resume --frustum --wave2 --sky --stop-progress --latte
```

Run 9323 passed 21,998 checks across 16 suites including the 512 MiB MEM2 reserve and forced RGBA8 cases. The race run presented 5,225 frames overall and accepted 272,256,800 NV2A methods with zero rejections. All 32 sampled race frames reported zero CPU matrix draws. The log shows all four GPU paths, vertex and pixel uniform reuse, 1280×720 TV output and an 854×480 rear pass with sky. These checks do not establish visual parity.

The race averaged 9.17 FPS from the first phase 6 heartbeat to the final heartbeat, compared with 9.59 FPS in run 9311. The mean GX2 time rose from 14.9 to 27.8 ms. The two runs differed in duration and collision timing. A speedup on Wii U remains unverified.

## Native scene and contact routines

The dispatch table in `tools/specialize.py` now covers 58 entries. The
latest 28 use the same guest ABI as their translated counterparts.

| Module in `src/native/` | New entries | Work |
| --- | ---: | --- |
| `math/scene_vectors.h` | 12 | Lengths, quaternion and frame transforms, vector updates and strided callbacks |
| `physics/contact_vectors.h` | 10 | Contact state, tangent velocity, bounds and sweep endpoints |
| `physics/sweep_sort.h` | 2 | Partitioning and sorting short endpoint runs |
| `graphics/quad_packets.h` | 4 | Three rectangle command variants and list removal |

The sort fast path requires eight-byte endpoints and comparator
`00110AD0`. It checks the entire RAM span before accessing rows directly.
Other comparators and unsupported layouts use the translated sort.
Equal keys keep the guest comparator's ordering, including its unusual
nonzero result for ties.

The Cemu differential fixture compares guest memory, stack, thread
state and CPU registers against the translated routines. The 28 entries
add 264 comparisons, eight per entry plus 40 additional sort cases with
up to 1,489 records. Callbacks outside the tested group use test doubles.

## Validation on Cemu 2.6

Run 9311 passed 21,952 checks in 16 suites with the 512 MiB MEM2
reservation and RGBA8 coverage. Both packages passed all 25 RPX section
checks. Reopening `crash1.rws` while driving now keeps the LAN pilot in
drive mode. The release build uses manual input. Both disable Top-10.

The LAN run reached 5,068 presentations and 230,142,579 accepted NV2A
methods with zero rejects. Music resumed after the impact camera and
all 12 rear probes included sky. The race averaged 9.59 FPS (11.07
before the first point draw and 8.59 from then on). Traffic and impact
timing vary between runs. These results do not establish a hardware
speedup.

### Earlier baseline

Run 9227 passed 21,684 checks across 16 suites. Both packages passed
25 RPX section checks each. The adapter suite held 512 MiB of MEM2.
The stop fixture exercises handle 0068. After 50 ms the blocking stop
path rechecks a single voice, its mapping, object flags and zero state
before clearing the pending bit. It leaves active or reassigned voices
alone. This requires the matching core and port.

In the LAN drive with Top-10 off, presentation reached 5,040 with
210,490,175 NV2A methods accepted, zero rejects, render errors, dropped
frames or AX underruns. No td_stop_wait or apu_stop_wait was logged.
The stop condition itself was exercised by the synthetic fixture. Radio
resumed after the impact camera. All 12 rear probes included sky in the
frustum, six before and six after the first point draw.

The race averaged 9.49 FPS between sampled heartbeats, including the
start. The table groups intervals after the first 300 race frames by
emitter activity. Timings are milliseconds per frame in Cemu, with
Top-10 disabled. Timing categories overlap. Retest on Espresso before
drawing hardware conclusions.

| Phase | Frames | FPS | Guest CPU | NV2A | Unpack | Submit | GX2 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Drive | 330 | 8.82 | 40.42 | 56.15 | 23.74 | 15.90 | 17.18 |
| Emitter active | 554 | 9.02 | 54.42 | 46.67 | 17.56 | 15.36 | 11.09 |
| After | 201 | 8.61 | 53.83 | 45.90 | 18.24 | 13.82 | 14.86 |

Run 9225 enabled Top-10 for profiling only. Across 1,003 race frames in complete
windows the two GPU submission and synchronization sites 00351A30 and
00351BD0 reported 58.07 ms per frame together. That includes waiting and
overlaps NV2A work. The contact comparator 00110AD0 appeared 2,784,025
times. The new endpoint sorter inlines that comparison and retains the
generic path for other callbacks. Use the following commands on
separate local logs for profile and release-policy checks.

```sh
python tools/race_profile.py profile.log --frames 1000
python tools/race_profile.py profile.log --after-impact --frames 200
python tools/check_geometry.py lan.log --mode final --dual --frustum --sky --resume --wave2 --stop-progress
```

The following native entries each passed eight synthetic comparisons
against the local translation, including registers and guest scratch.

| Entry | Operation |
| --- | --- |
| 00011610, 000115C0 | Scale force and contact vectors, including overlapping outputs |
| 000FF160 | Normalize directions and evaluate their angle |
| 00108F90, 00109040 | Transpose and multiply contact bases |
| 001A6860 | Advance a directional traffic cursor |
| 001A6610, 001A4150 | Check route bounds and directional eligibility |
| 00110AD0 | Compare contact entries including unordered inputs |

These kernels cover portions of the vehicle, contact and route updates.
The full simulation and AI still use generated code. Sector, vehicle and
inline paths share compact native packets with the runtime. Device state
changes and unsupported draws still use NV2A.

## Rear sky and race profiling

The auxiliary camera now requests a separate 854×480 scene with an
atmosphere pass. The TV keeps the 1280×720 projection. To validate a
LAN run with a collision, use the following command.

```sh
python tools/check_geometry.py xr-default-main.log --mode final --dual --frustum --sky --wave2
```

The sky check requires a retained atmosphere source and a sampled dome
vertex inside the DRC frustum. In Cemu run 9158 all 14 samples met this
condition, including 10 after the first particle event. This is a
geometry check. Verify appearance on the physical GamePad separately.

### Scope of native execution

Direct edges between audited dispatchers reuse their current CPU
context. Guest-visible stack writes, callback boundaries and public
entry points remain. The XZ cone test uses paired products for rear
visibility. The main frustum still uses its existing plane tests.
Vehicle, track, particle and HUD work uses compact draw records with
the external runtime. Material changes, unsupported draws and some
postprocessing still pass through Kelvin. The engine still generates
commands for those cases.

| Guest entry | Native work |
| --- | --- |
| 00121C00 | Two cross products for chassis orientation with a normalization callback |
| 000FF0E0 | Clamped vehicle direction dot product |
| 0010ABC0 | Squared separation gate before detailed pair testing |
| 0010A9D0 | Assemble both contact frames and call the native separation gate |
| 001A75A0 | Traverse a linked traffic group and unwind in reverse order |

Each entry has eight synthetic comparisons against the local generated
code with deterministic external callbacks. The cone projection has
eight paired versus scalar comparisons. These tests cover the listed
operations. Engine and tyre simulation, mesh intersection, response
and deformation, route planning and AI still use guest code beyond
these boundaries.

### Timing

Use `python tools/race_profile.py LOG` for a temporary Top-10 capture
or add `--phases-only` for normal builds. In run 9102 the largest
reported sites across 1,667 frames were 00351A30 and 00351BD0, which
access the graphics device. Their time includes synchronization.
The report sums only windows in which a function made the Top-10.

| Cemu interval averages in ms | 9034 (1,009 frames) | 9158 (1,001 frames) |
| --- | ---: | ---: |
| Guest | 61.93 | 54.07 |
| NV2A total | 58.02 | 47.65 |
| Vertex submission within NV2A | 26.02 | 17.77 |
| GX2 | 28.17 | 27.82 |

These are complete reporting windows with profiling of individual
guest functions disabled. Traffic and crash timing vary across runs.
Over the entire race portion, the two runs averaged 8.27 and 8.29 FPS.
The repeat with the same LAN binary (9116) averaged 9.20 FPS over the
race portion, with 7.53 FPS in emitter-active intervals after race
frame 300. The first 1,005 profiled frames averaged 61.58 ms guest,
46.76 ms NV2A, 17.78 ms vertex submission and 25.99 ms GX2.
All 12 sampled rear passes included the sky, eight after first impact.
The 4,698 presentations had no dropped frames, render errors or NV2A
rejections. No physical console speedup is inferred from these numbers.

Regression 9116 passed 21,559 checks across 16 suites including the
512 MiB MEM2 reservation. Both RPX files passed 25 CRC checks and
matched their WUHB payloads. Top-10 is off in both packages. Only LAN
includes the automatic driver with permanent manual takeover per run.

## Second wave of native paths

Cemu run 9033 passed all 21,511 checks in the 16 local contract suites.
The graphics and PCM tests each held back 512 MiB of MEM2. Both WUHB
packages embedded the matching RPX and passed all 25 section CRCs.
Top-10 is off in both. Only the LAN package contains the diagnostic
driver and its permanent manual takeover for the current launch.

The secondary rigid draw at 000327F0 joins the direct submission table.
A clean device can use the compact native packet. The runtime still
processes NV2A state, fallback draws and guest-recorded lists.
The HAL handles eligible projected effects directly in the arena and
uses the existing Kelvin GPU lighting path for rigid reflective surfaces
with an identity palette. Only the final HUD composite and eligible
inline batches use the accelerated UI paths. Neither the entire HUD nor
all lighting, lens flare, skidmark and shadow passes bypass the guest.

The native damage-pivot pair 001295B0 and 000116E0 and the reward
and Boost pair 00192D20 and 0017A530 have eight comparison cases each.
Full deformation, detached-body dynamics, Boost spending, tyre grip and
slipstream remain outside these hooks. The specializer checks that CMake
selects every patched compilation unit before building.

For two players, connect the GamePad and a second controller on KPAD
channel zero. The GamePad supplies the first logical controller. The
second uses a Pro Controller, Classic Controller or supported remote.
Choose the game's horizontal split mode. With recognized complementary
viewports, TV shows player one and DRC shows player two. This scales
two portions of the same resolved image to the displays. It does not
render two independent full-resolution scenes. The Cemu contracts
simulate the bands, USB attachment and rumble reports. Visual two-player
play, physical rumble and full World Tour save recovery still need
hardware testing.

For run 9033 on the local Cemu 2.6 Vulkan profile, the LAN pilot
entered the standard race on `crash1.rws`. The intervals below use
`tools/check_geometry.py LOG --mode final --dual --frustum --resume --wave2`.
They start 300 frames into the race and classify heartbeat windows by
impact emitter activity. They do not represent separate game modes.

| Phase | Frames | FPS | Guest ms | NV2A ms | GX2 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Driving | 174 | 8.52 | 38.12 | 61.12 | 33.44 |
| Impact | 1,093 | 6.75 | 80.16 | 58.68 | 25.02 |
| After impact | 137 | 9.64 | 46.45 | 46.47 | 26.30 |

The entire measured race averaged 7.62 FPS across 1,701 presentations.
NV2A accepted 276,926,509 commands with zero rejections. The last
direct submission sample reported 1,753,088 draws. Render errors,
dropped frames, AX underruns and late SSL refills were zero. The active
music rate was 1.000x across 12 nonempty intervals, totaling 38.9 s.
Pauses during the crash camera reduce the wall-clock playback rate.

Driving and impact FPS were lower than run 9016. The post-impact
window was faster. Different collisions and traffic limit comparison.
The targets of 25 ms of guest work and 8 ms of GX2 work remain open.
No hardware FPS, SD speedup, ten-race endurance, separate Crash or
Road Rage run is inferred from this test.

A longer run with the same LAN binary (9034) reached 6,025 presentations
and 392,114,953 accepted commands. It averaged 8.27 FPS from the first
race heartbeat. Driving, impact and post-impact intervals measured 8.79,
7.41 and 10.85 FPS. The final direct draw sample was 2,637,824.
The stricter `python tools/check_ssl.py LOG --tempo` check counted
3,758,208 AX frames (78.3 seconds) in 18 active windows with no PCM
drains. No late SSL refills, AX underruns or render errors were reported.

Local WUHB SHA-256 identifiers for this build

- Standard `82277f901d4b4ec85746778e437e5fcd8f275cc76b526e814e62c6c9892cb7ac`
- LAN `65e8743213139e4699418718a05dae9885b491018ee6219c603ab0cc7e02adc4`

## TV and GamePad

The standard and LAN builds use the 16:9 game camera and 1280 by 720
color and depth targets. A centered 448-line guest picture fills the TV
at presentation time. The HUD shares this correction. Full-height
screens keep their original crop. See `gx2_aperture` in the local log.

The GamePad mirrors the TV through startup, movies and menus.
With `TD_DRC_REAR=ON` the main race pass publishes the player's position
and reversed horizontal forward axis. The rear view has a 90 degree
horizontal field of view and separate 854 by 480 color and depth buffers.
Every other race frame the visibility walk admits additional sectors and
vehicle bounds behind the player, out to 100 scene units. CPU1 reuses the
prepared meshes and materials after the TV fence. The following presentation
keeps that image while the TV continues to update. Set `-DTD_DRC_REAR=OFF`
to keep mirroring.

The GamePad does not need a completed reflection cubemap. It uses diffuse
body shading and can replay perspective meshes and depth-tested point
sprites. Flat HUD draws, render-target feedback and unsubmitted geometry
are excluded. Objects culled earlier by other engine passes may be absent.
The two views share one simulation step.

If both windows in Cemu count frames but stay black, check the runtime
revision and rebuild the port. The scene shader needs little-endian matrix
words even when Cemu reports `clear_white=0` and `readable=0`.
`tools/check_geometry.py --mode final --dual --frustum --resume` takes a complete
local LAN run log as its positional argument. It checks the matrix mode,
startup mirror, active aperture, rear draws and music cursor after impact.
`--frustum` also checks that a sampled reflective batch and other scene
geometry project inside the rear lens and that the retained frame is
exactly one present old. The counters measure batches, not car counts.
Check the pictures in both windows as well, since counters cannot measure
the pixels in an unreadable surface.

The 16 Cemu suites in run 9016 passed 21,350 checks. The adapter and
PCM tests each held a 512 MiB MEM2 reservation. The adapter verified
three expanded RGBA8 mip chains and ran 362 stress frames. Both RPX
files passed all 25 section CRC checks and matched their WUHB payloads.

## Native dispatch and scope

`src/native/frame_pipeline.h` maps the local image's frame loop, virtual
mode slots, world, vehicle, contact, traffic and audio entry points.
Run `python tools/check_frame.py ../game_recomp/gen` from the port root
to validate the 28 direct call edges. The names describe observed roles.
The generated control flow still owns the virtual mode switch.

The sector and atomic paths intercept known game call sites before
the normal indexed draw generator. They enqueue compact records for
the CPU1 renderer. Inline HUD, arrays and supported points share the
ordered stream. These paths still use the runtime for state, effects,
synchronization and the 0x61 reflection program. Dirty devices, recorded
lists and unsafe spans keep their original commands.

The two sector grids enter the mesh submission path from `001AD510`
and `001AD5E0`. The rigid atomic passes at `00031E10` and `00031E70`
retain material callbacks. Eligible packed effects and HUD strips
can submit up to 2,047 inline words at a time. These paths bypass
the corresponding draw generator, while device state, unsupported
passes and ordering barriers continue through the common runtime.

The dispatcher contract compares eight inputs per entry against a
reference compiled from the user's local output. There are 96 new cases.
It compares CPU state, guest memory and callback order with isolated
child calls. Matrix arithmetic uses paired operations where the original
rounding order permits them. Branching and list traversal use scalar C.

| Dispatch | Compared entry points |
| --- | --- |
| Dirty frame hierarchy and transform propagation | `001E0650`, `001E1450`, `001E14D0`, `001E1530`, `001E15E0`, `001E1630`, `001E1690` |
| Vehicle pool and pair sweep | `00110AF0`, `00114E60` |
| World, effect lists and contact dispatch | `001AA720`, `00111CD0` |
| Traffic and route scheduling | `001A20F0` |

Eight lower-level kernels in `src/native/` have eight matching PowerPC fixtures each.
Run `td_indexed_contract` against the same locally generated sources.
The comparisons cover registers, stack and guest output on the supplied
cases. Traffic callback fixtures use ABI stubs.

| Area | Entry points | Work covered |
| --- | --- | --- |
| Scene | `00011570`, `00031330` | Sign tests and direction transforms |
| Motion | `00106590`, `001066A0` | Torque and velocity at a point |
| Collision | `00114270`, `00106500` | Transformed bounds and chassis impulse |
| Traffic | `001A9170`, `0002C0D0` | Avoidance and vector normalization |

The game retains per-class suspension and tyre callbacks, the detailed
contact solver, mesh deformation and individual route decisions outside
these routines. The native SFX mixer in
`src/native/audio/td_sfx.c` reads static signed PCM16 and Xbox IMA
directly into the CPU0 worker's pending stereo AX mix. It supports
fractional pitch, panning, loops and split guest pages. The game still
owns voice control. Synchronous seeks and unsupported formats use the
core path. LAN `td_stream` counters `sfx_pcm_runs` and `sfx_ima_runs`
count handled runs, including any silent runs.

The radio publishes an impact entry and an exit from phase nine in
`00154A70`. An exit requires the player hold to be clear and the radio
to be runnable. Only the same track and stream generation can resume
voice 0x46. A locked voice or empty banks defer the request. The
recovery no longer uses a fixed number of seconds or emitter calls.

## Dual display regression

Runs 9015 and 9016 used the local Cemu 2.6 Vulkan profile and the LAN
pilot on `crash1.rws`. The first run drew the rear scene on every frame.
The second also exercised the frame reuse path, point sprites and a
frustum probe. The phase comparison below starts after race frame 300.
The impact column in the log checker covers intervals with new effect
calls. These are two emulator runs with different traffic and impact
timings. They do not establish Wii U hardware performance.

| Race interval | 9015 FPS | 9016 FPS | 9016 guest ms | 9016 NV2A ms | 9016 GX2 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Driving | 7.06 | 9.01 | 38.49 | 56.03 | 18.04 |
| Impact effects | 7.23 | 8.65 | 61.60 | 47.27 | 10.69 |
| After impact | 8.78 | 9.08 | 49.30 | 46.32 | 15.64 |

The worker timers overlap. The 9016 log ended at 5,476 presentations,
276,639,849 accepted NV2A methods and zero rejected methods, dropped
frames, render errors or AX underruns. Six of 16 sampled rear passes
contained projected body geometry. The highest sample had 28 such
batches. This check does not establish final occlusion or pixel quality.

The music voice resumed twice on track 31. All 11 nonempty rate
intervals reported 1.000x. The last CPU0 queue record showed 24 of 24
slots ready, zero waits and zero SSL starvation events in the APU log.
The race exercised static PCM mixing. The IMA path was exercised by
the contract suite, with no live IMA runs recorded in this race.

To verify actual cursor movement, run
`python tools/check_geometry.py path/to/xr-default-main.log --dual --frustum --resume`
on a complete local LAN log. The race needs at least one collision and
two active voice observations after the radio transition. Keep collecting
until the camera has returned to driving. Dropped UDP records can invalidate
the check. Use the standard WUHB for normal controls. Only the LAN package
contains the pilot. A physical button or stick override lasts until restart.
Both builds use `top10=off`.

In a separate run without an impact (8151), 1,020 music-active race
frames after the initial 268 presentations averaged 9.35 FPS in Cemu.
Weighted means were 41.44 ms of guest execution, 53.23 ms of NV2A,
23.21 ms of vertex submission and 10.83 ms of GX2 per frame. The
phases overlap. These timings cannot establish a gain on the console.

## Optional SD cache

[Подготовка ресурсов на ПК и перенос на SD](ASSETS.md#ru) ·
[Prepare assets on PC and copy them to SD](ASSETS.md#en)

The guide covers video, music and textures, including how to restore
and re-encode `TrD_ENG.xmv`. Keep the original disc files on the SD
card alongside the optional cache. Wiiload sends only the app.
The full cache measured 1,966,034,011 bytes on the tested disc.

### Skip the driving tutorial

Press **+ (Start)** on the Wii U GamePad or Pro Controller once
`TrD_ENG.xmv` starts. The standard build plays it in full if you leave
the controls alone. The LAN pilot sends Start automatically while
it owns the controller. Manual takeover still lasts until restart.

The port enables the game's skip argument only at the tutorial call
site, for movie 19 on the matching player. The game handles input,
audio shutdown and the transition to the race. This works without a
video cache. A console log entry of `td_tutorial movie=TrD_ENG.xmv
skippable=1` confirms the option was enabled.

Cemu run 688 opened the full tutorial with H264DEC and reached
`crash1.rws` after a Start-only input. Run 686 passed all 11,038
checks across 15 suites, including 134 checks in
`td_tutorial_contract` for argument handling, other movies, other
call sites and read-only guest memory.

### H.264 video

The default key remains the case-insensitive basename hash. Different
films with the same basename retain separate pairs. If the default pair
does not match, the runtime can start on WMV2 and use geometry and two
packet lengths and CRCs to identify a unique alternate pair. Each packet
is still checked. Ambiguous or unknown versions continue on WMV2.
The local check found 109 complete timelines and 96 unambiguous signatures.
The original `TrD_ENG.xmv` on this disc is 640x352, key `89b17dbb`,
with 3,708 slots. A copy of `cri_rw30.xmv` renamed to `TrD_ENG.xmv`
has different packets and cannot use the original tutorial's cache.

The video directory holds Annex B Baseline Level 3.1 streams with a
single reference and no B pictures. Each index maps original WMV2 packet
lengths and CRCs to access units, including repeated presentations.
The disc supplies original timing and sound. The port loads `h264.rpl`
dynamically, checks output geometry, then unpacks NV12 to guest YUV420p.
Missing files or exports select the WMV2 decoder. A read or decode error
replays compressed WMV2 packets since the last intra picture before
continuing in software. H.264 encoding is lossy. SD reads, checksums,
and copying planes still use CPU time.

The PC pass indexed 109 movies (40,428 coded frames and 1,898 repeat
slots). Cemu 2.6 run 651 decoded the intros and `_FEMain.xmv` via H264DEC.
A corrupt test access unit in run 652 switched to WMV2 at packet 15.
On a Wii U the previous build reported `Open rc=01050000` before frame 0.
The port now queries workspace size, allocates 256-byte aligned work and
Annex B buffers, calls `InitParam`, registers the output callback and enables
per-frame output **before** `Open` and `Begin`. Each input is flushed with its
padding. Check for `td_h264_begin ... output_before_open=1`, a subsequent
`td_video_cache` for that clip and no `td_h264_fallback` in the console log.

Build the separate `td_h264_contract` target and run its RPX in Cemu.
`sd:/td-h264-order.txt` reports the traced export order and the number of
failures. Cemu passed 68/68 checks, including two successful starts and
injected failures at output setup, Open and Begin. Verification of the
new call order on physical Cafe OS succeeded for the three intro clips
and two starts of the menu video. Run 672 in Cemu also opened
`TrD_ENG.xmv` through H264DEC on the local 640x352 source.

### Texture dictionaries

The texture tool accepts the Xbox dictionary layout found in
`Frontend.txd` and `Global.txd`. It writes a sorted CRC32 index and
256-byte aligned BC and RGBA8 data. The loader checks geometry and
compares original BC bytes exactly before using a cached mip. The
RGBA checksum protects against a mismatched blob or a short read.
Unknown layouts, nonmatching sources and palette images keep their
normal runtime path. The cache does not unpack other archive formats.

A host comparison against the HAL decoder matched all 35,236,680
RGBA bytes in 362 distinct levels (158 DXT1 and 204 DXT5). There
were 370 levels before deduplication. The dictionaries contained no
DXT3 data. Additional synthetic tests covered 128 cases per format,
including DXT3.

### EA Trax PCM

Use `--only audio` to rebuild the audio subdirectory. The two local
version 3 wave banks `_EATrax0.xwb` and `_EATrax1.xwb` supply 22 tracks
each. The tool checks the ASF layout and the WMAv2 frame count including
the synthesis delay and final overlap. The PC run verified 23,188
compressed blocks, 378,036,224 stereo frames and 44 flush records.
Allow about 1.52 GB for the 44.1 kHz signed 16-bit little-endian PCM
and its indices.

The port identifies the source using the compressed packet, checks
each slice of PCM before publishing it to the existing FIFO and keeps
the original EOF and SSL callbacks. On a failed read, up to three prior
packets restore the WMAv2 reservoir before decoding the current packet.
A missing index, an unmatched seek, movie audio and 48 kHz introductions
use FFmpeg. The disc's ASF demux and file reads still run. On a slow SD
card, omit the audio directory to compare timing with WMAv2.

Cemu run 653 read tracks 28 and 15 from the cache. In run 654 a
corrupt second PCM block for track 39 switched back to WMAv2 and
delivered another 12,288 stereo frames without signalling a decode error.

### PCM read-ahead

A background reader per cached track runs on CPU0 one priority below
the AX worker. It fills 24 slots of 256 KiB in MEM2, with a 16-slot
fallback on constrained heaps. The first read covers one packet to
bound startup latency.
The reader verifies each PCM checksum before publication. The guest
checks the matching compressed packet. With an empty output FIFO, the
reader pins the published slot until the last guest read, avoiding a
second full PCM copy. Feeding ahead preserves the unread tail. The
consumer can wait at startup or on an empty queue.
In `td_pcm_queue`, `ready` counts queued blocks and `waits` counts
empty observations after the initial packet. `slots` gives the actual
capacity and `core` identifies the producer CPU. The existing `pcm_read`
time includes foreground work and waits, excluding background reads.

The allocator keeps a 16 MiB margin and falls back to synchronous
PCM if the 4 MiB allocation or thread start fails. A short read or CRC
failure uses the existing WMAv2 recovery. No audio cache rebuild is
required. The standalone `td_pcm_contract` test reserves 512 MiB
and covers SFX sample equivalence, pinned reads, wraparound, split
FIFO writes, ASF boundaries, corruption, CPU affinity and shutdown
with a full queue.

For the 256 KiB XMedia ring handled by `001CE290`, the native adapter
copies complete interior fragments in one span. It checks the guest
mapping, available bytes and packet boundary first. The original
callback still handles the first and last fragments, wraps and refills.
The first two compressed blocks in a Cemu cache hit took four guest
callbacks and 114 batched fragments, down from 118 callbacks.

`td_wma_cost` reports cumulative microseconds. Subtract successive samples
and divide by the change in presented frames. `next_total_us` includes
packet assembly and `decode_total_us` (cache validation or WMAv2).
`pcm_out_us` measures the final read into guest memory. Compare sections
with similar geometry and traffic. In the Wii U capture ending at frame
2379, the mean command count rose from 100k to 151k per frame across the
music transition. At 100k–120k commands per frame, the observed gap was
about 39 ms, with more vertices in the later sample. The final refill was
acknowledged. The capture has no terminal error or shutdown record.

### How to check a launch

Search the SD log or the LAN receiver for `td_video_cache`,
`td_pcm_cache` and `td_texture_cache`. An index open by itself does
not prove a cache hit. The compressed-packet counters remain active
because the guest still controls playback. `td_video_fallback` and
`td_pcm_fallback` report when cached playback needs the software
decoder. A missing or incompatible file can also start directly on
`wmv2_open` or `wma_native`. The existing `xmv_ff_decode_us` field
includes both decoder paths and copying the output planes.

Cemu 2.6 run 656 passed 10,501 checks in 12 suites. The adapter
contract exercised prepared mip data, a short mip, a missing mip and
forced RGBA8 under a 512 MiB MEM2 reservation. The game test used
normal memory limits. Wii U decoder compatibility, SD throughput
and changes in Espresso frame time require a hardware run.

In LAN run 655, Cemu presented 1,262 race frames in 238.697 seconds
(5.29 FPS), including a particle event and an impact resume. It accepted
206,270,654 NV2A commands during the whole session with no reject,
render error, dropped frame or AX underrun. Cached music reached the
final overlap on track 42 and then opened track 4. The 38 active audio
windows delivered 8,664,224 AX frames at 1.000x with zero repeated
prefill periods. The separate `check_ssl.py --tempo` test **failed** on
six source drains. Five late SSL refills were reported. No continuous
audio or hardware speedup is claimed.

The earlier test replaced `TrD_ENG.xmv` with the short 640x480
`cri_rw30.xmv`. That mismatch with the 640x352 cache selected WMV2.
With the whole cache disabled, release run 657 reached `Titles30.xmv`
using WMV2 and WMAv2 with manual input. Both final packages reported
`top10=off`. Only the LAN executable contains the autopilot.

Run `python tools/test_preparation.py` to exercise the dictionary reader,
aligned deduplication, channel conversion and invalid-bank rejection
using synthetic data.

### H264DEC and race validation with core ef3adf0

Cemu 2.6 run 664 passed 10,581/10,581 checks across 13 suites.
The adapter reserved 512 MiB of MEM2 and exercised forced RGBA8.
The following game runs used normal memory limits. Both packages have
`top10=off` and no kernel replay. Release run 666 opened three cached
intros with manual input. LAN run 665 decoded the three intros and
two starts of the menu video through H264DEC. Each start produced a
`td_video_cache` first frame. There were no H264DEC or video cache
errors. The short replacement for `TrD_ENG.xmv` still used WMV2.

The comparison covers 1,262 presented frames between the first and last
race heartbeats after pilot phase 6. Phase times are frame-weighted.

| Cemu metric | Previous run 655 | Run 665 |
| --- | ---: | ---: |
| Race duration (s) | 238.697 | 227.987 |
| Race FPS | 5.29 | 5.54 |
| Guest CPU (ms/frame) | 75.53 | 65.51 |
| Vertex submission (ms/frame) | 36.10 | 34.87 |
| NV2A total (ms/frame) | 100.45 | 102.86 |
| NV2A commands/frame | 130,685 | 145,912 |
| Impact resumes | 1 | 2 |

Traffic and draw load differed. The changes cannot be isolated from
these two runs. A separate Cemu timing check used 4,096 batches of
64 extended single-UV vertices per trial. Median pack time over seven
warm trials fell from 14.687 to 12.601 ms with unit W and from 15.421
to 14.987 ms with mixed W. These measurements apply only to Cemu.

Run 665 accepted 231,054,482 NV2A commands across the session. No
rejects, presentation stalls, render errors, drops or AX underruns were
reported. The separate `check_ssl.py --tempo` check **failed** on four
source PCM drains. Active playback held 1.000x over 40 windows. The
APU reported four late SSL refills.

## Current controller behavior

- `takedown_weewoou.wuhb` uses physical controllers only.
- `takedown_lan.wuhb` starts an unattended diagnostic drive. Leave the pads neutral when launching. The first active pad takes over for the rest of the run on a button press, stick motion beyond 10%, Classic trigger travel over 10% or sideways Remote tilt beyond the dead zone. The LAN driver excludes that remote from player two. Restart the app to rearm. The LAN receiver shows `td_pilot manual=1` on takeover.
- The driver watches successful resource opens, uses Start for the driving tutorial and Start/A for intros and the default menu route, waits for the track and race audio, then applies throttle with two steering intervals per 640 presented frames. It assumes the tested saved profile and menu defaults. It cannot navigate arbitrary dialogs or guarantee a collision. Top-10 is off in both packages.

| Controller | Steer | Gas / brake | Boost / rear view |
| --- | --- | --- | --- |
| Classic / Classic Pro | Left stick | R or ZR / L or ZL | A / X |
| Remote with Nunchuk | Nunchuk stick | A / Z | B / C |
| Remote sideways, D-pad left | Tilt | 2 / 1 | B / A |

Use + to pause and the D-pad for menus. Classic also maps the right stick,
face buttons and minus. Synthetic KPAD tests verify mappings and takeover.
Physical pairing and two-player control need a hardware test.

## Collision point expansion and race playback

The expansion at `001B0F00` ran 1,204,328 times in the recorded race
profile. It now checks the cell descriptor, the packed XYZ triplet
and the stack scratch area once per span. A point can start on a
two-byte boundary. Unaligned or cross-page reads use the guest bus.
The order of the scratch writes, the fourth vector lane and the
floating-point divisions are unchanged.

Cemu 2.6 run 677 matched the translated code on all eight in-game
checks. A separate comparison with the previous native routine matched
256/256 cases, including page crossings. The median time for 32,768
calls across eight alternating trials fell from 12.21 to 9.38 ms in
Cemu. The hardware cost of a full frame still needs a console run.

Run 676 passed 10,904/10,904 checks in 14 suites including the PCM,
H264DEC and 512 MiB MEM2 tests. A separate synthetic Cemu test with
stub decoders passed 21 checks for alternate video selection, an
unknown second packet and a resolution mismatch. Both final WUHBs
omit the comparison probes and Top-10 timers.

### Widescreen rendering and collision physics

The game selects its own wide lens after device initialization. On a
16:9 TV the main scene and scanout use 1280x720 color and depth. The
game still addresses a 640x480 surface. The camera changes the horizontal
field of view. The HAL keeps cube faces, bloom and other small targets at
their guest dimensions. No extra cache preparation or SD changes are needed.

Look for `td_projection aspect=3fe38e39`, `wide=1` in `td_camera` and the two
`gx2_hd` reports. The camera projection recorded in Cemu had
`m00=4000c20f` and `m11=4064e737`. Their ratio is 1.77778.
`gx2_skin` identifies the deformation and effect shaders. The CPU
blends the palette rows in guest order, then Latte transforms the mesh
and computes the matching lighting and reflection outputs.

| Entry | Native operation | Cemu replay |
| --- | --- | --- |
| 000116A0 | Overlap-safe four-word vector transfer | 8/8 |
| 00013C60 | Four products and ordered XYZ dot | 8/8 |
| 000340E0 | Four-component interpolation | 8/8 |
| 00013CA0 | Affine position transform | 8/8 |
| 001B2230 | Segment and triangle intersection | 8/8 |
| 001B24A0 | Nearest contact in a packed collision cell | 8/8 |

The replay build compared the native register, memory and call traces
against the local translation on the same inputs. Paired Singles handles
eligible arithmetic. The copy stays in integer lanes to preserve every
bit. These are sampled comparisons, not a proof for all inputs.

The point emitter scans birth times in groups of four. It skips only
fully inactive groups with validated disjoint storage and executes the
last group for the guest register tail. The capture showed 1,796 calls
to the emitter over 449 frames, followed by an idle counter. The game
still owns particle lifetimes and Impact Time.

### Reproducing the geometry checks

Build with native hooks enabled. For differential tests only, enable
`TD_RACE_CHECK` on the LAN build. Use a separate local Cemu log per run
and let the race pass a collision. Disable the replay flag for timing.
Run the checker from the port root.

```sh
python tools/check_geometry.py replay.log --mode replay
python tools/check_geometry.py xr-default-main.log
```

The check expects the full Cemu log, including the boot line, a successful
`crash1.rws` open, both wide attachments, CPU1 snapshots and a point draw.
It excludes the first 300 presentations after the drive phase starts.
FPS uses the change in the presentation counter over elapsed time.
Microsecond averages are weighted by `profile_frames`. An interval with
an increasing emitter counter belongs to the impact group. A later
interval with a constant counter belongs to the recovery group.

### 720p Cemu results

Runs 737 and 750 used the same 16:9 camera and 720p attachments. The
baseline preceded the impact shaders, collision hooks and new submission
path. The runs differ in trajectory and number of emitter intervals.
These are Cemu observations. A fresh physical Wii U run is still needed.

| Phase | Frames | FPS | Guest ms | NV2A ms | Interpreter ms | Unpack ms | Submit ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Baseline drive | 169 | 8.35 | 39.62 | 64.46 | 3.67 | 18.49 | 27.27 |
| Final drive | 176 | 9.15 | 37.48 | 55.25 | 0.61 | 17.30 | 23.31 |
| Baseline impact | 358 | 6.47 | 63.82 | 82.91 | 18.31 | 15.77 | 31.64 |
| Final impact | 585 | 7.45 | 58.29 | 68.91 | 2.19 | 24.65 | 25.76 |
| Final recovery | 229 | 8.72 | 49.66 | 51.37 | 0.50 | 15.11 | 22.09 |

Impact unpacking became more expensive. The CPU still prepares palette
rows for the extended shader. Interpreter time during impacts remained
above the 2 ms goal. The emitter count held at 1,796 between the two
episodes and reached 2,272 during the second episode.

The final LAN run presented 4,643 frames, including 1,272 race frames.
Telemetry reported 198,983,470 accepted NV2A methods, at least 1,261,568
direct submissions and at least 16,384 extended arena submissions.
There were no rejected commands, render errors, dropped frames, queue
overflows or AX underruns. The 16 Cemu suites passed 20,284 checks,
including the 512 MiB MEM2 reservation and three RGBA8 mip chains.
Both packages passed 25 section CRC checks each. Both disable Top-10
and replay. Only the LAN package links the pilot. The retail package
reached `Titles30.xmv` without injected input in a separate boot test.

### Native indexed renderer and vector math

The game port now handles two parts of the path from the scene to GX2.

- `001D7040` applies queued material changes and the four texture
  bindings in C. It refreshes the guest mapping after each device setter.
- The contiguous U16 writer inside `00350000` uses checked bulk copies
  for triangle lists and strips of up to 1,022 indices. Setup, ring
  refill and post-draw callbacks stay in order. A draw can fall back
  before any write on page, size, alignment or aliasing violations.

`001D7D10` routes eligible live geometry to
`src/native/graphics/gx2_renderer.c`. A single record with inline U16
indices replaces the BEGIN, index methods and END in the same FIFO
reservation. CPU1 validates the record and gathers each unique vertex
into the GX2 arena. Both 32-byte and 80-byte layouts are supported.
The shared FIFO preserves the order of material changes, depth queries,
callbacks and frame fences. Display lists and unsupported draws retain
the Kelvin path. The log reports `gx2_direct` and `gx2_stream80`.
`td_indexed_contract` exercises the two encodings, trailer bounds,
register tails and the recording fallback for all supported strip sizes
and eight starting alignments.

`001B0FE0` computes the triangle cross product and calls the native
in-place vector normalization routine `00011640`. The 4x4 product
`001CF153` reuses pairs of columns across two output rows. Paired
Singles operations retain separate multiply and add rounding points.
Exceptional inputs have scalar paths. Run `build.ps1` to regenerate
private sources before linking. Use `-NoHle` to retain the translation.

Cemu audit 718 compared eight calls each for 18 kernels, including the
new material and math routines. The indexed producer separately matched
16/16 live calls at the common epilogue, comparing packet bytes, stack
arguments and the MMX tail. For the standalone synthetic test build
`td_indexed_contract` and run its RPX in Cemu. The output `td-indexed.txt`
covers 8,160 combinations of index counts and alignments plus nine
negative cases. No game data is needed by the running test.

The final Cemu regression (730) passed 19,758 checks across 16 suites,
including the 512 MiB MEM2 reservation and three RGBA8 mip chains.
Run 729 covered 1,268 race frames with zero rejected commands, render
errors or dropped frames. Of the first 1,048,576 recognized indexed draws,
940,585 filled the arena directly. Release and LAN have Top-10 disabled.
Only LAN includes the pilot with manual takeover.

Both timing windows below start at the first heartbeat after race PCM
playback starts. The comparison uses the same number of heartbeat
intervals. The route, song and traffic are not fixed.

| Cemu window | Prior run 717 | New run 729 |
| --- | ---: | ---: |
| First 28 intervals, FPS | 9.46 | 9.09 |
| First 28 intervals, vertex submission ms/frame | 20.49 | 25.16 |
| First 77 intervals, FPS | 10.05 | 10.89 |
| First 77 intervals, commands/frame | 118,591 | 106,619 |

The heavier opening window slowed down. The longer run had less geometry
per frame, so it does not establish a speedup. Compare the same scenes
on physical hardware before drawing conclusions about Espresso.

### Six reflection passes and scene visibility on Espresso

The port specializes two more guest entry points with the source
fingerprints checked by `tools/specialize.py`. Regenerate the private
sources when updating an existing build.

- `0003FA20` calls the paired matrix kernel directly for the six faces
  and interleaves transform rows with paired merges. Exceptional float
  encodings keep their original bits through the integer shuffle.
- `001AD5E0` walks signed cell links and calls the paired corner and
  plane test directly. It sets up a cell only when a visible record
  requires it and reads the next link after the draw.

Cemu run 715 with `TD_RACE_CHECK=ON` matched the translation in 8/8
calls for each entry point. The comparison includes the nested math,
guest memory operations and register state at the call boundaries.
External draw calls execute once. A reflection sample requires all
six matrix calls and a visibility sample requires a plane test.
All 15 instrumented hooks reached their eighth comparison with no
mismatches. The run reached a particle event 451 frames into the race.

Run 716 passed all 11,553 checks across 15 suites with the external
runtime, including the CPU1 DMA worker and forced RGBA8 with 512 MiB
of MEM2 reserved. Both packages disable replay and Top-10 profiling.
Only the LAN build links the pilot with permanent manual takeover.

### Race update and collision bounds on Espresso

Cemu profile 690 sampled 79 intervals with music after 300 race frames
on `crash1.rws`. The two largest entries were `0017F7E0` (373 calls,
8.674 s) and `001AFF70` (6,008 calls, 1.830 s). These are accumulated
timings in the sampled Top-10 lists. Native callees and scheduling can
contribute to this time.

The update loop uses paired sign changes. Its existing `00034130` and
`000367C0` callees now multiply pairs by broadcast scalars at 26 audited
sites. The bounds traversal uses paired adds and subtracts. The generator
checks each original function hash. Exceptional floats keep their scalar
operations, with no fused multiply-add substitutions.

In run 694, `TD_RACE_CHECK=ON` compared all 13 race hooks against the
translation, eight calls per hook including the two new routines. All 104
matched. Run 696 passed 11,438 checks in 15 suites including PCM and the
RGBA8 adapter with 512 MiB of MEM2 held. Both distribution packages omit
the comparison code and Top-10. Only the LAN package links the pilot.

### Cemu race comparison with music

The table uses the first 28 complete heartbeat intervals after the
first in-race `td_pcm_cache` hit. All three LAN runs used the pilot
with profiling probes and replay disabled. Phase means include every
`runtime_progress` record between the two heartbeats, weighted by
`profile_frames`. The frame totals match the presentation deltas.
The sample durations for 697 and 717 were 31.185 s and 28.238 s.

| Cemu 2.6 on crash1.rws | Earlier 688 | Packed GX2 697 | CPU1 worker and native hooks 717 |
| --- | ---: | ---: | ---: |
| Presented frames | 195 | 222 | 267 |
| Commands per frame | 123,282 | 123,227 | 120,200 |
| Matrix vertices per frame | 79,770 | 79,681 | 79,981 |
| FPS | 6.65 | 7.12 | 9.46 |
| Guest residual, ms | 49.25 | 42.20 | 35.25 |
| NV2A, ms | 83.47 | 83.26 | 53.33 |
| Vertex unpack, ms | 30.07 | 25.70 | 13.97 |
| Vertex submission, ms | 31.88 | 35.11 | 20.49 |
| Texture work, ms | 24.25 | 19.58 | 24.22 |
| GX2, ms | 13.08 | 9.72 | 11.64 |

Run 717 presented 32.8% more frames per second than 697. Texture
and GX2 times increased in this sample. Command counts, music and
traffic vary between launches. The CPU1 worker overlaps selected
linear DMA submissions with guest execution on CPU2. The residual
`guest_us` now undercounts overlapping work. Avoid summing nested
counters or treating these emulator results as console timings.

Across the longer 717 race window, 1,101 presented frames averaged
10.29 FPS. The 832 frames measured from the first heartbeat after
the PCM hit averaged 10.05 FPS. In 18 sampled race frames the GX2
stream handled 1,090,984 of 1,334,927 matrix vertices (81.73%).
The CPU handled the remaining 243,943, including reflection work.
The full run logged 173,275,216 accepted NV2A commands, no rejects,
no dropped frames and no render errors. Console timing and a visual
check of the glass in motion are still needed.

The full 697 race sample covered 1,268 frames at 7.07 FPS. The 253
frames before the music transition averaged 8.09 FPS. After excluding
the transition interval, 1,008 frames with music averaged 6.86 FPS.
In 21 sampled race frames GX2 processed 1,437,016 of 1,478,497 matrix
vertices (97.19%). Run 694 separately covered the impact particle path.

Track 35 delivered 384 compressed blocks with 778 guest callbacks and
21,878 batched fragments. PCM had zero read-ahead waits. During steady
music the packet and guest PCM hooks together averaged 0.05 ms per
presented frame. The tempo test recorded 29 windows at native active
rate with zero drains. The counters showed zero SSL starvation, AX
underruns, NV2A rejections, render errors or dropped frames. Release
smoke test 698 presented 984 frames with no pilot events.

Vertex submission rose in this comparison. The result does not isolate
a single optimization. Compare the same counters and `gx2_stream32` on
Espresso before inferring a console FPS change.

### Cemu race measurements

The LAN drive in run 679 used six H264DEC sessions, including the local
640x352 tutorial, with no WMV2 fallback. The release smoke test in run
680 opened three cached movies and produced no pilot events. The table
uses the first and last heartbeats after pilot phase 6. The cost columns
use frame-weighted samples. The PCM comparison covers the first 384
packets of the race track and excludes work on the reader thread.

| Cemu 2.6 | Earlier run 665 | Final run 679 |
| --- | ---: | ---: |
| Presented race frames | 1,262 | 1,283 |
| Race FPS | 5.54 | 6.78 |
| FPS after first race PCM cache hit | 4.98 | 6.26 |
| Guest CPU, ms/frame | 65.51 | 56.12 |
| NV2A parser, ms/frame | 19.85 | 11.76 |
| NV2A total, ms/frame | 102.86 | 77.90 |
| PCM foreground time, ms/packet | 0.372 | 0.091 |
| NV2A commands/frame | 145,912 | 119,377 |
| Impact resumes | 2 | 0 |

These are different runs, with different traffic and music. They cannot
isolate the speedup from code changes or predict Wii U frame times.
The final drive reported 213,673,413 accepted NV2A commands with zero
rejections, render errors, dropped frames or AX underruns. At packet
384 the PCM queue had 16 ready blocks and zero post-start waits.
Two late SSL refills were logged across the launch, including one at
race music startup. All 32 active windows measured 1.000x, but the
separate `check_ssl.py --tempo` check failed on one source drain in the
first music window. Keeping the reader ahead does not guarantee that
the guest will post both SSL banks in time.

## Native matrix and collision checks

The visibility test at `001B23F0` checks the full 128-byte corner block
once per pass when it fits in one readable RAM page. It can skip some of
the first seven plane tests after the union covers every plane and
partial clipping is certain. The eighth corner still publishes guest
registers. MMIO, cross-page and unaligned inputs keep ordered loads.
Run 663 matched the translated function on 8/8 calls, including the
guest access trace and final CPU state. The check build records skipped
RAM reads for replay. The shipping builds omit that instrumentation.

The private profile of the race after frame 300 (run 573, with WMAv2)
identified the reflection pass at `0003FA20`. Its matrix helper
`001CF153` multiplies four rows using paired singles with separate
rounding for products and sums. It reads both input matrices before
publishing the result so in-place transforms work. The profile measures
the caller as a whole, with no isolated cost for the helper.

The mesh traversal at `001B2940` accounted for 516.8 ms of self time
over 22,902 calls in that trace. The native loop expands shared corners
once per face and preserves the guest contact callback and early exit.

Use `-DTD_RACE_CHECK=ON` for a private LAN build. Regenerate the
specializations from the local translation before configuring CMake.
The first eight calls of each instrumented kernel record the guest
accesses and call boundaries. Replay checks output bytes and CPU state
without applying callbacks twice. Run 640 passed 8/8 samples for each
new kernel. These samples do not cover all possible inputs. Restore
`-DTD_RACE_CHECK=OFF` for deployment.

Run 650 passed 10,460 checks in 12 Cemu suites. The SSL contract
covers immediate same-producer refill after a drain. Run 644 before
the final prefetch change kept 1.000x active pitch but ran out of PCM
three times. Correct pitch alone does not establish continuous playback.

## SSL recovery and guest memory on Espresso

Rebuild the port and runtime together with core `755eaaf` or later.
The attached CPU context stores the RAM and protection-table bases.
The DirectSound stop fixture sets up those same fields on its synthetic
context. Keep the previous core and port binaries together if rolling back.

For voice `0046` a steady cursor alone does not identify a bad packet.
Check `telemetry=ssl_segment` for the descriptor address, length, reason
and bank. The mixer skips invalid segments and watches for a stalled cursor
while the voice can advance. For a bad final segment in A, a ready B can
supply the next samples as soon as AX accepts the mix. A rejected mix
must leave the completion pending. The contract starts at cursor 33 with
one A segment and seven B segments and checks the actual B samples.

### EA Trax playback rate

The port tags a live 44.1 kHz music producer on voice `0046`. The 48 kHz
DJ intros share the handle and retain their own pitch. Two full banks of
eight 2,048-frame packets hold about 743 ms of music. Actual bank lengths
vary. At track startup the first bank gives its partner
up to 250 ms to arrive. The mixer then accepts a single ready bank
at native pitch. This lets a producer that depends on the first completion
queue its next packet. A track change gets a fresh deadline. AX retries
keep the original one. After a drain or impact pause, the same producer
resumes from either bank on the next mix without repeating the 250 ms wait.
EOF releases queued data immediately.

For handoffs including 16+1, 16+8 and 8+8 the mixer can stage up to
128 KiB in a private reserve before returning a bank to the guest.
Only verified stereo segments with a queued successor qualify.
If input still runs out, only the music voice fades to silence for the gap.

In the LAN build, read `telemetry=td_tempo` over roughly five-second windows.
`active_milli=1000` means 1.000× during playback. `wall_milli` uses elapsed
monotonic time and includes gaps, pauses and partial windows at track
boundaries. Both derive from actual source movement accepted by the mixer.
They do not measure the analog output. Check `drains`, `prefill_periods`,
`reserves` and `td_stream held` (private segments left) alongside AX underruns.
The normal package uses the same audio path without the LAN counters.

On the original console trace, track 30 stopped near frame 2630 with
two segments in A, none in B and a stationary cursor. The new
`single_bank_starts` field counts successful timed starts in each window.
`telemetry=ssl_single_bank` records the first eight per registration with
the bank counts and the configured wait threshold. Zero means that the
fallback was unnecessary or has not yet delivered PCM.

Check the latest launch in an appended receiver log from the port directory
with `python tools/check_ssl.py ../build-takedown/lan-debug/xr-lan.log --tempo`.
The check requires the track and race sound bank, at least 60 seconds of
accepted 44.1 kHz music, the 147/160 source-to-AX ratio, consistent wall
timing and zero music drains. Two silent windows in a row with at least
1,500 prefill attempts each also fail the check, even if the drain counter
has stopped. The check reports partial windows too. A track
starting late in a window can have low wall throughput at normal pitch.

### Bounded prefill verification

Rebuild the runtime and the port together. Runtime `7663fcf` adds a field
to `XrSslPlayback` and `113db7e` extends the tests. Cemu passed all 10,430
checks across 12 suites including the adapter with 512 MiB reserved.
The mixer fixture reproduced A=2/B=0 and A=0/B=2, rewrote the available
bank, rejected the first eligible AX submission, then verified immediate
retry, one notification and 3,840 output frames per 3,528 input frames.
A separate case checked a new producer at the expired deadline and EOF
before its first submission. The previous hardware trace fails the new
stalled-prefill check. A new Wii U run is required for console confirmation.

The LAN race script completed 1,266 race frames. The tempo check counted
8,646,240 AX frames of music (180.13 seconds) across 38 active windows.
All measured 1.000× while active, with two impact resumes, zero music
drains and zero AX underruns. One late refill occurred during the DJ intro.
Both banks arrived in time during this run (`single_bank_starts=0`).
The one-bank timeout was exercised by the deterministic mixer tests.

### Cemu verification with runtime b2ee1e5

The 12-suite regression passed 10,386 checks, including the 512 MiB
MEM2 pressure case. Both compact packages reported `top10=off`.
The release package booted with manual input. The LAN package drove
the default route to `crash1.rws`. The scene check recorded 1,264 presented
race frames with no stalled heartbeats, render errors or drops. The run
accepted 195,332,472 NV2A commands without a rejection.

The race delivered 7,020,384 music frames to AX (146.26 seconds). All 30
active windows measured 1.000×. The first covered only 0.50 seconds of
music in 5.096 seconds of wall time. The next 29 measured 1.000× by wall
time too, rounded to 0.001. There were five private reserve fills, zero
music drains and zero AX underruns. One late refill of 19 VP periods
occurred during the 48 kHz DJ introduction before track 20 began.

| Cemu metric | Earlier compact build | Native-rate mixer and draw changes |
| --- | ---: | ---: |
| Presented FPS | 7.21 | 7.35 |
| Vertex submission (ms/frame) | 18.96 | 18.62 |
| NV2A total (ms/frame) | 67.97 | 66.19 |
| GX2 draw (ms/frame) | 2.28 | 1.90 |
| GX2 total (ms/frame) | 12.85 | 12.94 |

These are single Cemu runs with the same automated route and different
soundtrack selections. FPS uses heartbeat deltas between the first and
last records in race frames 100–660 after pilot phase 6. Phase times
are weighted by `profile_frames`. The small FPS difference can include
run-to-run variation. These measurements do not establish Wii U speed.

### Compact RPX for Aroma

The 97 generated units use `-Os -mcpu=750 -mtune=750`,
`-fomit-frame-pointer -fno-fast-math -ffp-contract=off`. SSE comparisons
depend on NaNs and signed zero. The compiler can share the load and
store helpers across a translation unit. Native game hooks keep `-O3`.
The SSL recovery and page-permission checks remain enabled.

The previous build produced Wii U error `160-2200` immediately after
Wiiload transfer, before a title screen or fresh LAN telemetry. Its RPX
passed section CRC checks. A larger executable is a suspected factor.
No fixed loader limit or hardware fix has been established.

| LAN build | Uncompressed code bytes | WUHB bytes |
| --- | ---: | ---: |
| Previous hardware baseline | 42,555,528 | 17,440,036 |
| Forced inline with `-O3` | 83,269,992 | 29,554,804 |
| Earlier compact build with `-Os` | 23,711,348 | 11,368,484 |
| Native-rate SSL and draw reuse | 23,713,028 | 11,369,892 |
| Bounded SSL prefill | 23,713,632 | 11,369,780 |

To isolate a launch failure, check the file length printed by Wiiload,
the first screen, and the timestamp of the first new LAN log entry.
If the compact build fails too, compare it with the earlier working
binary under the same Aroma and Wiiload setup.

Both compact files passed the 25 section CRC checks and contain the
matching RPX. Cemu 2.6 passed all 10,308 checks in 12 suites. The
manual package presented 866 frames in a startup test. The LAN pilot
completed 383 race frames on `crash1.rws` with 4,581 presentations in
total, zero NV2A rejections, render errors, dropped frames or AX
underruns and six SSL starvation events. Both packages reported
`top10=off`. The compact build still needs a hardware launch test.

### Previous Cemu 2.6 measurements with core 617e841 and forced inlining

All 10,308 checks passed in 12 suites, including the 13 DirectSound
stop checks. The manual package booted and presented 710 frames in a
short run. Both binaries reported `top10=off`. Only the LAN binary
linked the input driver and takeover code.

The LAN driver completed 2,221 race frames on `crash1.rws`. The run
presented 5,482 frames in total, accepted 335,209,637 NV2A commands
and recorded zero rejections, render errors, dropped frames or AX
underruns. SSL advanced from 413 to 421 packets across frames 4,243
through 4,263. The log showed an impact resume, EOF for track 22 and
an open for track 38. The last sample showed an active voice and 944
SSL packets. Only the contract deliberately injected a bad segment.

| Cemu measurement | Previous run | This build |
| --- | ---: | ---: |
| FPS over roughly 2,200 race frames | 6.80 | 7.05 |
| FPS over race frames 300–2,100 | 6.65 | 7.14 |
| Guest CPU ms/frame over race frames 300–2,100 | 61.50 | 43.44 |
| SSL starvation events over the full run | 43 | 80 |

Race positions are relative to pilot phase 6. FPS uses presented-frame
and elapsed-time deltas between heartbeats. Guest time weights the
runtime samples by `profile_frames` using the queued frame counter.
The runs used different tracks for music and encountered different
collisions. The higher SSL starvation count warrants further testing.
Verify sustained playback and performance separately on a physical Wii U.

## Sound bank loading and DirectSound stop diagnostics

Use core `2e5c26b` or later. During the transition from `single.awd` to
`US/C3_V1/sound.awd`, the game waits in `0020B590` for GetStatus to clear
bit 0. DirectSound can acknowledge a voice interrupt while its manager is
busy and leave the stop flag (`0x8000` at object offset `0x12`) set. The
core retries idle delivery while a stopped non-persistent voice remains
linked. The guest driver still owns the flags and the wait.

The LAN executable wraps the translated `002FC090` only to observe the
blocking call site. It checks the elapsed time every 256 polls and queues
one `td_stop_wait` record per sustained wait over 100 ms. The heartbeat
publishes the returned status, flags, handles, list, manager busy count,
last handle mapping, format and hardware state outside the DirectSound
critical section. Compare this with the core's `apu_stop_wait` record.
A hardware descriptor can already be idle while the guest is waiting.

To exercise this diagnostic in a configured build, run
`cmake --build build-td-port --target td_stop_contract` from the parent
directory. Launch `td_stop_contract.rpx` in Cemu and check
`sd:/td-stop-probe.txt`. The test calls the translated status function
with synthetic data, including a 120 ms wait, completion and an ordinary
playback query. Its handles are fixture values. Neither package includes
the test executable.

## Build on Windows

1. Install devkitPro MSYS2, devkitPPC, wut, Wii U tools, Ninja, CMake and Python 3.11+ with the upstream Python dependencies.
2. Place takedown-weewoou, xboxrecomp-wiiu and a separate xboxrecomp checkout side by side. Follow the runtime's tools/recomp-cafeos/README.md to prepare the CafeOS generator patches in xboxrecomp. Use the matching APU headers. Do not edit the runtime checkout.
3. Extract your own legally obtained Xbox disc to a private game directory alongside the three checkouts. Keep original paths. Run from their parent in PowerShell. Use a fresh output directory for each analysis.

~~~powershell
python .\takedown-weewoou\tools\generate.py .\game\default.xbe --out .\private-td
powershell -ExecutionPolicy Bypass -File .\takedown-weewoou\build.ps1 -Generated .\private-td\gen -LanHost 192.168.1.20
~~~

Use your PC's IPv4 address for -LanHost. Override -Runtime, -Upstream, -Devkit, -Output or -Jobs as needed. Without -Generated the script reuses an existing private game_recomp/gen. Default build-td-port contains takedown_weewoou.rpx, takedown_weewoou.wuhb and takedown_lan.wuhb. The standard build uses physical controls. The LAN target adds the diagnostic driver, stop probe and optional receiver fallback. Without it use debug-ip.txt. Rebuild from the same executable revision as the SD copy. Other revisions are unverified.

## Aroma and Cemu

Copy one WUHB into sd:/wiiu/apps/takedown_weewoou/ and your entire extracted game under its game/ folder so game/default.xbe exists. Use the same tree on Cemu's virtual SD. Keep writable space for saves and xr-default-main.log. For diagnostics on a trusted LAN put the receiver IPv4 on the first line of debug-ip.txt in the app folder (overrides the fallback), listen on UDP 44052 and launch the LAN build from Aroma or Wiiload. Remove that file for offline operation. Sending a WUHB does not transfer game data.

Performance and compatibility are experimental. Cemu measurements do not predict Espresso speed.

## Native hooks

The default build enables PowerPC C replacements and privately generated native kernels. Use build.ps1 for configuration and pass -Python with the interpreter path if needed. Use `-NoHle` for a translated baseline. CMake checks the SHA-256 of each translated body before renaming the original definition in a private build copy. A mismatch stops the HLE build. The direct call sites resolve to the native symbols, including calls inside the same translation unit. The port registers the same functions with `xr_register_hle_hook` for indirect calls. The external runtime and original generated files stay unchanged.

| Guest address | Work performed | Fallback |
| --- | --- | --- |
| `00307617` | Refills the bit reservoir in one update and consumes the requested bit count | Short packets requiring guest callbacks, unsafe memory or aliasing |
| `002CD892` | Converts a planar 16×16 4:2:0 tile, sharing chroma products across each 2×2 group and preserving Q15 rounding and final SIMD state | Unsupported coefficients, pitches, mappings or overlapping buffers |

### XMV playback and EA Trax on PowerPC

The native build uses the portable C WMV2 and WMAv2 decoders from
[FFmpeg n6.1.2](https://github.com/FFmpeg/FFmpeg/tree/n6.1.2)
(LGPL 2.1 or later). No host decoder, process or network service is needed
during playback. To build the private static library, run the following in
devkitPro MSYS2 from the parent of the port, before running build.ps1.
Use a clean FFmpeg source checkout and a new output directory.

~~~sh
export DEVKITPPC=/opt/devkitpro/devkitPPC
mkdir -p build-td-port
bash takedown-weewoou/tools/build-wmv.sh /path/to/FFmpeg-n6.1.2 build-td-port/ff6
~~~

With HLE enabled, CMake picks up `ff6/libwmv.a` in the build directory.
For a different location set `TD_FFMPEG_DIR` to the directory containing
the archive and headers. Without the library the build uses the previous
local specialization of 51 translated functions. The static recipe uses
private decoder symbols and is specific to this version. Preserve the
FFmpeg license, corresponding sources and relinking materials if
redistributing a statically linked work. Keep game assets private.

The packet scheduler at `002CCB1C` still handles guest I/O, audio and timing.
At `002CF71D` the port validates the XMV picture length and output planes,
converts little-endian packet words and supplies the WMV2 flags and slice
count. The native decoder handles picture headers, VLC, inverse quantization,
inverse transforms and motion compensation. It retains a reference for
all-skipped P pictures. It writes planar YUV420 to the guest presentation
buffers. The original scheduler swaps those buffers and the existing
conversion path handles RGB. The native build never switches to the
translated picture decoder mid-stream. This path supports one active movie.
Check for `wmv2_open`, `wmv2_error` and `wmv2_bad_picture` in the log.

For differential testing, define `TD_VIDEO_CHECK` only on a private
test target. Use a private Cemu SD directory. Create an empty
`td-reference.flag` in the SD root, run through the introduction and
menu, then remove the flag and run the same build again. The first run
creates eight private `td-yuv-*.tmp` reference frames. The second compares
every Y, U and V byte before RGB conversion. Each resolution skips flat
lead-in frames. Both runs share the RGB conversion path. Verify with
`python tools/check_video.py reference.log candidate.log` and remove
the temporary frames, including the two private `td-preview-*.yuv` captures.
The default verifier requires exact equality. The separate `--max-delta 1`
mode checks complete samples, both native streams and a one-level bound.
Keep those frames and generated sources out of Git.
The `video_pace` counter measures calls at the conversion boundary.
Use `presented` from heartbeat records to estimate screen FPS.

#### Espresso build and phase timings

Rebuild the archive in a fresh directory after changing compiler options.
The native FFmpeg recipe uses `-O3 -mcpu=750 -mtune=750 -ffast-math` for
the video library. WMA synthesis, windows and transforms use
`-fno-fast-math -ffp-contract=off` to preserve the order of operations.
The movie conversion hook processes a full 640x480 or 640x352 picture
when the guest requests the full coded dimensions at the known call site.
Cropped or noncontiguous buffers retain the original tile path.
`xmv_output` reports the first destination addresses and fast-path choice.

Cemu run 509 used the optimized archive and runtime 738343f. Run 505 used
the previous native decoder. Guest time is weighted by profile frame count
in heartbeat windows for each clip. Short presentation windows include
repeated images. A 48-interval sample at the video conversion boundary
took 1,623 ms for the introduction and 1,665 ms for the menu.

| Clip | Guest ms before | Guest ms after | Decode µs | Convert µs | Upload µs | Presented FPS before / after |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| englis30.xmv | 11.36 | 7.11 | 894 | 1177 | 68 | 57.50 / 59.70 |
| _FEMain.xmv | 11.47 | 8.30 | 1723 | 904 | 159 | 59.38 / 59.30 |

The three XMV timings are per profiled presentation frame. The upload
counter covers matching texture cache misses, including flush and cache
insertion. The paired reference run 508 and candidate 509 reproduced
the previous 453 one-level YUV differences. Four of eight comparisons
were byte-exact and all eight passed the one-level check. This comparison
precedes RGB conversion. Console speed and the rear-view camera still
require a hardware run.

#### Cemu measurements

Runs 502 (translated reference) and 505 (native WMV2) used a private
Cemu fixture. The first 48 conversion intervals after warmup took
3,033 and 1,734 ms in the introduction, 5,798 and 1,634 ms in the menu.
The native run also captured a planar preview at the end of each interval.
Heartbeat FPS includes repeated images and uses the first and last
presented counters while the last opened file matched the clip.

| Clip | Conversion calls/s before | After | Presented FPS before | After |
| --- | ---: | ---: | ---: | ---: |
| englis30.xmv | 15.83 | 27.68 | 11.80 | 57.50 |
| _FEMain.xmv | 8.28 | 29.38 | 7.48 | 59.38 |

All eight frames contained nonuniform luma. Four matched exactly.
The strict comparison failed on the other four. Across 3,194,880 bytes,
453 differed by one level and none differed by more. Both later previews
showed coherent images (intro logo and menu traffic). No WMV2 error or
bad-picture event occurred. These figures do not measure physical Wii U
performance. Rear-view camera operation still needs a console retest.

#### Earlier translated specialization

In runs 496 and 497 the reference used translated video routines and
the candidate enabled the 51 replacements. Both used the same tile
conversion, input fixture and 512 MiB reservation. Four non-flat frames
per resolution matched across all 3,194,880 YUV bytes. The comparison
covers the sampled decoder output before RGB conversion only.

| Video | Presentation FPS, reference | Presentation FPS, candidate | Conversion calls/s, reference | Conversion calls/s, candidate |
| --- | ---: | ---: | ---: | ---: |
| englis30.xmv | 15.13 | 6.66 | 17.91 | 15.40 |
| _FEMain.xmv | 7.24 | 9.23 | 8.73 | 10.20 |

Presentation uses the first and last heartbeat naming each movie. The
short intro is sensitive to transition timing. Conversion rates cover
64 intro frames and 128 menu frames after sampling. The menu improved,
while the intro regressed in this pair. These figures cannot predict
console performance. A short repeat (498 and 499) reversed the intro
result, with 13.54 versus 19.14 presentation FPS and 15.62 versus 18.92
conversion calls/s. A consistent intro speedup is unconfirmed.

The runtime passed 10,035 Cemu checks in 11 suites.

### Race profile and active kernels

The default and LAN builds retain five earlier hooks and 51 video entries. Alongside the two above,
the port specializes audio routines `0030B61B` and `0030B817` and the
race workload `000367C0`. Run 539 studied the four routines below. The two audio entries returned to translated execution in run 544.
The previously intercepted leaf routines `003098B5` and `0030C891`
accounted for over 2.35 million calls combined in the sampled intervals.

The diagnostic Cemu run reached 625 race frames. Starting 300 frames
after the grid marker, 71 reports included a race Top-10. Among the
larger candidates, `000367C0` accounted for 2,086,741 microseconds
of self time over 1,128 calls in the 39 reports listing it. These are
profiled samples, not a speedup measurement or an Espresso benchmark.

The build specializes fingerprinted copies in chunks 0002, 0003, 0015, 0017, 0086 and 0089
outside the repository. The race loop keeps registers local between
callbacks and unrolls packed float operations into four PowerPC lanes
with contraction disabled. Checked guest page pointers expire across
calls. Unaligned and unmapped accesses retain the runtime fallback.

In a private TD_CHECK build, run
`python tools/check_audio.py path/to/single-run.log` to verify the active
generated kernels. The test records reads, compares writes and callback
state, and checks the final registers byte for byte. An incomplete trace
or mismatch fails the check. Only non-nested calls are sampled.

#### Active race selection and replay

Run 539 used a separate translated profiling fixture with
`XR_PROFILE_TOP10=1`. The driver completed 623 race frames and recorded a
particle event at race frame 466. The selection uses 82 Top-10 reports
starting 300 presentations after the first heartbeat with ident0.awd.
Rank by reported self time, excluding existing hooks and routines below
100 microseconds per call. For example, 0003A840 accounted for 602,467
microseconds over 64,575 calls, only 9.3 microseconds each. Reports omit
functions outside each interval's top ten.

| Address | Observed work | Calls | Self time (µs) | Replay |
| --- | --- | ---: | ---: | ---: |
| 00034130 | Six-way update with packed vector operations | 2,394 | 1,913,224 | 8/8 |
| 0030780D | Multiply, round, limit and emit 16-bit samples | 2,568 | 1,667,435 | 8/8 |
| 003065CA | Audio buffer traversal, callbacks and fills | 2,568 | 1,479,111 | 8/8 |
| 001ADA40 | Nested list traversal and object callbacks | 1,334 | 567,820 | 8/8 |

The port generates specialized C from local fingerprinted bodies.
The packed stack path reads four little-endian lanes from a checked page.
It falls back for misalignment and page crossings. Indirect calls capture
the local stack pointer before pushes. External calls and the switch's
indirect tail exit publish register state. The audio kernels retain guest
rounding. Run 540 matched eight calls per routine in TD_CHECK, including
the three existing kernels. This checks sampled executions only.

### Cemu verification

Run 490 matched all eight sampled executions for each of `000367C0`,
`0030B61B` and `0030B817`. For the race kernel the eighth comparison
consumed all 13,129 recorded bytes. The two hand-written routines matched
256 samples each. The input fixture and 512 MiB MEM2 reservation were
limited to the test executable. The release and LAN packages at that revision used normal
controller input and disable Top-10 profiling.

In a separate test build, defining `TD_CHECK` on the hooks replays the first 256 eligible calls for each of the two hand-written hooks through the translated routines. Each comparison covers the relevant general registers, published frame, MMX and XMM state, stack saves and written bytes. Check the log for `telemetry=hle_check` at samples 1 and 256 for both addresses and for any `equal=0` records. These are sampled checks, not an exhaustive proof. Neither package target enables test input, memory pressure or differential replay.

### Previous two-hook Cemu measurements, 2026-12-31

Both tests used the same extracted game, scripted controller fixture and 512 MiB MEM2 reservation. The first draw used RGBA8 (0x1A). Run 463 used translated functions. Run 467 enabled both native hooks and passed 256/256 comparisons for each. The ordinary and LAN WUHB files were checked separately for the absence of the input fixture, memory reservation and differential checks.

| Window | Translated FPS | Native FPS | Native frames / seconds | Guest ms per frame before → after |
| --- | ---: | ---: | ---: | ---: |
| englis30.xmv | 6.28 | 8.11 | 65 / 8.018 | 165.96 → 124.28 |
| _FEMain.xmv | 1.94 | 2.52 | 43 / 17.041 | 505.18 → 393.70 |
| CAR1.bgv | 5.14 | 8.89 | 54 / 6.074 | 152.91 → 58.91 |
| TrD_ENG.xmv | 4.66 | 8.83 | 80 / 9.055 | 211.98 → 111.22 |
| Race after crash1.rws | 5.77 | 7.40 | 113 / 15.261 | 99.93 → 60.04 |

FPS uses the difference in presented frames divided by elapsed time between the first and last heartbeat with the indicated last file. The race window uses ident0.awd after crash1.rws. Guest time is the profile-frame-weighted mean for those intervals. The race difference was +28.4%. These are short single-run observations. Loading, controller timing, host workload and scene transitions vary, so the difference cannot be attributed solely to the hooks. No physical Wii U measurement was made for this revision.

Run 467 presented 1,384 frames and accepted 30,810,952 NV2A commands. It recorded zero NV2A or push-buffer rejections, dropped frames, render errors, memory faults or AX underruns. One SSL starvation remained. Both runs logged a failed 2 MiB guest VM reservation and continued into the race. Cemu also logged a host audio device enumeration error during startup. The test checks counters, not audible output.

The separate Cemu runtime regression on core 95fe576 passed all 9,712 checks across 11 suites. These checks are independent of the 512 live HLE comparisons.

### Espresso-oriented specialization and GX2 arena

The selected build uses -O3 with floating-point contraction disabled for game_hle_hooks.c. On runtime 30d63cb with the final packing adjustment, the HAL validates exported lanes while packing and grows overflow runs within the MEM2 budget. The producer still flushes each used run and the presenter invalidates it before consumption.

Replay passed 152/152 additional checks and 512/512 original checks. The Cemu contract regression passed 9,728/9,728 checks including 551 adapter checks. Timed fixtures disabled replay and used scripted input with a 512 MiB MEM2 reservation. Both controller builds were checked for the absence of replay, pressure and auto-input markers.

| Cemu window | Two hooks (467) | Selected (473) | Compact experiment (476) | Selected guest ms | Selected submit ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| englis30.xmv | 8.11 | 3.88 | 5.99 | 264.14 | 0.06 |
| cri_rw30.xmv | 39.43 | 52.82 | 35.69 | 15.50 | 0.06 |
| _FEMain.xmv | 2.52 | 4.22 | 2.28 | 230.28 | 0.45 |
| CAR1.bgv | 8.89 | 10.12 | 11.93 | 43.52 | 13.07 |
| TrD_ENG.xmv | 8.83 | 14.31 | 6.85 | 67.81 | 0.20 |
| Race after crash1.rws | 7.40 | 7.36 | 5.57 | 63.05 | 14.66 |

The three run columns are presented FPS using the same file windows described above. The compact experiment changed both kernel optimization and clipping instruction order. The selected configuration was faster in the menu and race than the compact experiment. Compared with the two-hook baseline, the first movie regressed and the race was essentially flat. Vertex submission increased from 14.37 to 14.66 ms in the race. No Espresso speedup has been established. Short windows include transitions and can vary between runs.

Run 473 presented 1,578 frames, including 105 over 14.268 seconds in the race window. It accepted 31,119,356 NV2A commands with zero NV2A or push-buffer rejections, dropped frames, render errors, SSL starvations or AX underruns. As before, a 2 MiB virtual reservation failed once and the game continued.

### XMV video output

The production and LAN builds write full RGB frames into guest memory. The previous planar-only route reported successful draws in Cemu but produced black video on a Wii U. It is disabled for this port. Native WMV2 decoding remains enabled.

Full frames use two disjoint row bands aligned to the 4:2:0 chroma grid. The guest thread joins the helper before returning. LAN telemetry reports `full=3` for parallel conversion, `full=1` for serial conversion and `full=0` for the tile path. `xmv_yuv_convert_us` includes thread creation and completion.

For aligned full frames on Espresso the converter uses a bounded Q15 saturation table and allocates complete 32-byte output lines with dcbz. Odd alignment and padded layouts that cannot guarantee line ownership retain the scalar converter. Cemu runs 520 and 522 measured median conversion costs of 514 and 474 µs respectively in the first ten 352-line menu intervals. These samples measure conversion only. The second run also had a higher video decode cost.

The Cemu fixture checks the final RGB buffer against the serial converter. Runs 520 and 522 matched every byte of four non-black 640×480 frames and four 640×352 menu frames. This checks guest output before scanout. Actual Wii U display and timing need hardware verification. The 11 core suites passed 10,092 checks in run 518.

### GX2 submission check

With the tiled Espresso adapter, Cemu test 516 reached crash1.rws and presented 21 frames after the race marker. Median vtx_submit_us across the first five progress intervals after ident0.awd was 17,178 µs versus 17,748 µs in historical run 492. These short emulator samples do not establish a console speedup. The fixture recorded 3,836 planar draws, 49,094,610 accepted NV2A commands, zero rejections, dropped frames or render errors. Only the fixture uses scripted input. Both release packages disable Top-10 and use normal controller input.

### Eight Cemu runs with core 1ad2a65

The WMV2 input packet reuses exclusive FFmpeg storage and restores the
required zero padding on every picture. Shared buffers stay with the
decoder. The output conversion still uses two workers. The private fixture
timed 48 conversion intervals after warmup, in milliseconds. These are
playback intervals including pacing, not decoder CPU times.

| Run | Configuration | Intro | Menu |
| --- | --- | ---: | ---: |
| 531 | Previous native build | 1765 | 1735 |
| 532 | Three conversion workers, reverted | 1720 | 1633 |
| 533 | Two workers and reusable packets | 1778 | 1720 |
| 534 | Retired linear image reuse | 1692 | 1663 |
| 535 | Critical section index and polling backoff | 1717 | 1673 |
| 536 | Shared immutable BC sources | 1622 | 1700 |
| 537 | Translated video reference | 3700 | 6107 |
| 538 | Final native build and uncontended mutex fast path | 1703 | 1685 |

Runs 537 and 538 compared four nonempty frames at each resolution.
Four matched exactly. Across 3,194,880 YUV bytes, 453 differed by one
level, matching the previous native decoder result. The independent
RGB conversion check matched on all eight sampled frames.
The final build passed 10,111 Cemu checks in 11 suites. Only the
private fixture uses scripted input. At that revision both distributed variants left
Top-10 profiling and automated input off.

After the ident0.awd marker in crash1.rws, median texture time fell
from 38.51 to 24.65 ms between runs 531 and 538. Guest time rose from
108.87 to 112.44 ms. Presented FPS over six heartbeat samples went from
5.16 to 4.78. The final short race had no GX2 rejects, drops or render
errors. These short windows do not establish a gameplay speedup or
verify the earlier hardware stall at 1,775 presentations.

### Unprofiled race comparison

Runs 541 and 543 used the same scripted Cemu fixture with Top-10 off.
The script recorded particle events at race frames 463 and 466. Run 542
was discarded because its driver counted menu frames from a stale marker.
The replacement driver required a fresh log and car selection before
accepting the race marker.

| Window | Previous FPS | Four new hooks FPS | Previous guest ms | New guest ms |
| --- | ---: | ---: | ---: | ---: |
| Grid through frame 530 | 6.04 | 5.41 | 74.95 | 83.56 |
| From frame 300 | 5.08 | 4.55 | 95.11 | 105.80 |

FPS uses presentation deltas between heartbeats, ending at 530 and 529
respectively. CPU times are weighted by profile frame count. This pair
showed a slowdown, with NV2A and texture times also increasing. The
measurements do not isolate hook cost or predict physical Wii U speed.
Run 543 had zero NV2A rejects, GX2 drops and render errors. Regression
540 passed 10,111 checks in 11 suites. Both packages in that test used manual
input with the profiler disabled.

### Streaming audio fallback and contract

The console log stopped at 241 SSL completions while AX kept accepting
the combined mix. Run 549 left 003065CA and 0030780D in the
original translation unit. This preserves the guest's callback, stack,
rounding, sample stores and register semantics. Neither function directly
publishes the APU's SSL completion count. The earlier Cemu run 543 with
both hooks enabled reached 300 packets, so the hardware cause is unproven.

For a private Cemu build, run
`python tools/check_ssl.py <core>/src/xr_apu_mmio.c --emit <build>/probe.c`.
For the port with impact recovery, use the name `xr_apu_mmio.c` in
a private output folder and put that folder first on the include path
for `src/td_ssl_state.c`. This builds the probe and recovery together.
Link that object before the core archive in the test executable only. Run
`python tools/check_ssl.py <single-run.log>` after at least 60 seconds
of racing. Each rolling 30-second window must show packet completions,
bank completions on stream 0x46 and nonzero contributions from that
voice in mixer blocks accepted by AX. Other effects alone cannot pass.
This measures activity, not track identity or gapless playback.

In run 544 (531 race frames), SSL completions rose from 148 to 283,
voice banks from 107 to 244 and active periods from 75,439 to 151,339.
A plateau near 178 packets lasted about 26 reports before recovery.
The probe is absent from both deployment packages.

### Impact audio recovery and race kernels

Run 547 reproduced the stall with both audio hooks already disabled.
Run 548 recorded an active paused stream with both banks populated and
no voice lock immediately after the particle pass. Its cursor stayed
at 1738 in segment 4. Reverting the audio hooks alone was insufficient.

The earlier timed workaround could shorten an intentional pause.
Current builds follow the radio phase transition described above.
The LAN package logs `td_stream` and both variants log
`td_impact_resume` when the worker clears the pause bit.
The `--active-only` option in check_ssl.py excludes intervals crossing
a voice stop or restart.

Run 545 recorded 66 translated Top-10 intervals from 300 frames after
the grid. Times are sampled self time for intervals listing each routine.

| Routine | Work | Calls | Self time (µs) | Run 546 |
| --- | --- | ---: | ---: | ---: |
| 0003A840 | Vector comparisons and shuffles | 79,873 | 620,308 | 8/8 |
| 00044170 | Strided particle vectors and point commands | 576 | 342,411 | 8/8 |
| 001C7710 | Indexed record traversal and writes | 342 | 10,612 | 8/8 |

001C7710 appeared once in this profile and 23 times in run 539.
The three functions use fingerprinted local C specialization with
checked pages. Vector loads fall back on unaligned or crossing accesses.
Run 546 matched eight samples for all eight generated kernels. The
shipping builds omit differential replay, timed Top-10 and test input.

Final run 549 completed 1,804 race frames in 362.47 seconds (4.98 FPS).
Two impact recoveries occurred. The strict mixer test passed all 323
rolling windows, including eight stream restarts. SSL completions rose
from 144 to 1,082, nonzero periods from 69,252 to 554,111 and banks from
97 to 1,032. There were 46 late SSL refills and zero AX underruns.
This does not establish gapless playback. NV2A accepted 249,621,105
methods with zero rejects, and GX2 reported no drops or render errors.
The separate Cemu regression passed 10,111 checks across 11 suites.

On the first roughly 530 race frames, run 544 measured 5.76 FPS and
85.42 ms weighted guest time, versus 5.44 FPS and 94.41 ms in run 549.
The new kernels have no demonstrated overall speedup. The final run
also kept the mixer working through a previous long pause.

### Impact audio recovery

The port accepts either populated bank for a previously playing, unlocked music voice after an impact and three advancing game updates. Use the matching core with transactional SSL alternate-bank selection. A never-played menu voice remains paused.

### Earlier EA Trax and LAN validation

Both local XWB v3 banks contain 22 ASF entries each. All 44 stream headers report format tag 0x0161 (WMA2), stereo, 44.1 kHz. The accelerated 0030780D synthesis and PCM output path uses direct checked pages and signed 32-bit rounding with the guest rounding mode. Exceptional inputs retain the x87 helper. The 003065CA callback path remains translated. This does not replace the entire WMA decoder or establish a sub-millisecond decode time.

Core regression 550 passed 10,131 checks in 11 Cemu suites. LAN run 551 reached crash1.rws without host input. From the first ident0.awd heartbeat to the last, 539 presentations took 91.667 seconds (5.88 FPS). Weighted guest time was 76.17 ms. SSL packets advanced from 132 to 299 with ten late refills, one impact resume and zero AX underruns. NV2A accepted 107,903,851 methods without rejection. GX2 reported zero drops and render errors. These are emulator measurements with different input timing from earlier fixtures.

Diagnostic run 552 passed all 58 rolling SSL windows. It did not exercise the particle kernel. Run 553 exercised all nine differential kernels (8/8 each), the single-bank resume predicate and synthetic takeover. A particle event at race frame 469 was followed by impact recovery. Nonzero voice 0046 periods rose from 121,021 to 143,501 after recovery. The strict test failed earlier in this run when the guest idled the voice for about 31 seconds (packets stayed at 134). Active-only verification passed 27 windows. Do not infer uninterrupted music or physical controller validation from this run.

Use TD_CHECK on the hook source, TD_SSL_CHECK on the private mixer probe and TD_PILOT_CHECK on the private pilot to repeat the diagnostics. Validate logs with tools/check_audio.py and tools/check_ssl.py. The latter defaults to strict verification.


### Native WMAv2 and stream completion

Rebuild the private archive with the updated `tools/build-wmv.sh` in
a new directory. Use the default `ff6` directory on a fresh build or
configure CMake with `-DTD_FFMPEG_DIR=/path/to/output`. A video-only
archive leaves audio on the translated decoder. Check for
`CONFIG_WMAV2_DECODER 1` in the generated config.h. The audio backend
uses `AV_CODEC_ID_WMAV2` and runs on PowerPC with `-O3 -mcpu=750 -mtune=750`.

The port verifies the local function signatures before replacing the
decoder entry points. The guest keeps ownership of the XWB files, ASF
fragment callback, XMedia packets, playlist and SSL submission. The
adapter in `src/td_wma_guest.c` collects up to 128 bytes per callback.
For the audited stereo formats it supplies complete blocks to FFmpeg,
keeps separate state for up to four decoders, and returns interleaved
little-endian S16. The supported blocks are 7,431 bytes at 44.1 kHz
and 6,827 bytes at 48 kHz. Unknown formats retain the guest path.
Seeking resets the decoder and queued PCM. EOF drains the remaining
synthesis output once. The LAN heartbeat reports cumulative
`td_wma_cost` counters. Divide the change in `decode_total_us` by the
change in `presented` over the same active playback window. This
measures decoding and conversion to S16, excluding guest demux and AX.

For a private comparison build use `-DTD_WMA_CHECK=ON` with HLE and the
new archive. This mode keeps guest PCM for playback and compares both
channels in memory. Use `python tools/check_wma.py <log>`. Turn the
option off before measuring performance or packaging. Cemu comparison
559 passed 59 non-silent checkpoints across both sample rates, with
three zero-offset alignment measurements. At the last checkpoints
1,933,312 stereo frames were compared. The largest absolute S16
difference was one quantization step. The PCM is not bit-identical.

#### Why the playlist stopped after an impact

The in-game radio and the hardware voice have separate pause states.
In Cemu run 562 the voice resumed while the radio stayed in phase 9
with player state 4. On EOF the XMedia callback had finished, the
queue count and all 32 pending slots were zero and the stream state
was 14. A delayed resume set the empty stream back to state 11.
There was no new packet that could complete it again.

Two local specializations check the translated function fingerprints
before applying the following rules.

- In the single-player race update at `00154A70`, observe entry into
  phase nine and the game's own resume path. Leave the player flag
  and controller data unchanged.
- At `00152F30`, before calling `001CE9F0`, route a terminal stream with
  its final packet acknowledged, no queued buffers and no pending packet
  slots to the game's existing end handler. The game chooses the next
  entry and may play a DJ interlude first.

For a private Cemu transition run, instrument the core mixer using
`tools/check_ssl.py --emit` in an external test directory. Run the
diagnostic driver through a natural track ending. Validate the log with
`python tools/check_wma.py <log> --transition`. The check requires the
track EOF, an idle acknowledgement with both registers read, a fresh
wave-bank read, a different music entry and increasing SSL packets,
voice-specific non-silent periods and bank completions. Neither an
interlude alone nor engine audio can pass it. The private PCM probe
is absent from both deployment packages.

#### Cemu validation on core 13ac802

The core passed 10,154 checks across 11 suites (runs 554 and 566).
The private build also passed the radio hold, single-bank resume and
controller takeover checks in run 565. The normal package has no
pilot, takeover test, mixer probe or UDP target. Top-10 is disabled
in both packages.

In run 564 on crash1.rws the radio returned to playback three times
after an impact. The game drained 691 compressed blocks of track 9,
acknowledged idle at 811 SSL packets, played a 48 kHz interlude and
opened track 1 from the wave bank. Voice 0046 produced fresh nonzero
PCM. The packet counter advanced from 861 after the interlude to 952
over the next 37 seconds. The 6,594 presentations included 352,277,894
accepted NV2A commands with zero rejected, dropped, render errors or
AX underruns. The 2,414 race presentations took 368.411 seconds.

| Active window | Presentations | Blocks | Decode and S16 conversion per presentation |
| --- | ---: | ---: | ---: |
| Menu phase | 2,477 | 85 | 0.069 ms |
| First race track | 1,760 | 688 | 0.777 ms |
| Second race track | 252 | 97 | 0.754 ms |

Measurements use successive heartbeats inside each interval, excluding
partial intervals at the edges. The first track averaged 1.99 ms per
compressed block. These Cemu measurements do not establish hardware
speed. The run had 51 late SSL refills. All 241 active-only windows
passed. The strict 30-second test failed during the idle period between
the introduction and the race music (about 36 seconds). The music
transition test checked all 290 rolling 30-second windows from the
first song onward, including the DJ interlude. All three counters
advanced in every window. The test requires at least 30 seconds of
follow-up after fresh PCM appears for the second song.

The packaged normal build booted in run 567 with no pilot events.
The packaged LAN build entered crash1.rws unattended in run 568.
The race heartbeat interval covered 874 presentations in 125.977 s
(6.94 FPS including the pre-start sequence). With music playing,
599 presentations averaged 6.55 FPS. The 245 compressed blocks took
480,654 µs, or 0.802 ms per presentation. The menu averaged 52.99
presentations per second and 0.061 ms of decoding per presentation.
The LAN run ended at 5,149 presentations with 158,844,232 NV2A commands,
382 SSL packets and 13 late refills. No NV2A rejection, dropped frame,
render error or AX underrun was recorded. Use the longer instrumented
run above for the track change and impact checks.

### Stop and bank transition validation on core 2e5c26b

Cemu run 571 passed all 10,186 checks in 12 suites, including 19 new
APU checks and 13 diagnostics checks. The core fixture forced a stale
ACTIVE bit and an acknowledged but unprocessed stop, and verified a
fresh VOICE_ON, a second channel and unchanged packet counters on retry.
The separate port fixture observed one deferred status report at 120 ms.

The packaged LAN run 570 passed both bank opens and reached
`crash1.rws` and `ident0.awd`. It continued for 2,242 presentations in
330.712 seconds between the first drive heartbeat and the last, or
6.78 FPS in Cemu including the pre-start sequence. Two impact resumes
were logged. The final heartbeat at 414.486 seconds showed 6,488
presentations, 304,257,711 accepted NV2A commands, zero NV2A or
push-buffer rejections, zero render errors, zero dropped frames and
zero AX underruns. There were 44 late SSL refills.

Track 24 ended at 566 complete blocks. The log shows idle and both
trap reads for voice 0046, an XWB read, a DJ interlude and a fresh
stream for track 28. During the next 62.314 seconds, SSL completions
rose from 759 to 920 and WMA packets from 874 to 1,039. All 264
rolling 30-second windows from the first song showed advances in
presentations, SSL, WMA decoding and nonzero AX output. AX measures
the full mix. The private per-voice test above measures music separately.

The packaged standard build reached 1,107 presentations in boot test
572 with physical input only. ELF inspection confirmed that the driver
and GetStatus wrapper are linked only in the LAN package.

No prolonged stop or idle retry occurred in this gameplay run. The
retry path was exercised by the contract. Recheck on Wii U hardware
to establish the original timing and identify any remaining stalled
handle.

### EA Trax blocked behind an empty bank

On Wii U at presentation 2,583, track 17 stopped advancing before EOF.
WMA packets stayed at 900 and SSL packets at 892. Voice 0046 was active,
unpaused and unlocked with both segment counts zero. The trace reached
IRQ attempt 256 with A at `8001`, B at `0101` and `outstanding=2`.

The guest scans banks in order (`002F98F8`). The check at `002F8FFC`
reads byte 15 and requires a value of 1. A busy first bank ends the
scan before the completed second bank can be retired. The mask 2 covers
only B, so reasserting IRQ without restoring A cannot unblock this case.
The trace does not identify which earlier guest write left A busy.

Use core `e7c20b3` or later for the persistent empty-bank notification.
In the LAN log look for `ssl_refill_irq` with `empty_head=1 repaired=1`
for A (mask 2 for B), followed by `ssl_refill_resumed` with the same
generation. Compare later `td_wma_cost` and `apu_clock` packet counts.
An AX underrun count of zero alone cannot verify that music is playing.

For a private Cemu test, generate a copy of the mixer with
`python tools/check_ssl.py <core>/src/xr_apu_mmio.c --emit <private>/xr_apu_mmio.c --drain`.
Compile only the diagnostic `td_ssl_state.c` with that private include
directory before the external core source directory. The probe retires
A once through SET_SSL_A and sets its status back to busy while B
still has data. Run the LAN pilot into the race and check
`python tools/check_ssl.py <log> --drain --active-only`. The test checks
the status pair and mask, the first accepted audio after the retry,
and progress of WMA, SSL, voice-specific bank completions and nonzero
PCM before a decoder change or voice restart. Shipping builds use the
unmodified external include path.

The pre-fix Cemu probe (600) reproduced the two words and ownership
mask. The WMA count stopped at 321 and SSL at 233 despite 16 retries.
With the fix, probe 603 resumed on the first retry (169 VP periods,
about 113 ms). On the same decoder generation WMA advanced from 311
to 606 and SSL from 233 to 520. The number of 32-frame periods with
nonzero mixer contributions from voice 0046 rose from 115,831 to
281,652. All 102 eligible 30-second windows passed. The run recorded
30 late refills and zero AX underruns. The signal check measures the
mixer before clipping. Hardware playback still needs a console retest.

Cemu 2.6 passed 10,344 checks in 12 suites. The packaged manual build
booted with no pilot. The compact LAN package presented 4,866 frames
including a 674-frame driving test, with 129,837,371 accepted NV2A
commands, zero rejections, render errors, dropped frames or AX underruns,
and 17 late refills. Both packages kept the function profiler disabled.
Neither package contains the injected drain or per-voice mixer probe.

### Music refill after the last queued bank

The Wii U trace at frame 3814 stopped at 2,147 WMA packets and
3,445 SSL packets. Voice 0046 stayed active with both banks empty
for about 454 seconds. There was no decoder EOF. The trace did not
record the guest notifier bytes, so the precise lost wakeup still
needs a console trace.

The port attaches a source generation to the native 7,431-byte music
stream on its first successful block. EOF, failure and close disarm
that generation. Use the matching core with `xr_apu_watch_ssl`.
After a drain, `ssl_refill_irq` reports both notifier words, ownership
and the repaired mask. `ssl_refill_resumed` means new PCM actually
advanced. Check that WMA and SSL counts continue to increase. The
normal playlist transition remains responsible for EOF.

### Collision and visibility kernels on Espresso

Cemu profile 573 used native WMAv2 and the optional function timer.
Starting 300 presentations after pilot phase 6 in `crash1.rws`, 83
intervals with advancing music covered presentations 4431 through
4879 and included an impact. These sums count only intervals in
which a function made the Top 10. They are selection data, not
wall-clock savings.

| Guest VA | Operation | Intervals | Calls | Profiled µs |
| --- | --- | ---: | ---: | ---: |
| 001B23F0 | Classify eight corners against six clipping planes | 83 | 637,711 | 1,217,695 |
| 001B0F00 | Expand packed collision mesh points from the cell origin | 80 | 1,204,328 | 1,022,319 |
| 001B1050 | Sphere and triangle contact test | 77 | 361,762 | 967,054 |

The three native kernels are compiled into `game_hle_hooks.c`. The
generator fingerprints the original functions in chunk 0016 before
redirecting direct and indirect calls. Clipping uses Espresso Paired
Singles with separate multiply, add and subtract operations. The last
corner publishes the original scratch lanes. Point expansion retains
the exact division and the fourth lane. Sphere tests preserve guest
normalization and dot-product calls. Page mappings are checked and
reset across guest calls.

For a private differential build, define `TD_CHECK=1` only for
`game_hle_hooks.c` and run `python tools/check_audio.py --native-wma <log>`.
This mode requires all 13 race kernels when native WMAv2 bypasses
the three guest audio helpers. The default requires all 16 kernels.
The recorder runs the native kernel once, then replays the same inputs
through the original translation. It checks the order, addresses and
bytes of memory operations, register state and callback boundaries.
Only samples 1 and 8 and any exceptions are logged on each hook.

Cemu suite 577 passed 10,210 checks across 12 suites. Run 576 passed
8/8 comparisons per new function and 72/72 across the nine exercised
race hooks. Run 578 used a separate fault-injection image on
`crash1.rws`. It changed both bank-complete status bytes to busy on
voice 0046 at SSL counts 185 and 186. The first retry saw two
`8001` words, repaired mask 3 and resumed with 32 new PCM frames.
The gap measured 174 VP periods (116 ms). Between the last heartbeat
before injection and the end of this run, WMA packets went from
267 to 400 and SSL packets from 185 to 315. Neither packaged image
contains the injected fault, replay instrumentation or Top-10 timers.

Standard boot 579 reached 1,150 queued frames without a pilot.
LAN run 580 reached 6,507 presentations in 420.45 s, including
2,291 presentations after the driving phase started. It recorded
320,147,027 accepted NV2A methods, zero rejections, render errors,
dropped frames or AX underruns. WMAv2 advanced to 1,004 packets and
SSL to 896. Track 21 finished and track 24 started. There were 43
late SSL refills and two impact resumes. No forced IRQ was needed.
The host logged an XAudio2 device refresh error at startup as in the
baseline. Audio progress was measured in the mixer and AX counters.

| Cemu, presentations after pilot phase 6 | Earlier LAN 570 | Updated LAN 580 |
| --- | ---: | ---: |
| 300 to 1,200, guest CPU ms/frame | 60.95 | 56.30 |
| 300 to 1,200, FPS | 6.805 | 6.327 |
| 300 to 2,100, guest CPU ms/frame | 64.56 | 61.65 |
| 300 to 2,100, texture ms/frame | 20.27 | 24.75 |
| 300 to 2,100, FPS | 6.606 | 6.651 |

Both runs used native WMAv2 with Top-10 off. Times are weighted
by `profile_frames` and FPS uses cumulative presentations and
elapsed milliseconds at the bounding heartbeats. Different tracks
and collision timings make this an indicative comparison. The
longer window shows 4.5% less guest CPU time and similar overall
throughput. Repeat on hardware to measure Espresso timing and
confirm recovery during a natural drain.
