# YukiLaunch design

## Scaling: one layout, every resolution

Every size in the QML is in units. `Units.u` is an attached property that any item can read: it is 1% of the
**short side of the window the item is in**, times `general/scale`.

| Screen | u | 4u text |
|---|---|---|
| 640x480 | 4.8 px | 19 px |
| 720x720 | 7.2 px | 29 px |
| 1920x1080 | 10.8 px | 43 px |
| 2560x1440 | 14.4 px | 58 px |

The layout is the same on every screen, only sharper. A layout reflows by shape, not by resolution
(`Units.aspect`, `Units.shape`: tall, square, standard, wide). For example, the games page puts the details above
the list on a square screen and beside it on a 4:3 or 16:9 one. Each window has its own `u`, so on the RG DS each
panel scales to itself, and a dock rebuilds the window at the monitor's size.

`Units.px(n)` snaps to whole device pixels so that lines stay crisp. Text uses hinted glyphs while `u < 8`
(480p and 720p), where pixels are few, and distance-field text above that.

### Same assets

- **Icons, glyphs, logos: vector.** SVG files with `currentColor`. `Config.icon(name, colour)` tints them and
  they are rasterised at their exact device size. Button glyphs, the battery and the hint pills are drawn
  shapes, not images.
- **Art (box art, screenshots, miximages): one file, decoded at the size shown.** `ArtImage` sets the decode size
  to the item's size in device pixels, rounded up to a multiple of 64. A 640x480 handheld holds a ~300 px decode
  of a 1280x960 miximage, not the full image. That matters with 1 GB shared with the GPU. A 1440p monitor
  decodes the same file larger. Rounding to 64 keeps animations from triggering a new decode.
- **Hidden during a game:** windows release their scene graph and textures (`persistentGraphics(false)`,
  `releaseResources()`), so the emulator gets that memory back.

## Screens

`WindowManager` chooses the layout from the screens Qt reports. Outputs named HDMI, DP, DVI or VGA count as external.
- **auto (default):** dual with two built-in screens and nothing external, single otherwise.
- **single:** the external screen if one is plugged in (`screens/prefer_external`, default true), else the primary
  screen. `screens/single` names an output.
- **dual:** `Top.qml` goes on `screens/top` and `Bottom.qml` on `screens/bottom` (output names; default: the first
  two built-in screens). The menu's "Swap screens" flips them and saves it (`screens/swap`).

When screens are plugged in or removed, the windows are rebuilt about 0.8 s later, or after the game if one is running.

All windows bind to the same `Nav`, so the top screen follows whatever the bottom one selects, by touch or by pad.
Pad and keyboard input works the same in every layout.

The two-screen layout: the top screen shows the selection large (the system's tile, or the game's art and details).
The bottom screen has the home screen of one screen, shortcuts included (`SystemsPage.qml`), and a system's games as one
row of box art to touch (`DsCarousel.qml`), the selected one centred. Left and right step through it, up and
down jump by letter (`Nav.gameHorizontal`). Swipe to scroll and the centred tile is selected. Tap a tile to select
it, and tap the selected one to open or launch it. Drag the scrubber under the row to jump through a long list;
the current letter shows while you drag.

While a game runs, the bottom screen keeps a menu for it (`GamePanel.qml`), like a console's Virtual Console:
restore points, pause, fast forward, screenshot, RetroArch's menu, the disc (for a game started from an `.m3u`), reset
and quit. Touch only, the pad stays with the
game. After 20 s it goes dark until touched. RetroArch takes the commands on its stdin (`stdin_cmd_enable`, appended to
the launch command, so no network port is opened; RetroArch may keep that setting in its own config). Other emulators
get Quit alone. `screens/game_menu=false` turns it off; `two_screens/<system>` says whose games use both screens and so
get none. Under sway the launcher first gives the focus to the top screen, which is where a game then opens.

## Several discs

