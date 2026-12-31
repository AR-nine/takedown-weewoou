# Takedown WeeWooU

Experimental, unofficial Wii U port launcher for Burnout 3: Takedown. This repository contains build glue and game-specific native hooks only. It links the external [xboxrecomp-wiiu](https://github.com/AR-nine/xboxrecomp-wiiu) runtime (tested at 849953f). No disc, game executable, generated game code, keys or runtime sources are distributed here. Keep all generated sources, binaries, logs and analysis files private. The Git ignore list allows only reviewed paths.

## Build on Windows

1. Install devkitPro MSYS2, devkitPPC, wut, Wii U tools, Ninja, CMake and Python 3.11+ with the upstream Python dependencies.
2. Place takedown-weewoou, xboxrecomp-wiiu and a separate xboxrecomp checkout side by side. Follow the runtime's tools/recomp-cafeos/README.md to prepare the CafeOS generator patches in xboxrecomp. Use the matching APU headers. Do not edit the runtime checkout.
3. Extract your own legally obtained Xbox disc to a private game directory alongside the three checkouts. Keep original paths. Run from their parent in PowerShell. Use a fresh output directory for each analysis.

~~~powershell
python .\takedown-weewoou\tools\generate.py .\game\default.xbe --out .\private-td
powershell -ExecutionPolicy Bypass -File .\takedown-weewoou\build.ps1 -Generated .\private-td\gen -LanHost 192.168.1.20
~~~

Use your PC's IPv4 address for -LanHost. Override -Runtime, -Upstream, -Devkit, -Output or -Jobs as needed. Without -Generated the script reuses an existing private game_recomp/gen. Default build-td-port contains takedown_weewoou.rpx, takedown_weewoou.wuhb and takedown_lan.wuhb. Both packages use normal controls. Only the LAN target embeds the optional receiver fallback. Without it use debug-ip.txt. Rebuild from the same executable revision as the SD copy. Other revisions are unverified.

## Aroma and Cemu

Copy one WUHB into sd:/wiiu/apps/takedown_weewoou/ and your entire extracted game under its game/ folder so game/default.xbe exists. Use the same tree on Cemu's virtual SD. Keep writable space for saves and xr-default-main.log. For diagnostics on a trusted LAN put the receiver IPv4 on the first line of debug-ip.txt in the app folder (overrides the fallback), listen on UDP 44052 and launch the LAN build from Aroma or Wiiload. Remove that file for offline operation. Sending a WUHB does not transfer game data.

Performance and compatibility are experimental. Cemu measurements do not predict Espresso speed.

## Native hooks

The default build enables PowerPC C replacements and privately generated native kernels. Use build.ps1 for configuration and pass -Python with the interpreter path if needed. Use `-NoHle` for a translated baseline. CMake checks the SHA-256 of each translated body before renaming the original definition in a private build copy. A mismatch stops the HLE build. The direct call sites resolve to the native symbols, including calls inside the same translation unit. The port registers the same functions with `xr_register_hle_hook` for indirect calls. The external runtime and original generated files stay unchanged.

| Guest address | Work performed | Fallback |
| --- | --- | --- |
| `00307617` | Refills the bit reservoir in one update and consumes the requested bit count | Short packets requiring guest callbacks, unsafe memory or aliasing |
| `002CD892` | Converts a planar 16×16 4:2:0 tile, sharing chroma products across each 2×2 group and preserving Q15 rounding and final SIMD state | Unsupported coefficients, pitches, mappings or overlapping buffers |

### Audio kernels on PowerPC

The controller and LAN builds register 21 hooks. The six reinstated audio
routines are specialized from verified bodies in chunk 0089. They execute
during startup as well as gameplay. Their operations include table walks,
bitstream processing, floating-point transforms and 16-bit output. The
profile addresses alone do not identify a RenderWare geometry workload.

The generator keeps guest registers in C locals and reuses checked guest
RAM pointers for recurring ESI, EDI, EDX and ESP accesses. A change of
4 KiB page refreshes the pointer. Calls and REP helpers invalidate these
mappings. Unaligned or unmapped accesses use the runtime helpers. Floating
point contraction stays off. Only the generator and helpers are tracked.

| Address | Sampled calls matched | Final replay bytes consumed |
| --- | ---: | ---: |
| 0030B61B | 8/8 | 134758 |
| 0030B817 | 8/8 | 30372 |
| 003098B5 | 8/8 | 2478 |
| 0030780D | 8/8 | 16292 |
| 0030C891 | 8/8 | 966 |
| 003065CA | 8/8 | 39778 |

These are Cemu 2.6 startup samples from a separate TD_CHECK executable
without scripted input. Replay compares recorded writes, callback boundaries
and final CPU state on the same reads. It does not prove equivalence for
all inputs. Run `python tools/check_audio.py path/to/single-run.log` on
one complete local diagnostic log. The runtime regression passed 9,958
checks in 11 suites. Neither package includes the input fixture, the replay
code or the memory pressure test.

In a separate 387-second Cemu run with no controller input, the ordinary
package presented 813 frames and accepted 246,304 NV2A methods with zero
rejections, dropped frames, render errors, SSL starvations or AX underruns.
The last movie opened was Titles30.xmv. This did not exercise crash1.rws,
collisions or sustained race performance. A controller run is still needed.

### Earlier race start isolation

The earlier 15-hook diagnostic profile used the original generated audio
definitions. That profile and its predecessor each recorded 548 scripted
race frames. Those results predate the stream mappings above. Runtime
08afbb2 subsequently changed interrupt delivery and atomic waits.

### Specialized audio and video loops

The build runs tools/specialize.py before CMake. The script verifies every selected body and emits private C includes under the build directory. The two original replacements and the new one-bit reader are handwritten. Other kernels retain the translated arithmetic and control flow, with live general and SIMD registers localized across loops, checked stack-page access and explicit state synchronization at calls and REP helpers. This approach keeps game-specific instruction streams out of Git. Use a fresh output directory for each input revision.

- Audio and bitstream routines cover 0030B61B, 0030B817, 003098B5, 0030780D, 0030C891 and 003065CA.
- Video routines cover the tile driver 002CDA91, macroblock paths 002CE90E and 002CDD43, coefficient and bit readers 002CE734, 002D0798, 002D087C and 002D07E5, and transform or reconstruction loops 002CF788, 002CFBF5, 002D0ED7, 002D1158, 002D18B4 and 002D1F21.

In TD_CHECK builds the new kernels additionally record input reads, output writes, callback boundaries and register state. The translated arithmetic replays those inputs without sending writes or callbacks to the game a second time. A kernel_check result of 0 indicates a match, 1 an event mismatch, 2 a byte mismatch, 3 a final state mismatch and 4 an inconclusive trace that exceeded the recording buffer. On Cemu the 19 additional kernels each passed eight sampled calls (152 replay checks). The two original hooks also passed 256 calls each. The test samples non-nested executions. Shared runtime helpers are outside this comparison.

### Cemu verification

In a separate test build, defining `TD_CHECK` on the hooks replays the first 256 eligible calls per address through the translated routines. Each comparison covers the relevant general registers, published frame, MMX and XMM state, stack saves and written bytes. Check the log for `telemetry=hle_check` at samples 1 and 256 for both addresses and for any `equal=0` records. These are sampled checks, not an exhaustive proof. Neither package target enables test input, memory pressure or differential replay.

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
