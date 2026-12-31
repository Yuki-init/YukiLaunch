#!/usr/bin/env python3
"""Makes YukiLaunch presets (colours and wallpapers) from Omarchy themes.
   tools/presets-from-omarchy.py [-o DIR] THEME_FOLDER...      (default DIR: ~/Themes/Presets)
A theme folder has a colors.toml and backgrounds/. Of its first background a preset gets a 16:9, a 4:3 and a square
picture that keep what is drawn on it in view, and a close-up for the lower of two screens. Colours are taken over,
lighter or darker where text would be hard to read. Needs ImageMagick. A preset of the same name is replaced."""
import argparse, colorsys, concurrent.futures as cf, json, os, pathlib, re, subprocess, sys, tomllib

# As in tests/themes.py: colour, background, least contrast
PAIRS = [("text", "bg", 4.5), ("text", "bg2", 4.5), ("text", "surface", 4.5), ("text", "surface2", 4.5),
         ("text", "selection", 4.5), ("dim", "bg", 4), ("dim", "surface", 3.5), ("dim", "surface2", 3),
         ("dim", "selection", 3), ("accent", "bg", 3), ("accent", "selection", 3), ("favorite", "bg", 3),
         ("danger", "bg", 3)]


def rgb(c): return [int(c[i:i + 2], 16) / 255 for i in (1, 3, 5)]
def hexa(v): return "#" + "".join(f"{round(max(0, min(1, x)) * 255):02x}" for x in v)
def mix(a, b, t): return hexa([x + (y - x) * t for x, y in zip(rgb(a), rgb(b))])


def lum(c):
    v = [x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in rgb(c)]
    return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]


def ratio(a, b):
    a, b = sorted((lum(a), lum(b)), reverse=True)
    return (a + 0.05) / (b + 0.05)


def colours(t):
    dark = lum(t["background"]) < 0.35
    far, near = ("#ffffff", "#000000") if dark else ("#000000", "#ffffff")  # away from the background, and towards it
    bg, fg = t["background"], t["foreground"]
    c = {"bg": bg, "bg2": t.get("lighter_background", bg), "surface": mix(bg, fg, 0.06), "surface2": mix(bg, fg, 0.15),
         "selection": t["selection"], "accent": t["accent"], "text": fg, "dim": t.get("muted", fg),
         "favorite": t["yellow"], "danger": t["red"]}
    # The selected row: apart from the background, yet near enough to it for text and accent to show on it
    base = c["selection"]
    options = [mix(bg, base, k / 40) for k in range(1, 41)] + [mix(base, far, k / 40) for k in range(1, 21)]
    fits = [s for s in options if ratio(s, bg) >= 1.3 and ratio(s, c["bg2"]) >= 1.25]
    c["selection"] = min(fits or options, key=lambda s: abs(ratio(s, bg) - 1.6))
    for name in ("text", "dim", "accent", "favorite", "danger"):
        start = c[name]
        for k in range(0, 41):
            c[name] = mix(start, far, k / 40)
            if all(ratio(c[name], c[b]) >= need + 0.05 for n, b, need in PAIRS if n == name):
                break
    c["shade"] = ("#cc" if dark else "#a6") + mix(bg if dark else fg, "#000000", 0.5 if dark else 0.2)[1:]
    return c


def magick(*args):
    return subprocess.run(["magick", *map(str, args)], check=True, capture_output=True, text=True).stdout


def box(picture, bg, region=None):
    """What is drawn on the plain background: x, y, width, height; all of it where there is no plain background."""
    crop = ["-crop", region, "+repage"] if region else []
    out = magick(picture, "-background", bg, "-flatten", *crop, "-resize", "25%", "-bordercolor",
                 magick(picture, "-background", bg, "-flatten", "-format", "%[pixel:p{3,3}]", "info:").strip(),
                 "-border", "1", "-fuzz", "4%", "-format", "%@", "info:")
    w, h, x, y = (int(v) for v in re.match(r"(\d+)x(\d+)\+(-?\d+)\+(-?\d+)", out).groups())
    return (x - 1) * 4, (y - 1) * 4, w * 4, h * 4


def clamp(v, top): return round(max(0, min(v, top)))


def convert(folder, out):
    t = tomllib.loads((folder / "colors.toml").read_text())
    pictures = sorted(p for p in (folder / "backgrounds").glob("*") if p.suffix.lower() in (".png", ".jpg", ".jpeg", ".webp"))
    if not pictures:
        return f"{folder.name}: no background, skipped"
    src, bg = pictures[0], t["background"]
    W, H = (int(v) for v in magick("identify", "-format", "%w %h", src).split())
    x, y, w, h = box(src, bg)
    if w <= 0 or h <= 0:
        x, y, w, h = 0, 0, W, H
    mid = x + w / 2

    def shape(rw, rh, at):  # the largest cut of this shape, with the middle of the drawing at this part of its width
        cw, ch = min(W, H * rw / rh), min(H, W * rh / rw)
        if w > cw * 0.9:
            at = 0.5
        return f"{round(cw)}x{round(ch)}+{clamp(mid - cw * at, W - cw)}+{clamp((H - ch) / 2, H - ch)}"
    # The close-up: the upper part of the drawing, where a face is
    band = max(8, round(h * 0.4))
    hx, _, hw, _ = box(src, bg, f"{W}x{band}+0+{max(0, y)}")
    ch = min(H, W * 0.75, max(H * 0.5, min(H * 0.72, hw * 0.75 * 1.1)))
    cw = ch * 4 / 3
    close = f"{round(cw)}x{round(ch)}+{clamp(hx + hw / 2 - cw / 2, W - cw)}+{clamp(y - H * 0.03, H - ch)}"

    dest = out / folder.name
    dest.mkdir(parents=True, exist_ok=True)
    for name, cut, size in (("16x9", shape(16, 9, 0.5), "1920x1080"), ("4x3", shape(4, 3, 0.62), "1280x960"),
                            ("1x1", shape(1, 1, 0.56), "1080x1080"), ("4x3-bottom", close, "1280x960")):
        magick(src, "-background", bg, "-flatten", "-crop", cut, "+repage", "-resize", size + "!", "-quality", "90", dest / f"{name}.webp")
    first = (folder / "colors.toml").read_text().splitlines()[0]
    name = first.split(":", 1)[1].strip() if first.startswith("#") and ":" in first else folder.name.replace("-", " ").title()
    (dest / "theme.json").write_text(json.dumps({"name": name, "colors": colours(t)}, indent=4, ensure_ascii=False) + "\n")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("-o", "--out", type=pathlib.Path, default=pathlib.Path.home() / "Themes/Presets")
    p.add_argument("folders", nargs="+", type=pathlib.Path)
    a = p.parse_args()
    folders = [f for f in a.folders if (f / "colors.toml").exists()]
    bad = 0
    with cf.ThreadPoolExecutor(max(1, (os.cpu_count() or 4) // 2)) as pool:
        for f, job in [(f, pool.submit(convert, f, a.out)) for f in folders]:
            try:
                if note := job.result():
                    print(note)
            except Exception as e:
                bad += 1
                print(f"{f.name}: {getattr(e, 'stderr', '') or e}", file=sys.stderr)
    print(f"{len(folders) - bad} of {len(folders)} themes made into presets in {a.out}")
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
