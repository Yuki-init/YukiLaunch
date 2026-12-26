#!/bin/bash
# Memory of ES-DE and YukiLaunch on the same library, theme and screen, each inside the same headless gamescope
# (TekNix's handheld compositor, no display needed), both through Xwayland, on the host's GPU driver.
#   compare.sh OUT ESDE_ROOT GAMESCOPE_ROOT LIBDIR BENCH [WxH...]
# ESDE_ROOT / GAMESCOPE_ROOT: extracted packages (usr/bin/...); LIBDIR: extra libraries they need on this host;
# BENCH: from make-library.py. For each screen size, view (system, gamelist) and frontend (es-de, YukiLaunch with
# the same ES-DE theme, YukiLaunch's own theme) the frontend runs for SETTLE seconds idle, then its memory is
# sampled (/proc: RSS, peak RSS, PSS; DRM fdinfo: GPU buffers) and gamescope takes a screenshot.
set -u
out=$1 esde=$2 gs=$3 libdir=$4 bench=$5; shift 5
sizes=${*:-640x480 1920x1080}
yuki=${YUKI_BIN:-$(cd "$(dirname "$0")/../.." && pwd)/build-rel/yukilaunch}
settle=${SETTLE:-12}
home=$bench/home
mkdir -p "$out"
export PATH=$gs/usr/bin:$PATH LD_LIBRARY_PATH=$libdir
csv=$out/results.csv
echo "frontend,size,view,rss_kb,peak_rss_kb,pss_kb,pss_anon_kb,gpu_total_kb,gpu_resident_kb" > "$csv"

settings() { # startup view: system or gamelist, both on snes
  cat > "$home/ES-DE/settings/es_settings.xml" <<XML
<?xml version="1.0"?>
<string name="ROMDirectory" value="$bench/ROMs" />
<string name="Theme" value="linear-es-de" />
<string name="ThemeVariant" value="textlistWithoutVideos" />
<string name="ThemeColorScheme" value="dark" />
<string name="ThemeAspectRatio" value="automatic" />
<string name="ThemeFontSize" value="medium" />
<string name="StartupSystem" value="snes" />
<string name="StartupView" value="$1" />
<bool name="SplashScreen" value="false" />
<int name="ScreensaverTimer" value="0" />
XML
}

# runs inside gamescope: start the frontend, wait, sample, screenshot, stop
sampler=$out/.sample.sh
cat > "$sampler" <<'SH'
#!/bin/bash
tag=$1 settle=$2 outdir=$3; shift 3
"$@" > "$outdir/$tag.log" 2>&1 &
pid=$!
sleep "$settle"
if ! kill -0 $pid 2>/dev/null; then echo "$tag: frontend exited early" >&2; exit 1; fi
st=/proc/$pid/status
rss=$(awk '/^VmRSS/{print $2}' $st); hwm=$(awk '/^VmHWM/{print $2}' $st)
pss=$(awk '/^Pss:/{print $2}' /proc/$pid/smaps_rollup); pssa=$(awk '/^Pss_Anon:/{print $2}' /proc/$pid/smaps_rollup)
# GPU buffers: one DRM client per open render node, counted once per client id
gpu=$(for f in /proc/$pid/fdinfo/*; do grep -q '^drm-client-id' "$f" 2>/dev/null && \
      awk '/^drm-client-id/{id=$2} /^drm-total-memory/{t=$2} /^drm-resident-memory/{r=$2} END{print id, t, r}' "$f"; done | sort -u -k1,1 | \
      awk '{t+=$2; r+=$3} END{print t+0 "," r+0}')
echo "$rss,$hwm,$pss,$pssa,$gpu" > "$outdir/$tag.mem"
gamescopectl screenshot "$outdir/$tag.png" >/dev/null 2>&1; sleep 1.5
kill $pid; wait $pid 2>/dev/null
SH
chmod +x "$sampler"

for size in $sizes; do
  w=${size%x*} h=${size#*x}
  for view in system gamelist; do
    settings $view
    yv=systems; [ $view = gamelist ] && yv=games
    for fe in ${FRONTENDS:-es-de yuki-esde-theme yuki-builtin}; do
      tag=$fe-$size-$view
      case $fe in
        es-de) cmd=("$esde/usr/bin/es-de" --home "$home") ;;
        yuki-esde-theme) cmd=(env QT_QPA_PLATFORM=xcb ESDE_RESOURCES_DIR="$home/ES-DE/resources" "$yuki" --esde-home "$home/ES-DE" --set general/theme=es-de --view $yv --system snes) ;;
        yuki-builtin) cmd=(env QT_QPA_PLATFORM=xcb ESDE_RESOURCES_DIR="$home/ES-DE/resources" "$yuki" --esde-home "$home/ES-DE" --view $yv --system snes) ;;
      esac
      rm -f "$out/$tag.mem"
      timeout $((settle + 30)) gamescope --backend headless -W $w -H $h -w $w -h $h -- \
        "$sampler" "$tag" "$settle" "$out" "${cmd[@]}" > "$out/$tag.gamescope.log" 2>&1
      if [ -s "$out/$tag.mem" ]; then echo "$fe,$size,$view,$(cat "$out/$tag.mem")" >> "$csv"; echo "$tag: $(cat "$out/$tag.mem")"
      else echo "$tag: no sample (see $out/$tag.log)"; fi
    done
  done
done
