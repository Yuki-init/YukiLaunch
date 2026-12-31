# YukiLaunch

A game launcher for TekNix handhelds. One layout serves every screen, from a 3.5" 640x480 panel to a 1440p monitor,
using the same assets. Two-screen devices like the RG DS get a two-screen layout. YukiLaunch reads ES-DE's
systems, launch commands, gamelists and downloaded media, so it can replace ES-DE without a rescrape.

C++ and Qt 6 Quick. It needs GL ES 2 only, so it runs on Mali-G31 (Panfrost). Gamepads are read through SDL3.

| Device | Screen | Layout |
|---|---|---|
| RG35XX H / SP | 640x480 | single, list + details side by side |
| RGB30 | 720x720 | single, details above the list (square) |
| RP4 Pro | 1920x1080 (panel rotated) | single, side by side |
| RG DS | 2 x 640x480 | dual (two-screen style): art and details on top, touch carousel below |
| any, docked | 1080p / 1440p over HDMI or DP | single, on the external screen |

## Build and run

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
build/yukilaunch                                   # fullscreen, reads ~/ES-DE and ~/ROMs
build/yukilaunch --windowed 640x480                # in a window, to try it on a desktop
build/yukilaunch --windowed 640x480 --layout dual  # the RG DS layout: two windows
```

Without SDL3: `-DYUKI_GAMEPAD=OFF`, which leaves keyboard and touch.

Keys: arrows, Enter (launch/open), Esc (back), F (favourite), M (menu), PgUp/PgDn, Tab/Shift+Tab (next/previous system).
Pad: d-pad or left stick, A, B, X/Y (favourite), L/R (page), L2/R2 (system), Start (menu), Select (systems).
Every pad is taken for a Nintendo-style one, with A on the right, unless Settings > Controls > Where the A button is
says Xbox (`[input] labels=xbox`). Confirm with, next to it, moves confirm from A to B.
Start > Power has Sleep, Restart the device and Turn off. Start > Restart YukiLaunch starts it over; there is no Quit, as it is the device's home screen.
Start > Settings changes everything else: layout, colors, text size, screens, controls, folders, lists and emulators.
Touch: tap to select, tap again to open or launch. Every hint at the bottom is a button. On two screens, swipe
the carousel or drag its scrubber.

## Game store

Start > Game store lists the games of your own [RomM](https://romm.app) server (5.0 or newer) and downloads them into the
ROM folders. Type the server's address once, then approve the device in RomM: scan the code with a phone that is signed
in, or enter it at `/pair/device`. No password is typed on the device, and it may only read the library. Downloads run
in the background, go on after a lost connection or a restart, and bring their name, description and cover.
libqrencode is optional at build time; without it the pairing page has the address and code, but no QR code.

## Tests

`tests/shots.sh [OUT] [profile...]` renders the launcher headless from the test library in `tests/fixtures`.
It renders each device's screens in `tests/screens/*.json`, in the systems view and the games view, to
`build/shots`. The test library uses fictional games with placeholder art, and each image comes in one size only.
`tests/themes.py` checks the colour schemes in `themes/`. `tests/settings.sh` drives the settings menu and checks what it saves and applies. `tests/store.sh` does the same for the game store,
against a stand-in for RomM. `--dry-run` prints launch commands instead of running them. `--actions down,down,accept` plays input once the
library has loaded.

### Memory against ES-DE

`tests/bench/make-library.py OUT [games]` writes a library in ES-DE's layout: 6 systems, with scraper-size media
hard-linked per game. `tests/bench/compare.sh OUT ESDE_ROOT GAMESCOPE_ROOT LIBDIR BENCH [WxH...]` runs ES-DE and
YukiLaunch, each in headless gamescope, in the system and gamelist views. It records PSS, RSS and GPU buffers (DRM
fdinfo) to `results.csv` and takes a screenshot of each run. Results from 2026-12-26 (aarch64, freedreno):
`tests/bench/results-2026-12-26.csv` (`yuki-esde-theme` there is YukiLaunch drawing an ES-DE theme, which it no longer
does).

## On TekNix

`packaging/teknix/`:
- `session.d-yukilaunch.sh`: sets `TEKNIX_FRONTEND=yukilaunch` for `teknix-handheld-session`.
- RG DS: `rgds-config.ini` (`/etc/yukilaunch/config.ini`) and `sway-rgds.conf`. Output and touch device names
  still need checking on the device.

See [docs/DESIGN.md](docs/DESIGN.md) for the scaling model, ES-DE compatibility, themes and settings.

## Licence

MIT: see [LICENSE](LICENSE). The test library in `tests/fixtures` is made up (fictional games, placeholder art,
empty ROM and core files).
