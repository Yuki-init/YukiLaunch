#!/usr/bin/env python3
"""Checks the colour themes in themes/: every colour is there, and text stays readable where it is drawn.
Ratios are WCAG contrast. Exit 1 if a theme fails."""
import json, pathlib, re, sys

root = pathlib.Path(__file__).resolve().parent.parent
builtin = json.loads((root / "theme/theme.json").read_text())["colors"]
# colour, background, least contrast (titles and values are large or bold: 3)
PAIRS = [("text", "bg", 4.5), ("text", "bg2", 4.5), ("text", "surface", 4.5), ("text", "surface2", 4.5),
         ("text", "selection", 4.5), ("dim", "bg", 4), ("dim", "surface", 3.5), ("dim", "surface2", 3),
         ("dim", "selection", 3), ("accent", "bg", 3), ("accent", "selection", 3), ("favorite", "bg", 3),
         ("danger", "bg", 3), ("selection", "bg", 1.25), ("selection", "bg2", 1.2)]  # the selected row stands out


def lum(c):
    v = [int(c[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    v = [x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in v]
    return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]


def ratio(a, b):
    a, b = sorted((lum(a), lum(b)), reverse=True)
    return (a + 0.05) / (b + 0.05)


bad = 0
names = set()
files = sorted((root / "themes").glob("*/theme.json"))
for f in files:
    t = json.loads(f.read_text())
    c, name = t["colors"], t.get("name", "")
    errors = []
    if not name or name in names:
        errors.append("no name, or one used twice")
    names.add(name)
    if set(c) != set(builtin):
        errors.append(f"colours differ from the built-in theme's: {set(c) ^ set(builtin)}")
    errors += [f"{k} is not a colour: {v}" for k, v in c.items() if not re.fullmatch(r"#([0-9a-f]{2})?[0-9a-f]{6}", v)]
    if not errors:
        errors = [f"{a} on {b}: {ratio(c[a], c[b]):.2f}, needs {need}" for a, b, need in PAIRS if ratio(c[a], c[b]) < need]
    for e in errors:
        print(f"{f.parent.name}: {e}")
    bad += bool(errors)
print(f"{len(files)} themes, {bad} with problems")
sys.exit(bad > 0 or not files)