In systems whose files include `.m3u`, a game on several discs is one entry (`library/group_discs`):
- An `.m3u` stands for the discs it lists, and for the data files of their `.cue`, `.gdi` or `.ccd`. A folder named like
  its list (`Game.m3u/Game.m3u`) starts the list, as in ES-DE.
- Without one, files whose names differ only in "(Disc 1)", "(Disk 2 of 3)" or "[CD2]" are one game, if disc 1 is there.
  The entry is disc 1's: its metadata, art and play time. Zipped discs stay apart, as cores do not unpack them from a list.

RetroArch then gets a list, made at launch in `~/.local/share/yukilaunch/discs/`; the ROM folders are not touched. It is
named like disc 1, because RetroArch names saves after the file it starts: saves from before the grouping go on working.
Disc 1 alone starts in other emulators, with a core that reads no `.m3u` (its `.info` file), and where RetroArch keeps
saves next to the games. Start > Game options > Start with picks another disc.

## ES-DE compatibility (read-only)

| What | Where | Notes |
|---|---|---|
| Systems | `/usr/share/es-de/resources/systems/linux/es_systems.xml`, `~/ES-DE/custom_systems/es_systems.xml` | custom replaces by name; sorted by full name; systems with no games are hidden |
| Find rules | same folders, `es_find_rules.xml` | systempath, staticpath (with `*`), corepath; built-in fallback if ES-DE is absent |
| Settings | `~/ES-DE/settings/es_settings.xml` | ROMDirectory, MediaDirectory, ShowHiddenGames, FavoritesFirst |
| Gamelists | `~/ES-DE/gamelists/<system>/gamelist.xml` (or the ROM folder) | name, desc, rating, date, developer, publisher, genre, players, favorite, hidden, playcount, lastplayed, altemulator, alternativeEmulator |
| Media | `~/ES-DE/downloaded_media/<system>/<type>/<rom path without extension>.*` | covers, miximages, screenshots, titlescreens, marquees, fanart, 3dboxes, backcovers, physicalmedia, videos |

Launch commands are split into words before variables are expanded, and run without a shell, so paths with spaces
or quotes need no escaping. Supported variables:
- `%EMULATOR_*%`, `%CORE_*%` (the first core folder that has the named file)
- `%ROM%`, `%ROMRAW%`, `%ROMPATH%`, `%BASENAME%`, `%FILENAME%`, `%GAMEDIR%`, `%EMUDIR%`, `%ESPATH%`
- `%STARTDIR%=` (with `%EMUDIR%`, `%GAMEDIR%` or `%GAMEENTRYDIR%`)

ES-DE-only switches (`%RUNINBACKGROUND%`, `%HIDEWINDOW%`, `%INJECT%`, ...) are dropped. The command is the game's
alternative emulator if set, then the system's (YukiLaunch's `[emulators]` setting, then ES-DE's), then the first one listed.

ES-DE's files are never written. Favourites changed in YukiLaunch and play history go to
`~/.local/share/yukilaunch/state.json`, on top of ES-DE's flags. The last launch's output is in `launch.log` next to it.

Differences from ES-DE today:
- Games in subfolders are listed flat; there are no folder entries.
- No custom collections, only Favorites and Recently played.
- No scraper: use ES-DE, or `teknix-scrape`.
- No video previews.

## Music, videos and photos

`src/media.*` browses the user's Music, Videos and Pictures folders (`[media]` can name others). A kind is in the menu,
and is a section of the cross, only while its folder has something in it. Any layout gets the pages through
`MenuOverlay`; a layout can also show `Media.rows` itself, as the cross does.

`src/player.*` plays music and videos with mpv, an optional dependency, over its JSON socket: no player code in
YukiLaunch, and nothing in memory while nothing plays. Music goes on under the launcher and pauses for a game unless
`music_in_games` is on. A video gets the screen like a game; the pad works through YukiLaunch: confirm pauses, left and
right 10 s, L1/R1 a minute, L2/R2 five, up and down the volume, X subtitles, Select the language, back stops and
remembers the place. Photos: left and right, L1/R1 zoom, confirm for a slideshow.
## Finding a game

