#!/usr/bin/env python3
"""Makes small PSP games: 1.iso, 2.cso and 3.pbp with a picture and a sound, 4.iso with neither, and want.png, want.wav."""
import struct, sys, wave, zlib, io
out = sys.argv[1]

def png(w, h):
    raw = b"".join(b"\0" + bytes(v for x in range(w) for v in (x * 255 // w, y * 255 // h, 90)) for y in range(h))
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")

def rec(name, at, size, folder=False):
    b = b"".join(struct.pack("<I", v) + struct.pack(">I", v) for v in (at, size)) + bytes(7) + bytes([2 * folder, 0, 0]) + b"\1\0\0\1" + bytes([len(name)]) + name
    b += bytes(len(b) % 2)
    return bytes([len(b) + 2, 0]) + b

pad = lambda b: b + bytes(-len(b) % 2048)

def iso(files):
    game, data, at = rec(b"\0", 19, 2048, True) + rec(b"\1", 18, 2048, True), b"", 20
    for name, d in files:
        game += rec(name, at, len(d))
        data += pad(d)
        at += len(pad(d)) // 2048
    root = rec(b"\0", 18, 2048, True) + rec(b"\1", 18, 2048, True) + rec(b"PSP_GAME", 19, 2048, True)
    volume = bytearray(2048)
    volume[:7] = b"\1CD001\1"
    volume[156:190] = rec(b"\0", 18, 2048, True)[:34]
    return bytes(16 * 2048) + bytes(volume) + bytes(2048) + pad(root) + pad(game) + data

def cso(d):
    n = len(d) // 2048
    index, body, base = [], b"", 24 + (n + 1) * 4
    for i in range(n):
        block = d[i * 2048:(i + 1) * 2048]
        c = zlib.compressobj(9, zlib.DEFLATED, -15)
        z = c.compress(block) + c.flush()
        index.append(base + len(body) | (len(z) >= 2048) << 31)
        body += block if len(z) >= 2048 else z
    return b"CISO" + struct.pack("<IQIBBH", 24, len(d), 2048, 1, 0, 0) + struct.pack("<%dI" % (n + 1), *index, base + len(body)) + body

picture, sound = png(480, 272), io.BytesIO()
w = wave.open(sound, "wb"); w.setparams((1, 2, 8000, 0, "NONE", "")); w.writeframes(bytes(96000)); w.close()
sound = sound.getvalue()
disc = iso([(b"PARAM.SFO", b"x"), (b"PIC1.PNG", picture), (b"SND0.AT3", sound)])
a, b = 40 + len(picture), 40 + len(picture) + len(sound)
for name, d in (("1.iso", disc), ("2.cso", cso(disc)), ("4.iso", iso([(b"PARAM.SFO", b"x")])), ("want.png", picture), ("want.wav", sound),
                ("3.pbp", b"\0PBP" + struct.pack("<9I", 0x10000, 40, 40, 40, 40, 40, a, b, b) + picture + sound + b"rest")):
    open(out + "/" + name, "wb").write(d)
