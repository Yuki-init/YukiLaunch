#!/bin/sh
# Renders YukiLaunch headless on each device's screens (tests/screens/*.json) from the test library, systems view,
# games view and settings, to OUT (default build/shots). Nothing outside OUT and a temporary folder is read or written.
#   tests/shots.sh [OUT] [profile...]
set -eu
here=$(cd "$(dirname "$0")" && pwd)
bin=${YUKI_BIN:-$here/../build/yukilaunch}
out=${1:-$here/../build/shots}
[ $# -gt 0 ] && shift
profiles=${*:-$(cd "$here/screens" && ls *.json | sed 's/\.json$//')}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r "$here/fixtures/ES-DE" "$tmp/ES-DE"
sed -i "s|%FIXTURE%|$here/fixtures|" "$tmp/ES-DE/custom_systems/es_find_rules.xml"
mkdir -p "$out"
export QT_FORCE_STDERR_LOGGING=1 XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" QT_QUICK_BACKEND=software ESDE_RESOURCES_DIR=/nonexistent
for p in $profiles; do
  for view in systems games settings settings:appearance; do
    QT_QPA_PLATFORM="offscreen:configfile=$here/screens/$p.json" "$bin" --esde-home "$tmp/ES-DE" \
      --rom-dir "$here/fixtures/ROMs" --view $view --system snes --game 0 \
      --screenshot "$out" --shot-prefix "$p-$(echo $view | tr : -)-" 2>&1 | grep -v '^qt.qpa' | sed "s|^|[$p $view] |"
  done
done