Start > Find a game (`src/search.*`, `qml/SearchPage.qml`) looks in every system's names: each word typed has to be in
the name, without regard to case, accents or punctuation; names that start with it come first. Confirm launches, X
shows the game in its system's list. A real keyboard types straight into it. Start > Surprise me selects a random game,
of the open list or, from the systems page, of all of them.

## Game store

Start > Game store (`src/store.*`, `qml/StorePage.qml`) shows the user's own RomM server. `src/romm.*` talks to it:
- **Address:** without `http://` or `https://`, https is tried first. A certificate that is not trusted ends it there:
  going on unencrypted takes a typed `http://`.
- **Pairing:** RomM's device flow (`/api/auth/device/`, RomM 5.0). The token may read platforms and games, nothing else.
  It is in `~/.local/share/yukilaunch/romm.json` (mode 600), goes to that server only and not along with a redirect to
  another one. Settings > Game store > Disconnect revokes it.
- **Platforms** are matched to ES-DE's systems by the folder's name, RomM's name, then a table (`Store::systemFor`).
  Those without a system here are left out, and a file type the system does not list can't be downloaded.
- **Lists** have as many rows as the server has games; 60 at a time are loaded around the selected one.

`src/downloads.*` fetches one game at a time, file by file (no zip to unpack), in a thread of its own. A game is put
together in `.yukilaunch-downloads` beside the systems' folders and moved into its system's folder once it is whole.
Unfinished files go on with a range request if the server's ETag is still the same. File names from the server that lead
out of the folder, or are hidden, are refused. An existing file is never replaced.

The queue and what was downloaded are in `~/.local/share/yukilaunch/downloads.json`, covers in `covers/` next to it. The
library shows their names, descriptions and covers where ES-DE has none; ES-DE's files are not written. Only games
that came from the store can be deleted there, and only the files that were downloaded: saves beside them stay.

## Themes

`themes/` has the popular colour schemes (Catppuccin, Solarized, Gruvbox, Nord, Dracula and more), installed to
`/usr/share/yukilaunch/themes`. Each is only a `theme.json` with a `name` and colours: the layout is the built-in one.
`tests/themes.py` checks that their text is readable. A few colours are lighter or darker than the scheme's own for that.

`general/theme=<name>` looks in `~/.local/share/yukilaunch/themes/<name>/` and then `/usr/share/yukilaunch/themes/<name>/`:
- `theme.json`: colours (merged key by key over the built-in ones), `font`, `radius` (in units), `backdrop`,
  `background` (an image in the theme folder).
- `icons/<name>.svg`: replaces a built-in icon. Use `currentColor` to keep it tintable.
- `systems/<system>.svg|png`: system logos (also `general/logos=<folder>`). Without a logo, cards show the
  system name.
- `Single.qml`, `Top.qml`, `Bottom.qml`: replace a whole screen. They `import Yuki` and can use the same `Nav`,
  `Library`, `Units` and the built-in components.

### Presets

A preset is a theme with wallpapers next to its `theme.json`: `16x9`, `4x3` and `1x1` (`.webp`, `.png` or `.jpg`), and
if wanted the same with `-bottom` for the lower of two screens. Each screen gets the nearest shape there is, cut to fit;
one picture is enough. Presets are also looked for in `~/Themes/Presets/<name>/`, and have a row of their own in the
settings. Picking one drops the user's own wallpapers. Most layouts write straight on the background, so they show the
wallpaper dimmed; `folio` shows it as it is.

`tools/presets-from-omarchy.py THEME_FOLDER...` makes presets from Omarchy themes (`colors.toml`, `backgrounds/`): it cuts
the pictures around what is drawn on them, and moves colours just enough to pass the checks of `tests/themes.py`.
Presets with artwork that is not ours to give stay out of this repository.

### Layouts

