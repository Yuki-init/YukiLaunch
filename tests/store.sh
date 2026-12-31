#!/bin/bash
# Drives the game store headless against a stand-in for RomM (romm-mock.py) and checks what it asks for and writes.
# Exit 1 if a check fails. Nothing outside a temporary folder is written, and nothing but 127.0.0.1 is contacted.
set -u
here=$(cd "$(dirname "$0")" && pwd)
bin=${YUKI_BIN:-$here/../build/yukilaunch}
tmp=$(mktemp -d)
pids=()
trap 'kill "${pids[@]}" 2> /dev/null; rm -rf "$tmp"' EXIT
export HOME="$tmp/home" QT_FORCE_STDERR_LOGGING=1 QT_QUICK_BACKEND=software ESDE_RESOURCES_DIR=/nonexistent
mkdir -p "$HOME"
n() { printf 'none,%.0s' $(seq "$1"); } # each is 60 ms

server() { # NAME [MODE]: the port in $port
    python3 "$here/romm-mock.py" "$tmp/$1.http" ${2:-} > "$tmp/$1.port" &
    pids+=($!)
    until [ -s "$tmp/$1.port" ]; do sleep 0.05; done
    port=$(cat "$tmp/$1.port")
}
place() { # NAME: a home of its own, connected to $port unless pair=no
    mkdir -p "$tmp/$1/data/yukilaunch"
    cp -r "$here/fixtures/ES-DE" "$here/fixtures/ROMs" "$tmp/$1/"
    sed -i "s|%FIXTURE%|$here/fixtures|" "$tmp/$1/ES-DE/custom_systems/es_find_rules.xml"
    [ "${pair:-}" = no ] || echo "{\"server\":\"http://127.0.0.1:$port\",\"token\":\"rmm_test\",\"token_id\":7,\"device\":\"x\"}" > "$tmp/$1/data/yukilaunch/romm.json"
}
run() { # NAME ACTIONS [args...]: output is added to $tmp/NAME.log
    local at=$tmp/$1 log=$tmp/$1.log actions=$2 screen=${SCREEN:-rg35xxh}; shift 2
    XDG_CONFIG_HOME="$at/config" XDG_DATA_HOME="$at/data" XDG_CACHE_HOME="$at/cache" \
        QT_QPA_PLATFORM="offscreen:configfile=$here/screens/$screen.json" timeout 40 "$bin" --esde-home "$at/ES-DE" --rom-dir "$at/ROMs" \
        --actions "$actions" "$@" >> "$log" 2>&1
    echo "exit $?" >> "$log"
}

# In the home page: find, newest, all, [downloads,] Game Boy Advance, PlayStation, Super Nintendo
server get; place get
server main
pair=no place pair
(run pair "$(n 5)accept,$(n 90)back" --view store --set "romm/server=127.0.0.1:$port"
 run pair "accept" --view settings:store) &
# Apple, the unknown format, then the bad paths; then Twin
(run get "$(n 8)up,accept,$(n 8)accept,down,down,accept,down,accept,down,down,accept,$(n 120)up,up,none" --view store
 run get "$(n 8)up,up,accept,$(n 8)accept,$(n 25)accept,$(n 8)none" --view store
 run get "$(n 8)down,down,down,accept,$(n 4)none" --view store --screenshot "$tmp" --shot-prefix downloads-) &
place page; run page "$(n 8)down,down,down,accept,$(n 8)up,$(n 8)up,left,$(n 8)left,none" --view store &
place find; run find "$(n 8)accept,none,down,down,down,right,accept,up,up,up,left,accept,pageDown,$(n 8)accept,$(n 12)back,back,back" --view store &
place del # a save next to the game stays
(run del "$(n 8)up,up,accept,$(n 8)accept,$(n 25)none" --view store
 touch "$tmp/del/ROMs/psx/Twin/Twin.srm"; ls "$tmp/del/data/yukilaunch/covers" > "$tmp/del.covers"
 run del "$(n 8)down,down,down,accept,$(n 4)favorite,back,favorite,accept,$(n 8)none" --view store) &
place cancel; run cancel "$(n 8)up,accept,$(n 8)down,down,accept,none,favorite,$(n 4)none" --view store --set romm/during_games=false &
place dual; SCREEN=rgds run dual "$(n 8)up,accept,$(n 8)down,none" --view store --screenshot "$tmp" --shot-prefix dual- &
place exists; mkdir -p "$tmp/exists/ROMs/snes"; echo mine > "$tmp/exists/ROMs/snes/Apple (World).sfc"
run exists "$(n 8)up,accept,$(n 8)favorite,none" --view store &
for m in old deny other revoked; do
    server $m $m
    if [ $m = revoked ]; then place $m; run $m "$(n 12)none" --view store &
    else pair=no place $m; run $m "$(n 5)accept,$(n 55)none" --view store --set "romm/server=127.0.0.1:$port" & fi
done
port=1; place away
echo '{"games":{"/x/y.sfc":{"rom":{"id":5,"name":"Kept","file":"y.sfc","system":"snes"},"files":["y.sfc"]}}}' > "$tmp/away/data/yukilaunch/downloads.json"
run away "$(n 12)down,accept,none,back,none" --view store &
pair=no place gone; run gone "$(n 5)accept,$(n 10)none" --view store --set "romm/server=127.0.0.1:1" &
pair=no place odd; run odd "$(n 5)accept,none" --view store --set "romm/server=http://" &
for j in $(jobs -p); do [[ " ${pids[*]} " == *" $j "* ]] || wait "$j"; done

