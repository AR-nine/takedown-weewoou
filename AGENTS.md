# Native engine verification

For each substantial visual or architectural change, include paired TV and
GamePad captures in the final visible Cemu test. For a batch of interdependent
changes, capture the integrated build at the end. Use the console's 1080p
mode in Cemu. Expect a 1080p menu and 720p solo driving and impact. Enable screenshot saving and the separate GamePad window.
Use F12 for the menu, driving and impact. The LAN build reads an optional
empty `native-capture.flag` from the SD root to allow 25 seconds in the menu.
Remove the test flag after capture. Never resize a lower-resolution capture.

Run `python engine_native/tools/gallery.py --menu TV1 --race TV2 --crash TV3`
with the original Cemu TV PNG paths. The tool copies matching GamePad files,
checks dimensions and installs the six images into `docs/screenshots/`.
For asynchronous saves with different timestamps, match the pairs in capture
order and pass explicit `--menu-pad`, `--race-pad` or `--crash-pad` paths.
Check their content and the relative Markdown embeds in README.md.
Keep unrelated screenshots, game data, logs and binaries out of Git.