`general/layout=auto`, the default, picks a layout by the screens in use (`Config::layout()`): `cross` from 16:10 up, `folio`
on two, `yuki` on the rest. It changes with them, as on a dock.

`general/layout` is how the screens are arranged, apart from the colours (`general/theme`), so every layout works with
every colour scheme. `yuki` is the built-in one. Others are folders in `layouts/` (`~/.local/share/yukilaunch/layouts`,
then `/usr/share/yukilaunch/layouts`) with a `layout.json` (`name`, and `backdrop`: game art behind the
list unless the user chose) and any of `Single.qml`, `Top.qml` and `Bottom.qml`.
What a layout does not bring, or what fails to load, is the built-in one's. A layout is QML that runs in YukiLaunch, so
install only ones you trust.

`layouts/cross` puts sections across (the settings, then every system) and the selected one's rows up and down. It sets
`Nav.cross`: left and right change the section, up and down the row, L1/R1 page, L2/R2 jump by letter. One screen only.

`layouts/covers` is a grid of box art, as many across as fit; the systems page is the built-in one.

`layouts/spotlight` is a row of games over the selected one's picture, with its title, a Play button and cards of what is
known about it. Up brings a hidden bar of shortcuts down from the top edge and moves the rest down; L1/R1 jump by letter. `layouts/channels` is pages of wide tiles over a curved panel with the time: the systems on a white wall,
their games on a black one; down from the last row reaches the shortcuts in the panel. `layouts/minimal` is two plain lists: the lightest.
`layouts/pocket` is for two screens (`Top.qml`, `Bottom.qml`): pages of square tiles to touch, and the selected one among
the others above them. Down from the last row reaches its shortcuts.

The built-in one, `yuki`, is a row of square tiles with round shortcuts under it (`Nav.toolbar` with `Nav.toolbarBelow`),
after the Switch's HOME Menu. A layout with shortcuts has one for the game store while
`Config.store` is true. Every shortcut must be in `Nav.toolbar`: one that only answers to touch is out of reach on most devices.

Pages of tiles are `PageGrid`, with the layout's own `tile`, and `Nav.pageRows` for the pad: left and right go on to the
page beside, up and down stay on theirs, L1/R1 turn it. Only the page in view and its neighbours are in memory.

A `layout.json` can name the `colors` (a folder in `themes/`) that the layout was made with. They are used while the user
has not chosen any (`general/theme=auto`). `themes/cross` is a special case: with it the cross takes a colour for each month.

What each was modelled on, to compare with when changing one: cross, the PSP's and PS3's XMB; channels, the Wii Menu and
its SD Card Menu; spotlight, the PS5's home screen; pocket, the Wii U's menu; folio, the 3DS's HOME Menu. Everything is
drawn here: no picture, sound, font or logo of theirs is included.

`layouts/folio` is for two screens too: a folder for each system and framed tiles for games, in one to three rows that
run sideways (`Nav.tileRows`: tiles fill columns, so up and down stay in one). Up from the top row reaches a row of
shortcuts (`Nav.toolbar`, a list of ids for `Nav.run()`): short settings, find a game, favorites, recently played, the
media that is there, tools, and the size of the tiles. Its settings are a sheet of its own (`MenuOverlay.settingsPage`),
which draws the same `Settings.rows`. Each screen can have the user's own picture (`general/wallpaper_top`,
`general/wallpaper_bottom`), picked in the short settings and previewed above. The colours made for it are `themes/folio`.

In the settings a layout is called a theme, and both are under Settings > Appearance. ES-DE's own themes are not
supported; an old setting that names one gives the built-in look.

## Settings

Everything here can be changed in the settings menu (Start > Settings). It saves to the user's file and applies at once.
Themes, sizes and screens rebuild the windows, folders rescan the games. X (F on a keyboard) puts one setting back to
its default, and About > Reset all settings clears the user's file.

