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

* `game/Tracks/US/C3_V1/streamed.dat` provides a subset of environment
  meshes. The loader checks the headers of `CRASH1.RWS` and `Gamedata.bgd`
  in that folder. The road, rails, collision limits and traffic path are
  constructed from sector bounds using a closed Catmull-Rom curve. North
  and South select two starting points on this one circuit. Geometry can
  look misaligned. Missing sectors trigger an oval test course.
* `game/pveh/COMP/Car1.bgv` and `Car2.bgv` provide body strips, some
  window and mount information and a paletted paint texture. Wheels are
  procedural. Missing models use a simple box.
* `game/Data/Global.txd` provides shadow and smoke textures checked against
  `wiiu_cache/textures/textures.idx` and `textures.rgba`. Missing records
  fall back to BC3 decoding. The road uses a temporary grayscale material.
  The prototype uses vertex shading and glass tint. Full material lookup,
  dynamic reflections, distance fog and the original lighting are pending.
* The intro uses H264DEC with `wiiu_cache/video/f44bc161.264` and its
  companion `.idx`. Conversion from YUV to RGBA runs on the CPU. Missing
  video leaves the title screen. Audio loops one stereo PCM stream from
  `wiiu_cache/audio/0833f181.pcm` at 44.1 kHz and mixes an engine oscillator
  with a short sample from `Tracks/US/C3_V1/SOUND.AWD`. There is no full
  playlist or sound-bank interpreter.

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
  ticks. Steering, grip, gears, suspension, drag, boost, traffic following
  and pursuit are custom approximations. Collisions use lane limits and
  local vehicle projections. Impacts slow the simulation, orbit the camera,
  shorten the body and scatter debris. There is no mesh damage solver.
  Road Race ends after 150 simulation seconds. Crash Mode ends after one impact.
* CPU1 renders a snapshot while CPU2 works. Both cameras reuse the same
  256-byte-aligned meshes and GX2 display lists. The HAL matrix shader
  transforms vertices. Paired Singles project relative positions for
  camera culling and vehicle contacts. The TV target is 1280x720 and the
  GamePad target is 854x480.
* CPU0 loads the initial resources, streams PCM and feeds AX. The renderer
  uses the existing Wii U HAL and native culling code. No guest memory
  mapping, x86 register dispatcher or NV2A push buffer is needed.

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

### Measured LAN run, Cemu 2.6 Vulkan (AMD), 2027-01-02

| Mode | Frames | FPS | Mean frame time |
| --- | ---: | ---: | ---: |
| Intro | 66 | 38.32 | 26.099 ms |
| Menu | 101 | 60.15 | 16.624 ms |
| Garage | 102 | 60.11 | 16.636 ms |
| Route selection | 100 | 60.13 | 16.630 ms |
| Driving | 4708 | 59.88 | 16.701 ms |
| Impact camera | 4328 | 60.04 | 16.656 ms |

The pilot finished with 39 impacts and zero reported AX underruns. The loader
reported 36 environment sectors, 799 path samples and 1362 / 1335 car indices.
The TV and GamePad showed distinct views during impact, verified in the
visible windows despite the failed pixel probes. Audio verification used
AX counters. The figures cover this prototype only. Console speed, physical
controller routing, vibration and two-player play still need hardware tests.
