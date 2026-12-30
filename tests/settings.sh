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
mkdir -p "$tmp/data/yukilaunch/themes/Broken" "$tmp/ES-DE/themes/tiny"
echo '{"colors":{"accent":"#ff0000"}}' > "$tmp/data/yukilaunch/themes/Broken/theme.json"
echo 'this is not QML' > "$tmp/data/yukilaunch/themes/Broken/Single.qml"
cat > "$tmp/ES-DE/themes/tiny/capabilities.xml" <<'X'
<themeCapabilities><variant name="list"><label language="en_US">Text list</label></variant><variant name="big"><label language="en_US">Big art</label></variant></themeCapabilities>
X
mkdir -p "$tmp/data/yukilaunch/layouts"; ln -s "$here/../layouts/cross" "$tmp/data/yukilaunch/layouts/cross"
echo '<theme><view name="system"><text name="t"><text>tiny</text></text></view></theme>' > "$tmp/ES-DE/themes/tiny/theme.xml"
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
seed oldes '[general]\ntheme=es-de:tiny\n'
seed cross '[general]\nlayout=cross\n'
seed reset '[input]\nswap_ab=true\nlabels=xbox\n'
seed all '[general]\nclock24=false\n[input]\nlabels=xbox\n'
seed auto '[input]\nlabels=auto\n'
run scale :appearance "down,down,right,right,${wait10}down" &
run clock :appearance down,down,down,accept &
run theme :appearance "down,accept,down,accept,${wait10}up,down" &
run estheme :appearance "accept,down,down,down,accept,${wait10}back,down,accept,down,down,accept,down,down,accept" &
run file :appearance "down,down,right,${wait10}up" &
run reset :controls favorite &
run all :about up,accept,down,accept &
run keep :about up,accept,accept &
run romdir :library "accept,accept,${wait10}down" &
run recent :library "down,down,down,down,down,down,right" &
run auto :controls "down,right" &
run emu :emulators "accept,down,accept" &
run oldes :esde "down,down" &
( XDG_CONFIG_HOME="$tmp/cross" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/ES-DE" \
    --rom-dir "$here/fixtures/ROMs" --system snes --actions down,nextSystem,left,left,left,left,left,down,accept,back,back,menu > "$tmp/cross.log" 2>&1
  echo "exit $?" >> "$tmp/cross.log" ) &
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
mkdir -p "$tmp/cES"; cp -r "$tmp/ES-DE/." "$tmp/cES"; mkdir -p "$tmp/cES/collections"
printf '%%ROMPATH%%/snes/Winter Wolves (World).sfc\n%s/gba/Saltwind.gba\n%%ROMPATH%%/snes/gone.sfc\n' "$here/fixtures/ROMs" > "$tmp/cES/collections/custom-Cozy.cfg"
cp "$tmp/cES/collections/custom-Cozy.cfg" "$tmp/cES/collections/custom-Off.cfg"
sed -i '/CollectionSystemsCustom/d' "$tmp/cES/settings/es_settings.xml"; echo '<string name="CollectionSystemsCustom" value="Cozy,Missing" />' >> "$tmp/cES/settings/es_settings.xml"
( XDG_CONFIG_HOME="$tmp/coll" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 30 "$bin" --esde-home "$tmp/cES" \
    --rom-dir "$here/fixtures/ROMs" --system collection-Cozy --view games --set library/show_most_played=true --actions none,down,down,prevSystem > "$tmp/coll.log" 2>&1
  echo "exit $?" >> "$tmp/coll.log" ) &
SCREEN=rgds run swap :screens "up,accept,${wait10}up" &
run nav "" "nextSystem,accept,nextSystem,back,back,right" &
run layout :screens "right,right" &
# restart: opens the menu, goes to the last entry but one; the new start runs until the timeout
( XDG_CONFIG_HOME="$tmp/restart" QT_QPA_PLATFORM="offscreen:configfile=$here/screens/rg35xxh.json" timeout 5 "$bin" \
    --esde-home "$tmp/ES-DE" --rom-dir "$here/fixtures/ROMs" --actions menu,up,up,accept > "$tmp/restart.out" 2>&1
  echo "exit $?" >> "$tmp/restart.out" ) &
wait