`/etc/yukilaunch/config.ini` (the board's defaults), then `~/.config/yukilaunch/config.ini`, then `--set section/key=value`.

`src/settings.cpp` builds the pages: a new setting is one more row in `Settings::page()`, plus whatever reacts to
`Config::valueChanged`. The page is part of `MenuOverlay.qml`, so themes with their own `Single.qml` get it too.
`tests/settings.sh` drives the menu and checks what is saved and applied.

```ini
[general]
layout=yuki        ; yuki, cross, covers, spotlight, channels, minimal or a folder in layouts/
theme=auto         ; auto: the colours the layout was made with; default: YukiLaunch's own; or a folder in themes/
scale=1.0          ; multiplies u: 1.15 for larger text on a small panel
clock24=true
logos=             ; folder of <system>.svg|png
backdrop=          ; game art behind the list: true | false; empty: the theme's choice
game_pictures=true ; there: a PSP or PS3 game's own picture, or fan art, over the screenshot

[screens]
layout=auto        ; auto | single | dual
top=               ; output names
bottom=
single=
swap=false
prefer_external=true
game_menu=true     ; two screens: a menu for the running game on the bottom one

[input]
labels=nintendo    ; nintendo (A on the right, every pad's default) | xbox (A at the bottom)
repeat=normal      ; scrolling speed while a direction is held: slow | normal | fast
swap_ab=false      ; confirm with B instead of A

[two_screens]
; <system>=true | false: whether its games use both screens, so there is no game menu; unset: nds, n3ds and wiiu do

[library]
rom_dir=           ; empty, for these four: ES-DE's setting
media_dir=
sort=name          ; name | played | time | rating | newest | oldest
favorites_first=   ; true | false
show_hidden=       ; true | false
show_favorites=true
show_most_played=false
systems=maker      ; maker (then by year) | name
apps_first=true    ; tools, ports and emulators together before the other systems
group_discs=true   ; a game on several discs is listed once
show_collections=true ; ES-DE's custom collections that are switched on there
show_recent=true
recent_count=50

[emulators]
; <system>=<label of a command in es_systems.xml>, over ES-DE's choice for the system; a game's own still wins

[romm]
server=            ; the address the game store offers at first, e.g. set by a board's image
during_games=true  ; downloads go on while a game runs
menu=true          ; Game store in the Start menu

[media]
music_dir=         ; empty: the user's Music, Videos and Pictures folders
video_dir=
photo_dir=
music_in_games=false
game_sounds=once   ; the selected game's sound (its own, or <media>/<system>/sounds/<name>.*): off | once | repeat
slide_seconds=5

[esde]
home=              ; ES-DE's data folder; empty: $ESDE_APPDATA_DIR, then ~/ES-DE
```

## Code

| File | |
|---|---|
| `src/units.*` | the scaling model (`Units` attached property) |
| `src/esde.*` | ES-DE files: systems, find rules, settings, gamelists, launch commands |
| `src/discs.*` | games on several discs: `.m3u` files, names with "(Disc 1)" |
| `src/makers.*` | the systems' manufacturers and years |
| `src/gamefile.*` | the picture and sound inside PSP and PS3 games (.iso, .cso, .chd, .pbp, folders) |
| `src/extras.*` | shows and plays them; copies in `~/.cache/yukilaunch/extras` |
| `src/library.*` | scanning (worker thread), media matching, collections, state.json |
| `src/nav.*` | view state, input actions, menu, system and game models |
| `src/settings.*` | the settings menu: pages, rows, folder browser |
| `src/store.*` | the game store: its pages, lists and input |
| `src/romm.*` | the RomM server: address, pairing, requests |
| `src/downloads.*` | the download queue, and what came from it |
| `src/launcher.*` | runs the emulator, hides the windows while it runs |
| `src/panel.*` | the game menu on the bottom screen |
| `src/input.*` | keyboard and SDL3 gamepads, key repeat, button labels |
| `src/windows.*` | screen layout, windows, docking, screenshots |
| `qml/` | `Single`, `Top`, `Bottom` and their components |