fails=0
ok() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; fails=$((fails + 1)); fi; }
log() { grep -q -- "$2" "$tmp/$1.log"; }
same() { python3 - "$here/romm-mock.py" "$tmp/$1" "$2" <<'P'
import hashlib, sys
name = sys.argv[3]; got = open(sys.argv[2], "rb").read()
sys.exit(got != (hashlib.sha256(name.encode()).digest() * (len(got) // 32 + 1))[:len(got)])
P
}
ok "connects: finds http, shows a code, is let in"  "log pair 'store=pair.*code=ABCD-2345' && log pair 'store=home.*of=6' "
ok "the token is kept, for the user alone"          "[ \$(stat -c %a $tmp/pair/data/yukilaunch/romm.json) = 600 ] && grep -q rmm_test $tmp/pair/data/yukilaunch/romm.json"
ok "no token goes out before there is one"          "! grep -E 'heartbeat|device/' $tmp/main.http | grep -q Bearer"
ok "settings show the connection"                   "log pair 'settings=Game store'"
ok "a game lands in its system's folder"            "same 'get/ROMs/snes/Apple (World).sfc' 'Apple (World).sfc'"
ok "a lost connection goes on where it stopped"     "same get/ROMs/snes/Cut.sfc Cut.sfc && [ \$(stat -c %s $tmp/get/ROMs/snes/Cut.sfc) = 3000000 ] && grep -q '/300/.*range=bytes=[1-9]' $tmp/get.http && log get 'Trying again'"
ok "a path out of the folder is refused"            "[ -z \"\$(find $tmp -name 'Dots*')\" ] && log get \"Dots.sfc failed: RomM gives\" && ! grep -q '/400/files' $tmp/get.http"
ok "a file the server lost fails, once"             "log get 'Failing.sfc failed' && [ \$(grep -c '/600/files' $tmp/get.http) = 1 ] && log get 'item=.Failing. status=failed'"
ok "a format the system can't start is not offered" "log page \"exit 0\" && log cancel 'item=.Bent. status=unavailable'"
ok "a game on discs: its files, not the manual, once in the list" "same 'get/ROMs/psx/Twin/Twin (Disc 2).bin' 'Twin/Twin (Disc 2).bin' && [ \$(ls $tmp/get/ROMs/psx/Twin | wc -l) = 4 ] && log get 'after accept: view=games system=psx game=Twin'"
ok "play starts it"                                 "log get 'after accept: view=games system=psx game=Twin' && grep -q Twin $tmp/get/data/yukilaunch/launch.log"
ok "nothing is left of the downloads on the way"    "[ ! -e $tmp/del/ROMs/.yukilaunch-downloads ] && [ ! -e $tmp/cancel/ROMs/.yukilaunch-downloads ]"
ok "platforms by RomM's name, ones unknown here left out" "log page 'of=6 place=.Game Boy Advance' && ! log page \"place='Switch\""
ok "a long list loads around the selection"         "log page 'row=149 of=150.*item=.Vale 149' && grep -q 'offset=120' $tmp/main.http && log page 'row=75 .*Vale 075' && log page 'after left.*row=0 .*Tale 000'"
ok "search: types, finds"                           "log find \"title='.*' text='tw*'\" && log find 'store=games.*item='"
ok "delete asks, keeps saves, then forgets the game" "[ \"\$(ls $tmp/del/ROMs/psx/Twin)\" = Twin.srm ] && log del \"question='Delete Twin\" && [ -s $tmp/del.covers ] && [ -z \"\$(ls $tmp/del/data/yukilaunch/covers)\" ]"
ok "cancel leaves nothing"                          "! ls $tmp/cancel/ROMs/snes/Cut* 2> /dev/null && grep -q '\"queue\": \\[' $tmp/cancel/data/yukilaunch/downloads.json"
ok "the user's own file is known, and never deleted" "log exists 'item=.Apple. status=library' && [ \"\$(cat \"$tmp/exists/ROMs/snes/Apple (World).sfc\")\" = mine ] && ! log exists 'question=.Delete'"
ok "two screens"                                    "[ \$(ls $tmp/dual-*.png | wc -l) = 2 ]"
ok "an old RomM is named"                           "log old 'This is RomM 4.9.0. YukiLaunch needs 5.0'"
ok "turned down"                                    "log deny 'turned down'"
ok "a server that isn't RomM"                       "log other \"isn't RomM\""
ok "revoked in RomM: back to connecting"            "log revoked 'store=address' && ! grep -q rmm_test $tmp/revoked/data/yukilaunch/romm.json"
ok "nobody there, and no address"                   "log gone \"store=address.*error='[^']\" && log odd 'not an address'"
ok "without the server, what is here is still there"  "log away 'place=.Try to reach' && log away 'item=.Kept'"
ok "every run ended by itself"                      "! grep -h '^exit' $tmp/*.log | grep -qv 'exit 0'"
ok "no QML trouble"                                 "! grep -hE 'qml.*(Error|Unable|undefined|loop)|TypeError|ReferenceError' $tmp/*.log"
[ -n "${KEEP:-}" ] && cp -r "$tmp" "$KEEP"
exit $((fails > 0))