fails=0
ok() { if eval "$2"; then echo "ok    $1"; else echo "FAIL  $1"; fails=$((fails + 1)); fi; }
has() { grep -q -- "$2" "$tmp/$1/yukilaunch/config.ini" 2>/dev/null; }
log() { grep -q -- "$2" "$tmp/$1.log"; }
ok "size steps by 5%"                         "has scale '^scale=1.1$'"
ok "size rebuilds the window once"            "[ \$(grep -c 'single layout' $tmp/scale.log) = 2 ]"
ok "still running after the rebuild"          "log scale 'after down.*settings=Appearance > 24-hour'"
ok "clock is saved as off"                    "has clock '^clock24=false$'"
ok "a theme with broken QML falls back"       "has theme '^theme=Broken$' && log theme 'using the built-in one' && log theme 'exit 0'"
ok "ES-DE theme and its variant"              "has estheme 'es-de:tiny' && has estheme '^variant=big$' && log estheme 'variant big'"
ok "[general] in the file is read"            "log file 'Broken.*Single' || log file \"theme's Single.qml failed\""
ok "a size typed in the file steps on"        "has file '^scale=1.4$' && has file '^theme=Broken$'"
ok "X resets one setting"                     "! has reset swap_ab && has reset '^labels=xbox$'"
ok "reset everything"                         "! has all clock24 && ! has all labels"
ok "the reset question defaults to no"        "log keep 'settings=About' && ! has keep ."
ok "games folder is saved and reloaded"       "has romdir '^rom_dir=.*fixtures/ROMs$' && [ \$(grep -c 'systems, .*games (ROMs' $tmp/romdir.log) = 2 ]"
ok "recent list off"                          "has recent '^show_favorites=false$'"
ok "emulator per system"                      "grep -q . $tmp/emu/yukilaunch/config.ini && has emu 'emulators'"
ok "swap screens is saved, still two windows" "has swap '^swap=true$' && [ \$(grep -c 'dual layout' $tmp/swap.log) = 2 ]"
ok "L2/R2 change page, back closes"           "log nav 'accept.*Appearance' && log nav 'nextSystem.*settings=Theme >' && log nav 'after right: view=systems'"
ok "one screen does not offer two"            "! has layout dual"
ok "restart starts over once and keeps running" "[ \$(grep -c 'yukilaunch: restarting' $tmp/restart.out) = 1 ] && [ \$(grep -c 'systems, .*games (ROMs' $tmp/restart.out) = 2 ] && grep -q 'exit 124' $tmp/restart.out"
ok "an old theme=es-de is now the layout"      "log oldes 'ES-DE theme .*tiny' && log oldes 'settings=Theme > Variant'"
ok "cross: rows, letters and sections"         "log cross 'after down:.*game=Moss Knight section=5' && log cross 'after nextSystem:.*game=Aurora' && log cross 'after left:.*section=0'"
ok "cross: settings open and close in place"   "log cross 'after accept:.*settings=Theme >' && log cross 'after back:.*section=1' && ! grep -q 'Single.qml failed' $tmp/cross.log"
ok "play time is added up"                     "log playtime 'game ended (exit 0) after 2 s' && grep -q '\"seconds\": 3600' $tmp/pt/yukilaunch/state.json && grep -q '\"count\": 5' $tmp/pt/yukilaunch/state.json"
ok "game options: an emulator for one game"    "log gemu 'settings=Brass Comet 10.* > Emulator' && grep -q '\"bsnes\"' $tmp/dgemu/yukilaunch/state.json && ! has gemu emulators"
ok "game options: hide a game"                 "log ghide 'settings=Coral Circuit > Hide' && log ghide 'after back: view=games system=gba game=Ember Isles' && grep -A1 '\"hidden\"' $tmp/dghide/yukilaunch/state.json | grep -q 'Coral Circuit.*true'"
ok "sorting by year, both ways"                "a=\$(grep -o 'game=.*' $tmp/sortn.log) && b=\$(grep -o 'game=.*' $tmp/sorto.log) && [ -n \"\$a\" ] && [ \"\$a\" != \"\$b\" ]"
ok "ES-DE collections and most played"        "log coll 'after none:.*system=collection-Cozy game=Saltwind' && log coll 'after down:.*Winter Wolves' && [ \$(grep -c 'after down:.*Saltwind' $tmp/coll.log) = 1 ] && log coll 'after prevSystem:.*system=mostplayed'"
ok "colors under Theme too"                    "log oldes 'settings=Theme > Menu colors' && log cross 'settings=Theme > Theme'"
ok "an old labels=auto means Nintendo"           "has auto '^labels=xbox$'"
ok "every run ended by itself"                "! grep -L 'exit 0' $tmp/*.log | grep -q ."
grep -hE 'qml.*(Error|Unable|undefined|loop)|TypeError|ReferenceError' "$tmp"/*.log | grep -v Broken | sort | uniq -c
[ -n "${KEEP:-}" ] && cp -r "$tmp" "$KEEP"
exit $((fails > 0))
