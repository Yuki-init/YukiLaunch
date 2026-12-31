#!/bin/bash
# Drives the settings menu headless with --actions and checks what it saves and applies. Exit 1 if a check fails.
# Nothing outside a temporary folder is written.
set -u
here=$(cd "$(dirname "$0")" && pwd)
bin=${YUKI_BIN:-$here/../build/yukilaunch}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r "$here/fixtures/ES-DE" "$tmp/ES-DE"
sed -i "s|%FIXTURE%|$here/fixtures|" "$tmp/ES-DE/custom_systems/es_find_rules.xml"
mkdir -p "$tmp/data/yukilaunch/themes/Broken"
echo '{"colors":{"accent":"#ff0000"}}' > "$tmp/data/yukilaunch/themes/Broken/theme.json"
echo 'this is not QML' > "$tmp/data/yukilaunch/themes/Broken/Single.qml"
mkdir -p "$tmp/data/yukilaunch/layouts"; ln -s "$here"/../layouts/* "$tmp/data/yukilaunch/layouts/"
export HOME="$tmp/home" YUKILAUNCH_MPV_ARGS="--ao=null --vo=null" # not this user's music, and no sound or window
mkdir -p "$HOME"
export QT_FORCE_STDERR_LOGGING=1 XDG_DATA_HOME="$tmp/data" QT_QUICK_BACKEND=software ESDE_RESOURCES_DIR=/nonexistent

# run NAME PAGE ACTIONS [args...]: output in $tmp/NAME.log, settings in $tmp/NAME/yukilaunch/config.ini
run() {
    local name=$1 page=$2 actions=$3 screen=${SCREEN:-rg35xxh}; shift 3
    XDG_CONFIG_HOME="$tmp/$name" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/$screen.json" timeout 30 "$bin" \
        --esde-home "$tmp/ES-DE" --rom-dir "$here/fixtures/ROMs" --view "settings$page" --actions "$actions" "$@" > "$tmp/$name.log" 2>&1
    echo "exit $?" >> "$tmp/$name.log"
}
seed() { mkdir -p "$tmp/$1/yukilaunch"; printf "$2" > "$tmp/$1/yukilaunch/config.ini"; }
wait10=$(printf 'none,%.0s' $(seq 10)) # 0.6 s: time for the windows to be rebuilt

seed file '[general]\ntheme=Broken\nscale=1.33\n'
seed oldes '[general]\ntheme=es-de:tiny\nlayout=es-de\n[esde]\nvariant=big\n'
seed cross '[general]\nlayout=cross\n'
seed reset '[input]\nswap_ab=true\nlabels=xbox\n'
seed all '[general]\nclock24=false\n[input]\nlabels=xbox\n'
seed auto '[input]\nlabels=auto\n'
run scale :appearance "down,down,right,right,${wait10}down" &
run clock :appearance down,down,down,accept &
run theme :appearance "down,accept,down,down,accept,${wait10}up,down" &
run file :appearance "down,down,right,${wait10}up" &
run reset :controls favorite &
run all :about up,accept,down,accept &
run keep :about up,accept,accept &
run romdir :library "accept,accept,${wait10}down" &
run recent :library "down,down,down,down,down,down,down,down,down,right" &
run auto :controls "down,right" &
run emu :emulators "accept,down,accept" &
run oldes :appearance "down,down" &
( XDG_CONFIG_HOME="$tmp/cross" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --system snes --actions down,nextSystem,left,left,left,left,left,down,accept,back,back,menu > "$tmp/cross.log" 2>&1
  echo "exit $?" >> "$tmp/cross.log" ) &
# media: tracks of ten seconds of silence, one of them as a "video"; a game that runs for a second and a half
mkdir -p "$tmp/m/Music/Album" "$tmp/m/Videos" "$tmp/m/Photos" "$tmp/mES"; cp -r "$tmp/ES-DE/." "$tmp/mES"
python3 - "$tmp/m" <<'P'
import sys, wave
for f in ("Music/Album/1 one.wav", "Music/Album/2 two.wav", "Music/three.wav", "Videos/clip.mp4"):
    w = wave.open(open(sys.argv[1] + "/" + f, "wb"), "wb"); w.setparams((1, 2, 8000, 0, "NONE", "")); w.writeframes(bytes(640000 if "clip" in f else 160000)); w.close()
P
cp "$here/../assets/icons/star.svg" "$tmp/m/Photos/not-a-photo.svg"
find "$here/fixtures/ES-DE/downloaded_media" -name '*.png' | head -2 | while read -r f; do cp "$f" "$tmp/m/Photos/$(basename "$(dirname "$f")")$(basename "$f")"; done
printf '#!/bin/sh\nsleep 1.5\n' > "$tmp/game.sh"; chmod +x "$tmp/game.sh"
sed -i "s|<rule type=\"systempath\"><entry>echo<|<rule type=\"staticpath\"><entry>$tmp/game.sh<|" "$tmp/mES/custom_systems/es_find_rules.xml"
med() { # med NAME ACTIONS args
    local name=$1 actions=$2; shift 2
    XDG_CONFIG_HOME="$tmp/$name" XDG_DATA_HOME="$tmp/d$name" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/mES" \
        --rom-dir "$here/fixtures/ROMs" --set media/music_dir="$tmp/m/Music" --set media/video_dir="$tmp/m/Videos" --set media/photo_dir="$tmp/m/Photos" \
        --actions "$actions" "$@" > "$tmp/$name.log" 2>&1
    echo "exit $?" >> "$tmp/$name.log"
}
if command -v mpv > /dev/null; then
    med mmusic "down,accept,down,accept,${wait10}nextSystem,${wait10}favorite,${wait10}favorite,${wait10}back,back" --view media:music &
    med mgame "down,down,accept,${wait10}back,accept,accept,${wait10}${wait10}${wait10}${wait10}${wait10}none" --view media:music --system gba &
    med mvideo "accept,${wait10}${wait10}right,${wait10}back,${wait10}${wait10}none" --view media:video &
fi
med mphoto "accept,right,pageDown,back,back,back" --view media:photo &
( XDG_CONFIG_HOME="$tmp/covers" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --set general/layout=covers --view games --system snes --actions down,right,left,left,pageDown,nextSystem,back > "$tmp/covers.log" 2>&1
  echo "exit $?" >> "$tmp/covers.log" ) &
for l in spotlight channels minimal; do
    ( XDG_CONFIG_HOME="$tmp/l$l" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
        --rom-dir "$here/fixtures/ROMs" --set general/layout=$l --system snes --actions left,right,accept,right,down,back,menu > "$tmp/l$l.log" 2>&1
      echo "exit $?" >> "$tmp/l$l.log" ) &
done
# the shortcuts of layouts that have them elsewhere: name, layout, screen, actions
keys() { XDG_CONFIG_HOME="$tmp/$1" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/$3.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --set general/layout=$2 --actions "$4" "${@:5}" > "$tmp/$1.log" 2>&1; echo "exit $?" >> "$tmp/$1.log"; }
keys spotsys spotlight rg35xxh "up,accept,none" --system snes &
keys spotgame spotlight rg35xxh "up,right,down,right,pageDown,up,accept,none" --view games --system snes --game 0 &
keys chankeys channels rg35xxh "down,down,down,accept,none" --system snes &
keys pockkeys pocket rgds "down,down,down,right,right,right,accept,none" --system snes &
keys dualkeys yuki rgds "down,right,right,accept,none" --system snes &
keys dualgame yuki rgds "right,down,down,up,back,none" --view games --system snes --game 0 &
# the automatic theme: by the screens, and not over a chosen one
for s in rp4pro dock1440 rg35xxh rgb30 rgds rgds-dock; do keys auto$s auto $s "none" & done
keys autonot covers rp4pro "none" &
for s in rp4pro rgds-dock; do keys dock$s yuki $s "" --system snes --view systems --screenshot "$tmp" --shot-prefix "dock-$s-" & done
# pages of tiles, 4x3: on to the page beside from the last column, a row that is not full, and the ends
( XDG_CONFIG_HOME="$tmp/pages" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --set general/layout=channels --view games --system snes --game 0 \
    --actions left,up,right,right,right,down,right,left,pageDown,down,down,down,right,right,pageDown,pageUp,nextSystem > "$tmp/pages.log" 2>&1
  echo "exit $?" >> "$tmp/pages.log" ) &
# the built-in row of systems, and the shortcuts under it; a store that is switched off has none
for s in on off; do
    ( XDG_CONFIG_HOME="$tmp/dock$s" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" --rom-dir "$here/fixtures/ROMs" --system snes \
        $([ $s = on ] || echo --set romm/menu=false) --actions up,right,down,right,up,left,down,right,right,accept,none > "$tmp/dock$s.log" 2>&1
      echo "exit $?" >> "$tmp/dock$s.log" ) &
done
# a layout's own colours, unless others are chosen: the top left pixel of a screenshot
mkdir -p "$tmp/dcolors/yukilaunch"; ln -s "$here/../layouts" "$here/../themes" "$tmp/dcolors/yukilaunch/"
for c in auto default nord; do
    ( XDG_DATA_HOME="$tmp/dcolors" XDG_CONFIG_HOME="$tmp/colors$c" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
        --rom-dir "$here/fixtures/ROMs" --set general/layout=channels $([ $c = auto ] || echo --set general/theme=$c) --screenshot "$tmp" --shot-prefix "colors-$c-" > "$tmp/colors$c.log" 2>&1
      echo "exit $?" >> "$tmp/colors$c.log" ) &
done
# a real launch: the fixtures' emulator, here a two-second sleep; 3590 s from before make it an hour with those
mkdir -p "$tmp/pt/yukilaunch" "$tmp/ptES"; cp -r "$tmp/ES-DE/." "$tmp/ptES"
printf '#!/bin/sh\nsleep 2\n' > "$tmp/emu.sh"; chmod +x "$tmp/emu.sh"
sed -i "s|<rule type=\"systempath\"><entry>echo<|<rule type=\"staticpath\"><entry>$tmp/emu.sh<|" "$tmp/ptES/custom_systems/es_find_rules.xml"
echo "{\"played\":{\"$here/fixtures/ROMs/gba/Saltwind.gba\":{\"count\":4,\"last\":1700000000000,\"seconds\":3598}}}" > "$tmp/pt/yukilaunch/state.json"
( XDG_DATA_HOME="$tmp/pt" XDG_CONFIG_HOME="$tmp/playtime" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 6 "$bin" --esde-home "$tmp/ptES" \
    --rom-dir "$here/fixtures/ROMs" --view games --system gba --game 3 --actions "accept,$(printf 'none,%.0s' $(seq 45))" > "$tmp/playtime.log" 2>&1
  echo "exit $?" >> "$tmp/playtime.log" ) &
go() { # go NAME ACTIONS args: its own data folder too
    local name=$1 actions=$2; shift 2; mkdir -p "$tmp/d$name"
    XDG_DATA_HOME="$tmp/d$name" XDG_CONFIG_HOME="$tmp/$name" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" \
        --esde-home "$tmp/ES-DE" --rom-dir "$here/fixtures/ROMs" --dry-run --view games --actions "$actions" "$@" > "$tmp/$name.log" 2>&1
    echo "exit $?" >> "$tmp/$name.log"
}
go gemu menu,down,accept,accept,up,accept,back,accept --system snes --game 4 &
go ghide "menu,down,accept,down,accept,accept,${wait10}accept,back,${wait10}none" --system gba --game 0 &
go sortn none --system snes --game 0 --set library/sort=newest --set library/favorites_first=false &
go sorto none --system snes --game 0 --set library/sort=oldest --set library/favorites_first=false &
( XDG_CONFIG_HOME="$tmp/search" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" --dry-run \
    --rom-dir "$here/fixtures/ROMs" --view search --actions right,accept,down,down,left,right,right,right,right,right,accept,pageDown,down,accept > "$tmp/search.log" 2>&1
  echo "exit $?" >> "$tmp/search.log" ) &
( XDG_CONFIG_HOME="$tmp/surprise" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --view games --system gba --actions menu,down,down,down,accept > "$tmp/surprise.log" 2>&1
  echo "exit $?" >> "$tmp/surprise.log" ) &
( XDG_CONFIG_HOME="$tmp/pocket" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rgds.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --set general/layout=pocket --system snes --actions left,right,accept,down,right,back,menu > "$tmp/pocket.log" 2>&1
  echo "exit $?" >> "$tmp/pocket.log" ) &
# folio: tiles in two rows, the shortcuts above them, and its short settings with a picture picked for the top screen
mkdir -p "$tmp/pics"; cp "$(find "$here/fixtures/ES-DE/downloaded_media" -name '*.png' | head -1)" "$tmp/pics/sky.png"
folio() { local n=$1 actions=$2; shift 2; XDG_CONFIG_HOME="$tmp/$n" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rgds.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --set general/layout=folio --set media/photo_dir="$tmp/pics" --system snes --actions "$actions" "$@" > "$tmp/$n.log" 2>&1; echo "exit $?" >> "$tmp/$n.log"; }
# a preset in the home folder: picked, it brings its wallpapers in place of one's own
mkdir -p "$tmp/phome/Themes/Presets/dusk"; cp "$tmp/pics/sky.png" "$tmp/phome/Themes/Presets/dusk/4x3.png"; cp "$tmp/pics/sky.png" "$tmp/phome/Themes/Presets/dusk/16x9.png"
echo '{"name":"Dusk","colors":{"accent":"#ff8800"}}' > "$tmp/phome/Themes/Presets/dusk/theme.json"
seed preset "[general]\nlayout=folio\nwallpaper_top=$tmp/pics/sky.png\ntile_rows=3\n"
HOME=$tmp/phome SCREEN=rgds run preset :appearance "down,accept,down,accept,${wait10}down" &
folio folstore "up,up,right,right,accept,none" &
folio foltiles "right,down,down,left,up,up,right,right,right,accept,back" --view games &
folio folquick "up,up,accept,down,down,accept,down,down,accept,back" &
folio folsize "up,up,right,right,right,right,right,right,right,right,accept,back" &
mkdir -p "$tmp/cES"; cp -r "$tmp/ES-DE/." "$tmp/cES"; mkdir -p "$tmp/cES/collections"
printf '%%ROMPATH%%/snes/Winter Wolves (World).sfc\n%s/gba/Saltwind.gba\n%%ROMPATH%%/snes/gone.sfc\n' "$here/fixtures/ROMs" > "$tmp/cES/collections/custom-Cozy.cfg"
cp "$tmp/cES/collections/custom-Cozy.cfg" "$tmp/cES/collections/custom-Off.cfg"
sed -i '/CollectionSystemsCustom/d' "$tmp/cES/settings/es_settings.xml"; echo '<string name="CollectionSystemsCustom" value="Cozy,Missing" />' >> "$tmp/cES/settings/es_settings.xml"
( XDG_CONFIG_HOME="$tmp/coll" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/cES" \
    --rom-dir "$here/fixtures/ROMs" --system collection-Cozy --view games --set library/show_most_played=true --actions none,down,down,prevSystem > "$tmp/coll.log" 2>&1
  echo "exit $?" >> "$tmp/coll.log" ) &
# the game menu on the bottom screen: a stand-in RetroArch that takes the same stdin commands
mkdir -p "$tmp/bin" "$tmp/states/core" "$tmp/gmES"; cp -r "$tmp/ES-DE/." "$tmp/gmES"
cat > "$tmp/bin/retroarch" <<X
#!/bin/bash
echo "args \$*"; s=PLAYING
while read -r c; do
    case \$c in
    GET_CONFIG*) printf 'GET_CONFIG_PARAM savestate_directory $tmp/states' ;;
    GET_STATUS) echo "GET_STATUS \$s gba,Saltwind,crc32=0" ;;
    PAUSE_TOGGLE) [ \$s = PAUSED ] && s=PLAYING || s=PAUSED ;;
    QUIT) echo quitting; exit 0 ;;
    *) echo "did \$c"; [ \$c = SAVE_STATE ] && echo x > "$tmp/states/core/\$(sed 's/.*\///;s/\.[^.]*$//' <<< "\$*").state" ;;
    esac
done
X
printf '#!/bin/bash\nsleep 20 & wait\n' > "$tmp/bin/other"; chmod +x "$tmp/bin/"*
sed -i "s|<rule type=\"systempath\"><entry>echo<|<rule type=\"staticpath\"><entry>$tmp/bin/retroarch<|" "$tmp/gmES/custom_systems/es_find_rules.xml"
cp -r "$tmp/gmES" "$tmp/goES"; sed -i "s|bin/retroarch|bin/other|" "$tmp/goES/custom_systems/es_find_rules.xml"
# menu NAME ES-DE SCREEN ACTIONS [args...]
gamemenu() {
    local name=$1 es=$2 screen=$3 actions=$4; shift 4
    XDG_DATA_HOME="$tmp/d$name" XDG_CONFIG_HOME="$tmp/$name" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/$screen.json" timeout 30 "$bin" --esde-home "$tmp/$es" \
        --rom-dir "$here/fixtures/ROMs" --view games --system gba --game 3 --actions "$actions" "$@" > "$tmp/$name.log" 2>&1
    echo "exit $?" >> "$tmp/$name.log"
}
gamemenu gmenu gmES rgds "accept,$wait10${wait10}panel:load,panel:save,$wait10${wait10}panel:pause,${wait10}panel:load,panel:no,panel:reset,panel:yes,panel:quit,panel:yes,$wait10$wait10" &
gamemenu gother goES rgds "accept,${wait10}panel:quit,panel:yes,$wait10$wait10" &
gamemenu gsingle gmES rg35xxh "accept,${wait10}none" &
gamemenu gboth gmES rgds "accept,${wait10}none" --set two_screens/gba=true &
mkdir -p "$tmp/dROMs/psx"; printf 'Night (Disc 1).chd\n# a comment\nNight (Disc 2).chd\n\nNight (Disc 3).chd\n' > "$tmp/dROMs/psx/Night.m3u"
gamemenu gdisc gmES rgds "none,accept,$wait10${wait10}panel:nextDisc,panel:nextDisc,$wait10$wait10${wait10}none" --rom-dir "$tmp/dROMs" --system psx --game 0 &
# several discs: named alike (a .cue with its tracks; a folder for each), in lists, and one that lacks its disc 1
r="$tmp/mROMs/psx"; mkdir -p "$r/Split (Disc 1)" "$r/Split (Disc 2)" "$r/Folder.m3u"
for d in 1 2; do
    printf 'FILE "Epic (USA) (Disc %s) (Track 1).bin" BINARY\n' $d > "$r/Epic (USA) (Disc $d).cue"; touch "$r/Epic (USA) (Disc $d) (Track 1).bin" "$r/Split (Disc $d)/Split (Disc $d).chd" "$r/Night (Disc $d).chd"
    touch "$r/Zipped (Disc $d).zip"
done
printf 'Night (Disc 1).chd\nNight (Disc 2).chd\n' > "$r/Night.m3u"; printf 'a.chd\nb.chd\n' > "$r/Folder.m3u/Folder.m3u"; touch "$r/Solo (Disc 2).chd"
for e in gmES goES; do cp -r "$tmp/$e" "$tmp/m$e"; sed -i 's|<extension>.m3u .chd .cue<|<extension>.m3u .chd .cue .bin .zip<|' "$tmp/m$e/custom_systems/es_systems.xml"; done
gamemenu mdall mgmES rgds "none,right,right,right,right,right" --rom-dir "$tmp/mROMs" --system psx --game 0 &
gamemenu mdoff mgmES rgds "none,right" --rom-dir "$tmp/mROMs" --system psx --game 0 --set library/group_discs=false &
gamemenu mdlist mgmES rg35xxh "none,accept,$wait10${wait10}none" --rom-dir "$tmp/mROMs" --system psx --game 0 &
gamemenu mdpanel mgmES rgds "none,accept,$wait10${wait10}panel:nextDisc,${wait10}panel:save,$wait10${wait10}none" --rom-dir "$tmp/mROMs" --system psx --game 0 &
gamemenu mdfolder mgmES rg35xxh "none,accept,$wait10${wait10}none" --rom-dir "$tmp/mROMs" --system psx --game 1 &
gamemenu mdpick mgmES rg35xxh "none,menu,down,accept,right,right,none,back,accept,$wait10${wait10}none" --rom-dir "$tmp/mROMs" --system psx --game 0 &
printf '#!/bin/bash\necho "args $*"; sleep 2\n' > "$tmp/bin/third"; chmod +x "$tmp/bin/third"; sed -i "s|bin/other|bin/third|" "$tmp/mgoES/custom_systems/es_find_rules.xml"
gamemenu mdother mgoES rg35xxh "none,accept,$wait10${wait10}none" --rom-dir "$tmp/mROMs" --system psx --game 0 &
# tools, ports and emulators lead the list; it still starts on the first of the others
cp -r "$tmp/ES-DE" "$tmp/apES"; mkdir -p "$tmp/apROMs"/{tools,ports,emulators,snes,atari2600}; touch "$tmp/apROMs"/{tools/T,ports/P,emulators/E}.sh "$tmp/apROMs/snes/S.sfc" "$tmp/apROMs/atari2600/A.sfc"
{ echo '<systemList>'; for n in emulators:Emulators:.sh ports:Ports:.sh snes:SNES:.sfc atari2600:Atari:.sfc tools:Tools:.sh; do IFS=: read -r a b c <<< "$n"
  echo "<system><name>$a</name><fullname>$b</fullname><path>%ROMPATH%/$a</path><extension>$c</extension><command>echo %ROM%</command></system>"; done; echo '</systemList>'; } > "$tmp/apES/custom_systems/es_systems.xml"
apps() { local n=$1; shift; XDG_DATA_HOME="$tmp/d$n" XDG_CONFIG_HOME="$tmp/$n" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/apES" --rom-dir "$tmp/apROMs" "$@" > "$tmp/$n.log" 2>&1; echo "exit $?" >> "$tmp/$n.log"; }
apps apon --actions none,left,left,left,left,right &
apps apoff --set library/apps_first=false --set library/systems=name --actions none,right,right,right,right &
cp -r "$tmp/apROMs" "$tmp/mkROMs"; mkdir -p "$tmp/mkROMs"/{psx,ps2,gba,nes,scummvm,mame}; for n in psx ps2 gba nes scummvm mame; do touch "$tmp/mkROMs/$n/G.sfc"; done
cp -r "$tmp/apES" "$tmp/mkES"; sed -i '/<.systemList>/d' "$tmp/mkES/custom_systems/es_systems.xml"
{ for n in psx:PlayStation ps2:PlayStation_2 gba:Game_Boy_Advance nes:NES scummvm:Engine mame:MAME; do echo "<system><name>${n%:*}</name><fullname>${n#*:}</fullname><path>%ROMPATH%/${n%:*}</path><extension>.sfc</extension><command>echo %ROM%</command></system>"; done; echo '</systemList>'; } >> "$tmp/mkES/custom_systems/es_systems.xml"
maker() { local n=$1; shift; XDG_DATA_HOME="$tmp/d$n" XDG_CONFIG_HOME="$tmp/$n" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/mkES" --rom-dir "$tmp/mkROMs" "$@" > "$tmp/$n.log" 2>&1; echo "exit $?" >> "$tmp/$n.log"; }
maker mkall --actions none,right,right,right,right,right,right,right,right &
maker mkjump --actions none,pageDown,pageDown,pageDown,pageDown,pageDown,pageUp,right,pageUp &
# pictures and sounds from PSP games
mkdir -p "$tmp/psROMs/psp" "$tmp/psES/custom_systems" "$tmp/psES/downloaded_media/psp/fanart"; python3 "$here/pspgames.py" "$tmp/psROMs/psp"; cp "$tmp/psROMs/psp/want.png" "$tmp/psES/downloaded_media/psp/fanart/4.png"
command -v chdman > /dev/null && chdman createdvd -i "$tmp/psROMs/psp/1.iso" -o "$tmp/psROMs/psp/5.chd" > /dev/null 2>&1
echo '<systemList><system><name>psp</name><fullname>PSP</fullname><path>%ROMPATH%/psp</path><extension>.iso .cso .pbp .chd</extension><command>echo %ROM%</command></system></systemList>' > "$tmp/psES/custom_systems/es_systems.xml"
wait30=$wait10$wait10$wait10
psp() { local n=$1; shift; XDG_CACHE_HOME="$tmp/c$n" XDG_DATA_HOME="$tmp/d$n" XDG_CONFIG_HOME="$tmp/$n" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/psES" --rom-dir "$tmp/psROMs" --view games --system psp "$@" > "$tmp/$n.log" 2>&1; echo "exit $?" >> "$tmp/$n.log"; }
psp pspall --actions "${wait30}menu,back,${wait30}down,${wait30}down,${wait30}down,${wait30}down,${wait30}back" &
mkdir -p "$tmp/dpspcross/yukilaunch"; ln -s "$here/../layouts" "$tmp/dpspcross/yukilaunch/layouts"
psp pspcross --set general/layout=cross --actions "${wait30}left,none" &
psp pspback --set general/backdrop=false --actions "${wait30}none" &
psp pspoff --set general/game_pictures=false --set media/game_sounds=off --actions "${wait30}none" &
# power: only ever a line in the log here
pw() { local n=$1; shift; XDG_CONFIG_HOME="$tmp/$n" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --dry-run --esde-home "$tmp/ES-DE" --rom-dir "$here/fixtures/ROMs" --actions "$@" > "$tmp/$n.log" 2>&1; echo "exit $?" >> "$tmp/$n.log"; }
pw pwoff "menu,up,up,accept,up,up,accept,none" &
pw pwboot "menu,up,up,accept,up,up,up,accept,none" &
pw pwback "menu,up,up,accept,back,back,none" &
SCREEN=rgds run two :screens "up,up,accept,accept" &
SCREEN=rgds run swap :screens "up,accept,${wait10}up" &
run nav "" "nextSystem,accept,nextSystem,back,back,right" &
run layout :screens "right,right" &
# restart: opens the menu, goes to the last entry but two; the new start runs until the timeout
( XDG_CONFIG_HOME="$tmp/restart" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 5 "$bin" \
    --esde-home "$tmp/ES-DE" --rom-dir "$here/fixtures/ROMs" --actions menu,up,up,up,accept > "$tmp/restart.out" 2>&1
  echo "exit $?" >> "$tmp/restart.out" ) &
wait

fails=0
ok() { if eval "$2"; then echo "ok    $1"; else echo "FAIL  $1"; fails=$((fails + 1)); fi; }
pixel() { python3 -I -c 'import sys,zlib,struct
d=open(sys.argv[1],"rb").read(); i=8; z=b""
while i<len(d):
    n,t=struct.unpack(">I4s",d[i:i+8]); z+=d[i+8:i+8+n] if t==b"IDAT" else b""; i+=12+n
print(zlib.decompress(z)[1:4].hex())' "$tmp/colors-$1-single.png"; } # the first pixel is stored as it is, whatever the filter
same() { python3 -I -c 'import sys,zlib,struct
def rows(f):
    d=open(f,"rb").read(); i=8; z=b""
    while i<len(d):
        n,t=struct.unpack(">I4s",d[i:i+8]); z+=d[i+8:i+8+n] if t==b"IDAT" else b""; i+=12+n
    z=zlib.decompress(z); h=struct.unpack(">I",d[20:24])[0]
    return h,z[len(z)//h*(h//5):]
sys.exit(rows(sys.argv[1])!=rows(sys.argv[2]))' "$1" "$2"; } # two pictures, but for the top fifth with the clock
has() { grep -q -- "$2" "$tmp/$1/yukilaunch/config.ini" 2>/dev/null; }
log() { grep -q -- "$2" "$tmp/$1.log"; }
ok "size steps by 5%"                         "has scale '^scale=1.1$'"
ok "size rebuilds the window once"            "[ \$(grep -c 'single layout' $tmp/scale.log) = 2 ]"
ok "still running after the rebuild"          "log scale 'after down.*settings=Appearance > 24-hour'"
ok "clock is saved as off"                    "has clock '^clock24=false$'"
ok "a theme with broken QML falls back"       "has theme '^theme=Broken$' && log theme 'using the built-in one' && log theme 'exit 0'"
ok "[general] in the file is read"            "log file 'Broken.*Single' || log file \"theme's Single.qml failed\""
ok "a size typed in the file steps on"        "has file '^scale=1.4$' && has file '^theme=Broken$'"
ok "X resets one setting"                     "! has reset swap_ab && has reset '^labels=xbox$'"
ok "reset everything"                         "! has all clock24 && ! has all labels"
ok "the reset question defaults to no"        "log keep 'settings=About' && ! has keep ."
ok "games folder is saved and reloaded"       "has romdir '^rom_dir=.*fixtures/ROMs$' && [ \$(grep -c 'systems, .*games (ROMs' $tmp/romdir.log) = 2 ]"
ok "recent list off"                          "has recent '^show_favorites=false$'"
ok "emulator per system"                      "grep -q . $tmp/emu/yukilaunch/config.ini && has emu 'emulators'"
ok "swap screens is saved, still two windows" "has swap '^swap=true$' && [ \$(grep -c 'dual layout' $tmp/swap.log) = 2 ]"
ok "L2/R2 change page, back closes"           "log nav 'accept.*Appearance' && log nav 'nextSystem.*settings=Screens >' && log nav 'after right: view=systems'"
ok "one screen does not offer two"            "! has layout dual"
ok "power: turn off and restart, in two steps" "log pwoff 'menu=poweroff' && [ \$(grep -c 'yukilaunch: power: poweroff' $tmp/pwoff.log) = 1 ] && log pwboot 'yukilaunch: power: reboot'"
ok "power: back to the menu, then out"         "log pwback 'after back:.*menu=power' && tail -2 $tmp/pwback.log | grep -v menu= | grep -q 'after none' && ! grep -q 'yukilaunch: power' $tmp/pwback.log"
ok "restart starts over once and keeps running" "[ \$(grep -c 'yukilaunch: restarting' $tmp/restart.out) = 1 ] && [ \$(grep -c 'systems, .*games (ROMs' $tmp/restart.out) = 2 ] && grep -q 'exit 124' $tmp/restart.out"
ok "an old ES-DE theme gives the built-in look" "log oldes 'es-de:tiny.* not found, using the built-in one' && log oldes 'settings=Appearance > Text' && log oldes 'exit 0'"
ok "cross: rows, letters and sections"         "log cross 'after down:.*game=Moss Knight section=5' && log cross 'after nextSystem:.*game=Aurora' && log cross 'after left:.*section=0'"
ok "cross: settings open and close in place"   "log cross 'after accept:.*settings=Screens >' && log cross 'after back:.*section=1' && ! grep -q 'Single.qml failed' $tmp/cross.log"
ok "photos: next, zoom, back out"              "log mphoto 'after accept:.*photo 1/2 x1' && log mphoto 'after right:.*photo 2/2 x1' && log mphoto 'after pageDown:.*x2' && ! tail -2 $tmp/mphoto.log | grep -q media="
if command -v mpv > /dev/null; then
    ok "music: folder, next, pause, resume, goes on" "log mmusic 'media=music/Album > 1 one playing=1 one' && grep -A3 'after nextSystem' $tmp/mmusic.log | grep -q '2 two' && log mmusic 'paused=2 two' && tail -2 $tmp/mmusic.log | grep -q 'view=systems.*playing=2 two'"
    ok "video: starts, and back returns"      "log mvideo 'video ended (exit 0)' && tail -2 $tmp/mvideo.log | grep -q 'media=video/Videos > clip'"
    ok "music pauses for a game and goes on"  "log mgame 'game ended' && log mgame 'paused=three' && tail -2 $tmp/mgame.log | grep -q 'playing=three'"
    ok "no mpv is left behind"                "! pgrep -f 'input-ipc-server=.*--ao=null --vo=null' > /dev/null"
fi
ok "cover grid: rows, columns, pages, back"     "log covers 'after down:.*game=Brass Comet 10' && log covers 'after pageDown:.*system=snes' && log covers 'after nextSystem: view=games system=gba' && log covers 'after back: view=systems' && ! grep -q 'Single.qml failed' $tmp/covers.log"
for l in spotlight channels minimal; do
    ok "$l: opens a system and goes back"     "log l$l 'after accept: view=games' && log l$l 'after back: view=systems' && ! grep -q 'Single.qml failed' $tmp/l$l.log"
done
pages='Frostbite Rally|Frostbite Rally|Moss Knight|Aurora Drift (World)|Brass Comet 2 (World)|Hollow Lantern (World)|Sable Skies (World)|Hollow Lantern (World)|Winter Wolves (World)|Zephyr Zone (World)|Zephyr Zone (World)|Zephyr Zone (World)|Zephyr Zone (World)|Zephyr Zone (World)|Zephyr Zone (World)|Juniper Jump (World)|Coral Circuit|'
ok "pages of tiles: across, short rows, the ends"   "[ \"\$(sed -n 's/^after .*game=//p' $tmp/pages.log | head -17 | tr '\n' '|')\" = \"\$pages\" ] && ! grep -q 'Single.qml failed' $tmp/pages.log"
ok "a layout's own colours, or the chosen ones"   "[ \$(pixel auto) = fbfcfd ] && [ \$(pixel default) = 16203a ] && [ \$(pixel nord) != 16203a ] && [ \$(pixel nord) != fbfcfd ]"
ok "yuki: a row of systems, shortcuts under it"     "log dockon 'after up: view=systems system=snes' && [ \$(grep -c 'system=gba' $tmp/dockon.log) = 4 ] && log dockon 'after left: view=systems system=snes'"
ok "the store: a shortcut, unless switched off"    "log dockon 'after accept:.* store=' && log folstore 'after accept:.* store=' && ! grep -q ' store=' $tmp/dockoff.log"
ok "spotlight: up to the store, from systems and games" "log spotsys 'after accept:.* store=' && log spotgame 'after down:.*game=Frostbite Rally' && log spotgame 'after right:.*game=Moss Knight' && log spotgame 'after pageDown:.*game=Aurora' && log spotgame 'after accept:.* store=' && ! grep -q 'qml failed' $tmp/spotsys.log"
ok "channels, pocket: down to the store"       "log chankeys 'after accept:.* store=' && log pockkeys 'after accept:.* store=' && ! grep -q 'qml failed' $tmp/chankeys.log $tmp/pockkeys.log"
ok "yuki on two screens: shortcuts, and letters in games" "log dualkeys 'after accept:.* store=' && log dualgame 'after down: view=games system=snes game=Aurora' && log dualgame 'after back: view=systems' && ! grep -q 'store=' $tmp/dualgame.log && ! grep -q 'qml' $tmp/dualkeys.log $tmp/dualgame.log"
ok "automatic theme: by the shape of the screen" "log autorp4pro 'single layout, theme cross' && log autodock1440 'theme cross' && log autorg35xxh 'theme yuki' && log autorgb30 'theme yuki' && log autorgds 'dual layout, theme folio' && log autorgds-dock 'single layout, theme cross' && log autonot 'theme covers' && ! grep -q 'qml' $tmp/auto*.log"
# a dock's screen, larger than the device's own: drawn as on a device with just that screen
ok "docked: laid out for the large screen"     "same $tmp/dock-rp4pro-single.png $tmp/dock-rgds-dock-single.png"
ok "play time is added up"                     "log playtime 'game ended (exit 0) after 2 s' && grep -q '\"seconds\": 3600' $tmp/pt/yukilaunch/state.json && grep -q '\"count\": 5' $tmp/pt/yukilaunch/state.json"
ok "game options: an emulator for one game"    "log gemu 'settings=Brass Comet 10.* > Emulator' && grep -q '\"bsnes\"' $tmp/dgemu/yukilaunch/state.json && ! has gemu emulators"
ok "game options: hide a game"                 "log ghide 'settings=Coral Circuit > Hide' && log ghide 'after back: view=games system=gba game=Ember Isles' && grep -A1 '\"hidden\"' $tmp/dghide/yukilaunch/state.json | grep -q 'Coral Circuit.*true'"
ok "sorting by year, both ways"                "a=\$(grep -o 'game=.*' $tmp/sortn.log) && b=\$(grep -o 'game=.*' $tmp/sorto.log) && [ -n \"\$a\" ] && [ \"\$a\" != \"\$b\" ]"
ok "search: finds, launches, shows the game"   "log search \"search='br' matches=2 on results 1\" && log search 'launch: .*Brass Comet 2' && log search 'after accept: view=games system=snes game=Brass Comet 2'"
ok "surprise: another game of the open list"   "log surprise 'after accept: view=games system=gba' && ! log surprise 'after accept:.*game=Coral Circuit'"
ok "pocket: two grids on two screens"          "log pocket 'after down: view=games system=snes game=Echo Valley' && log pocket 'after back: view=systems' && ! grep -q 'qml failed' $tmp/pocket.log"
ok "folio: tiles by column, shortcuts above"   "[ \"\$(sed -n 's/^after \\([a-z]*\\):.*game=\\(.*\\)/\\1 \\2/p' $tmp/foltiles.log | head -6 | uniq -f1 | wc -l)\" -ge 4 ] && log foltiles 'after accept: view=games system=favorites' && ! grep -q 'qml failed' $tmp/foltiles.log"
ok "folio: a picture for the top screen"       "log folquick 'settings=Quick settings > Top wallpaper' && has folquick '^wallpaper_top=.*/pics/sky.png$' && log folquick 'exit 0'"
ok "a preset: colours, and its own wallpapers"  "log preset 'settings=Preset > Dusk' && has preset '^theme=dusk$' && ! has preset wallpaper_top && has preset '^tile_rows=3$' && log preset 'after down:.*Appearance > Colors' && ! grep -q 'qml failed' $tmp/preset.log"
ok "folio: smaller tiles"                      "has folsize '^tile_rows=3$'"
ok "ES-DE collections and most played"        "log coll 'after none:.*system=collection-Cozy game=Saltwind' && log coll 'after down:.*Winter Wolves' && [ \$(grep -c 'after down:.*Saltwind' $tmp/coll.log) = 1 ] && log coll 'after prevSystem:.*system=mostplayed'"
g=$tmp/dgmenu/yukilaunch/launch.log
ok "game menu: restore point, pause, reset, quit" "log gmenu \"after panel:load:.*panel=retroarch restore='' message='' question=''\" && log gmenu \"restore='Today.*message='Restore point created'\" && log gmenu 'panel=retroarch paused' && log gmenu \"after panel:load:.*question='Go back\" && log gmenu \"after panel:no:.*question=''\" && grep -q 'did RESET' $g && ! grep -q 'did LOAD_STATE' $g && grep -q quitting $g && log gmenu 'game ended (exit 0)' && ! tail -2 $tmp/gmenu.log | grep -q panel="
ok "game menu: RetroArch is told to listen"    "grep -q 'args --appendconfig $tmp/dgmenu/yukilaunch/retroarch.cfg -L .*Saltwind' $g && grep -q 'stdin_cmd_enable = \"true\"' $tmp/dgmenu/yukilaunch/retroarch.cfg"
ok "game menu: another emulator can be quit"   "log gother 'panel=quit only' && log gother 'game ended' && ! pgrep -f '$tmp/bin/other' > /dev/null"
ok "no game menu on one screen, or where the game has both" "! log gsingle panel= && ! log gboth panel= && ! grep -q appendconfig $tmp/dgsingle/yukilaunch/launch.log $tmp/dgboth/yukilaunch/launch.log"
ok "game menu: a disc change opens and closes the tray" "[ \"\$(grep -o 'did DISK.*' $tmp/dgdisc/yukilaunch/launch.log | tr '\\n' ' ')\" = 'did DISK_EJECT_TOGGLE did DISK_NEXT did DISK_EJECT_TOGGLE ' ]"
list="$tmp/dmdlist/yukilaunch/discs/psx/psx/Epic (USA) (Disc 1).m3u"
ll() { grep -q -- "$2" "$tmp/d$1/yukilaunch/launch.log"; }
ok "discs: each game once, files untouched"    "log mdall ' 7 games' && log mdall 'game=Epic (USA)$' && log mdall 'game=Split$' && log mdall 'game=Solo (Disc 2)$' && log mdoff ' 13 games' && [ \$(find $tmp/mROMs -type f | wc -l) = 13 ]"
ok "discs: RetroArch gets a list named like disc 1" "ll mdlist 'psx/psx/Epic (USA) (Disc 1).m3u' && [ \$(cd \"\${list%/*}\" && tr '\\n' '\\0' < \"\$list\" | xargs -0 ls | wc -l) = 2 ] && ! grep -q '^/' \"\$list\""
ok "discs: the menu below changes them and finds the restore point" "ll mdpanel 'did DISK_NEXT' && log mdpanel 'Restore point created'"
ok "discs: a folder named like its list starts the list" "ll mdfolder 'Folder.m3u/Folder.m3u'"
ok "discs: start with one of them, or disc 1 elsewhere" "ll mdpick 'mROMs/psx/Epic (USA) (Disc 2).cue' && grep -q 'Epic.*: 2' $tmp/dmdpick/yukilaunch/state.json && ll mdother 'args .*mROMs/psx/Epic (USA) (Disc 1).cue'"
order() { grep -o 'system=[a-z0-9]*' "$tmp/$1.log" | cut -d= -f2 | tr '\n' ' '; }
ok "tools, ports, emulators first, start on games" "[ \"\$(order apon)\" = 'atari2600 emulators ports tools snes tools ' ]"
ok "after a game, still on the same system"    "tail -2 $tmp/playtime.log | grep -q 'system=gba game=Saltwind'"
ps() { grep "^after $2" "$tmp/$1.log" | tail -1; }
same() { local n; [ "$(cat "$tmp"/cpspall/yukilaunch/extras/*.png | md5sum)" = "$(for n in $(ls "$tmp"/cpspall/yukilaunch/extras/*.png); do cat "$tmp/psROMs/psp/want.png"; done | md5sum)" ]; }
np=$(ls "$tmp"/psROMs/psp/*.{iso,cso,pbp,chd} 2> /dev/null | wc -l)
ok "games' pictures: iso, cso, pbp (chd)"      "same && [ \$(ls $tmp/cpspall/yukilaunch/extras/*.png | wc -l) = \$((np - 1)) ] && [ \$(ls $tmp/cpspall/yukilaunch/extras/*.none | wc -l) = 1 ] && cmp \$(ls $tmp/cpspall/yukilaunch/extras/*.at3 | head -1) $tmp/psROMs/psp/want.wav"
ok "fan art where the game has no picture"     "grep -q 'game=4 picture=4.png sound=\$' $tmp/pspall.log"
ok "no pictures or sounds when turned off"     "! grep -q 'picture=' $tmp/pspoff.log && ! grep -q 'picture=.*png' $tmp/pspback.log && grep -q 'exit 0' $tmp/pspback.log && [ ! -e $tmp/cpspoff/yukilaunch/extras ]"
ok "cross: only while on the game"             "grep -q 'after none:.*section=.*picture=.*png' $tmp/pspcross.log && ps pspcross none | grep -q 'section=.*picture=.* sound=\$' && ! grep -q 'GamePicture\|Single.qml failed' $tmp/pspcross.log"
if command -v mpv > /dev/null; then
    ok "games' sounds play, and stop for a menu" "grep -B1 -m1 'after menu' $tmp/pspall.log | head -1 | grep -q 'game=1 .*sound=.*at3' && grep -m1 'after menu' $tmp/pspall.log | grep -q 'sound=\$'"
    ok "and stop when leaving the games"       "ps pspall back | grep -vq 'sound=.*at3'"
fi
ok "systems by maker, oldest first, unknown last" "[ \"\$(order mkall)\" = 'mame atari2600 nes snes gba psx ps2 scummvm tools ' ]"
ok "L and R jump from maker to maker"          "[ \"\$(order mkjump)\" = 'mame atari2600 nes psx scummvm tools scummvm tools scummvm ' ]"
ok "or by name like the others"                "[ \"\$(order apoff)\" = 'atari2600 emulators ports snes tools ' ]"
ok "systems that use both screens can be set"  "log two 'settings=Games that use both screens >' && grep -A3 'two_screens' $tmp/two/yukilaunch/config.ini | grep -q '=true$'"
ok "an old labels=auto means Nintendo"           "has auto '^labels=xbox$'"
ok "every run ended by itself"                "! grep -L 'exit 0' $tmp/*.log | grep -q ."
grep -hE 'qml.*(Error|Unable|undefined|loop)|TypeError|ReferenceError' "$tmp"/*.log | grep -v Broken | sort | uniq -c
[ -n "${KEEP:-}" ] && cp -r "$tmp" "$KEEP"
exit $((fails > 0))
