# Takedown WeeWooU

Experimental, unofficial Wii U port launcher for Burnout 3: Takedown. This repository contains build glue and game-specific native hooks only. It links the external [xboxrecomp-wiiu](https://github.com/AR-nine/xboxrecomp-wiiu) runtime (tested at 95fe576). No disc, game executable, generated game code, keys or runtime sources are distributed here. Keep all generated sources, binaries, logs and analysis files private. The Git ignore list allows only reviewed paths.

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
