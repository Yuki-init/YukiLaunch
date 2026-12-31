#!/usr/bin/env python3
"""A stand-in for a RomM 5 server, for tests/store.sh: the few endpoints YukiLaunch uses, with made-up games.

romm-mock.py LOG [MODE]: prints its port. The log has a line for each request. Modes: "old" has no device pairing,
"deny" turns the pairing down, "other" is not RomM, "revoked" knows no token.
"""
import hashlib, json, pathlib, re, sys, urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

LOG = open(sys.argv[1], "a", buffering=1)
MODE = sys.argv[2] if len(sys.argv) > 2 else ""
TOKEN = "rmm_test"
PNG = next((pathlib.Path(__file__).parent / "fixtures/ES-DE/downloaded_media/snes/covers").glob("*.png")).read_bytes()


def data(name, size):
    return (hashlib.sha256(name.encode()).digest() * (size // 32 + 1))[:size]


class G:
    def __init__(self, id, platform, name, fs_name, files=None, size=5000, **more):
        self.id, self.platform, self.name, self.fs_name, self.more = id, platform, name, fs_name, more
        self.files = [(id * 100 + i, p, s, c) for i, (p, s, c) in enumerate(files or [(fs_name, size, "game")])]

    def json(self):
        root = "roms/" + PLATFORMS[self.platform][1]
        return {"id": self.id, "platform_id": self.platform, "name": self.name, "fs_name": self.fs_name, "fs_path": root,
                "fs_name_no_tags": self.fs_name, "summary": "About " + str(self.name), "regions": ["World"], "revision": None,
                "path_cover_small": "/assets/c.png?ts=2026-01-01 00:00:00", "path_cover_large": "/assets/c.png?ts=2026-01-01 00:00:00",
                "fs_size_bytes": sum(f[2] for f in self.files), "has_simple_single_file": len(self.files) == 1,
                "missing_from_fs": False, "metadatum": {"genres": ["Puzzle"], "developers": ["Moth"], "publishers": [], "companies": [],
                                                        "player_count": "2", "first_release_date": 788918400000, "average_rating": 80.0},
                "files": [{"id": i, "file_name": p.split("/")[-1], "full_path": root + "/" + p, "file_size_bytes": s, "category": c,
                           "missing_from_fs": False} for i, p, s, c in self.files], **self.more}


PLATFORMS = {1: ("snes", "snes", "Super Nintendo"), 2: ("gba", "Game Boy Advance stuff", "Game Boy Advance"), 3: ("psx", "ps", "PlayStation"),
             4: ("switch", "switch", "Switch")}
GAMES = [G(1, 1, "Apple", "Apple (World).sfc"), G(2, 1, "Bent", "Bent.xyz"), G(3, 1, "Cut", "Cut.sfc", size=3_000_000),
         G(4, 1, "Dots", "Dots.sfc", [("../../Dots.sfc", 10, "game")]), G(5, 1, "Extra", "Extra.sfc", size=700),
         G(6, 1, "Failing", "Failing.sfc"),
         G(7, 3, "Twin", "Twin", [("Twin/Twin (Disc 1).cue", 90, "game"), ("Twin/Twin (Disc 1).bin", 9000, "game"),
                                  ("Twin/Twin (Disc 2).cue", 90, "game"), ("Twin/Twin (Disc 2).bin", 9000, "game"),
                                  ("Twin/manual/book.pdf", 50, "manual")]),
         G(8, 4, "Nope", "Nope.nsp")]
GAMES += [G(100 + i, 2, ("Tale %03d" if i < 75 else "Vale %03d") % i, "Tale %03d.gba" % i) for i in range(150)]
FILES = {f[0]: (g, f) for g in GAMES for f in g.files}
polls = 0
cut = set()


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def send(self, status, body, kind="application/json", headers=()):
        body = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        for k, v in headers:
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(body)

    def note(self):
        auth = self.headers.get("Authorization", "-")
        LOG.write(f"{self.command} {self.path} auth={auth} range={self.headers.get('Range', '-')}\n")
        return auth == "Bearer " + TOKEN and MODE != "revoked"

    def do_POST(self):
        global polls
        self.note()
        self.rfile.read(int(self.headers.get("Content-Length", 0)))
        if self.path == "/api/auth/device/init" and MODE != "old":
            return self.send(201, {"device_code": "secret", "user_code": "ABCD2345", "verification_path": "/pair/device",
                                   "verification_path_complete": "/pair/device?user_code=ABCD2345", "expires_in": 600, "interval": 2})
        if self.path == "/api/auth/device/token":
            polls += 1
            if MODE == "deny":
                return self.send(400, {"detail": "access_denied"})
            if polls < 2:
                return self.send(400, {"detail": "authorization_pending"})
            return self.send(200, {"id": 7, "access_token": TOKEN, "device_id": "d", "scopes": [], "expires_at": None})
        self.send(404, {"detail": "Not Found"})

    def do_DELETE(self):
        self.note()
        self.send(200, {})

    def do_GET(self):
        ok = self.note()
        url = urllib.parse.urlsplit(self.path)
        path, q = urllib.parse.unquote(url.path), urllib.parse.parse_qs(url.query)
        if path == "/api/heartbeat":
            return self.send(200, {"hello": 1} if MODE == "other" else {"SYSTEM": {"VERSION": "4.9.0" if MODE == "old" else "5.5.2"}})
        if path == "/assets/c.png":
            return self.send(200, PNG, "image/png")
        if not ok:
            return self.send(401, {"detail": "Invalid client token"})
        if path == "/api/platforms":
            return self.send(200, [{"id": i, "slug": s, "fs_slug": f, "name": n, "display_name": n,
                                    "rom_count": sum(g.platform == i for g in GAMES)} for i, (s, f, n) in PLATFORMS.items()])
        if path == "/api/roms":
            ids = {int(x) for x in q.get("platform_ids", [])}
            found = [g for g in GAMES if g.platform in ids and q.get("search_term", [""])[0].lower() in g.name.lower()]
            if q.get("order_by") == ["created_at"]:
                found.reverse()
            at, n = int(q["offset"][0]), int(q["limit"][0])
            letters = {}
            for i, g in enumerate(found):
                letters.setdefault(g.name[0], i)
            return self.send(200, {"items": [g.json() for g in found[at:at + n]], "total": len(found), "char_index": letters})
        if m := re.fullmatch(r"/api/roms/(\d+)", path):
            return self.send(200, next(g for g in GAMES if g.id == int(m[1])).json())
        if m := re.fullmatch(r"/api/roms/(\d+)/files/content/.*", path):
            game, (id, name, size, _) = FILES[int(m[1])]
            if game.name == "Failing":
                return self.send(404, {"detail": "File not found"})
            body, etag, start = data(name, size), '"%d"' % id, 0
            if (r := self.headers.get("Range")) and self.headers.get("If-Range") == etag:
                start = int(r[6:-1])
            self.send_response(206 if start else 200)
            self.send_header("ETag", etag)
            self.send_header("Content-Length", str(size - start))
            if start:
                self.send_header("Content-Range", f"bytes {start}-{size - 1}/{size}")
            self.end_headers()
            if game.name == "Cut" and id not in cut:  # the connection is lost once, on the way
                cut.add(id)
                self.wfile.write(body[:1_000_000])
                self.wfile.flush()
                self.close_connection = True
                return
            return self.wfile.write(body[start:])
        self.send(404, {"detail": "Not Found"})


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", 0), H)
    print(server.server_port, flush=True)
    server.serve_forever()
