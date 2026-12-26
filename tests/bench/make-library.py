#!/usr/bin/env python3
"""A benchmark library in ES-DE's layout: N systems x M fictional games, each with a gamelist entry and scraped-size
media (miximage 1280x960 PNG, cover 512x720 JPG, screenshot 640x480 PNG, marquee 600x220 PNG, as ES-DE's scraper
produces). One image per type and system is generated, each game gets a hard link to it: realistic file sizes and
decode costs at no disk cost. Usage: make-library.py OUT [games-per-system]"""
import os, subprocess, sys

out = os.path.abspath(sys.argv[1])
per = int(sys.argv[2]) if len(sys.argv) > 2 else 250
systems = {"snes": ".sfc", "gba": ".gba", "megadrive": ".md", "psx": ".chd", "nes": ".nes", "n64": ".z64"}
media = {  # type: (w, h, ext)
    "miximages": (1280, 960, "png"), "covers": (512, 720, "jpg"),
    "screenshots": (640, 480, "png"), "marquees": (600, 220, "png"),
}
words = ["Frost", "Neon", "Ember", "Moss", "Tide", "Comet", "Lantern", "Echo", "Granite", "Velvet", "Zephyr", "Rune",
         "Sable", "Aurora", "Pixel", "Harbor", "Kettle", "Juniper", "Ivory", "Quartz"]
nouns = ["Rally", "Knight", "Quest", "Drift", "Garden", "Tower", "Run", "Saga", "League", "Circuit", "Odyssey", "Arena"]

home = os.path.join(out, "home", "ES-DE")
for sysname, ext in systems.items():
    rom = os.path.join(out, "ROMs", sysname)
    os.makedirs(rom, exist_ok=True)
    base = os.path.join(out, "base", sysname)
    os.makedirs(base, exist_ok=True)
    for t, (w, h, fmt) in media.items():
        f = os.path.join(base, f"{t}.{fmt}")
        if not os.path.exists(f):  # noise + gradient: compresses like real art, not like a flat colour
            subprocess.run(["magick", "-size", f"{w}x{h}", "plasma:fractal", "-blur", "0x2",
                            "-font", "Liberation-Sans-Bold", "-fill", "white", "-pointsize", str(w // 14), "-gravity", "center",
                            "-annotate", "+0+0", f"{sysname} {t}", f], check=True)
    entries = []
    for i in range(per):
        name = f"{words[i % len(words)]} {nouns[(i // len(words)) % len(nouns)]} {i // (len(words) * len(nouns)) + 1}"
        stem = f"{name} ({sysname.upper()})"
        open(os.path.join(rom, stem + ext), "w").close()
        for t, (w, h, fmt) in media.items():
            d = os.path.join(home, "downloaded_media", sysname, t)
            os.makedirs(d, exist_ok=True)
            dst = os.path.join(d, f"{stem}.{fmt}")
            if not os.path.exists(dst):
                os.link(os.path.join(base, f"{t}.{fmt}"), dst)
        entries.append(f"""\t<game>
\t\t<path>./{stem}{ext}</path>
\t\t<name>{name}</name>
\t\t<desc>A fictional game for benchmarking: {name}. Explore, fight and race through twelve stages of procedurally
named places. This text is long enough to wrap over several lines in a theme's description box.</desc>
\t\t<rating>{(i % 10) / 10}</rating>
\t\t<releasedate>{1990 + i % 12}0{1 + i % 9}15T000000</releasedate>
\t\t<developer>Bench Studio {i % 7}</developer>
\t\t<publisher>Bench Publishing</publisher>
\t\t<genre>Action</genre>
\t\t<players>1-2</players>
\t\t<favorite>{'true' if i % 25 == 0 else 'false'}</favorite>
\t</game>""")
    gl = os.path.join(home, "gamelists", sysname)
    os.makedirs(gl, exist_ok=True)
    with open(os.path.join(gl, "gamelist.xml"), "w") as f:
        f.write('<?xml version="1.0"?>\n<gameList>\n' + "\n".join(entries) + "\n</gameList>\n")
print(f"{len(systems)} systems x {per} games in {out}")
