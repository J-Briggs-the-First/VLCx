#!/usr/bin/env python3
"""A stand-in for Spotify's accounts and Web API, for VLCx's tests and UI check (phase 8).

    python3 tools/fake-spotify.py [port] [--unregistered]    # prints "ready <port>" when listening

Answers what SpotifyAccount uses, in the shapes of the real Web API after its February 2026 changes
(enforced 9 March 2026 for development-mode apps):
  GET  /authorize                 consent page: redirects straight back to redirect_uri with a code
  POST /api/token                 authorization_code (checks PKCE) and refresh_token grants
  GET  /v1/me                     the profile (--unregistered: 403 "User not registered in the Developer Dashboard")
  GET  /v1/me/playlists           three playlists, one per page: two owned (count in "items.total"), one
                                  followed (Spotify's own: no count, and its items answer 403)
  GET  /v1/me/tracks              Liked Songs (two per page); the first call answers 429 Retry-After: 1
  GET  /v1/playlists/<id>/items   max 50 a page; each entry has the song under "item" and the deprecated
                                  "track" as a plain true; the first call answers 401 (expired token)
  GET  /v1/playlists/<id>/tracks  removed in February 2026: 404
The songs mix ones in the UI check's demo library (some with "Remaster" or "feat." in the title, one
live version) with ones that aren't there, plus a Spotify "local file" (no id), a podcast episode and
a removed song, so matching has found, likely and missing results. Nothing here talks to the real Spotify.
"""

import base64
import hashlib
import json
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlencode, urlparse


def song(tid, title, artists, album, seconds, image=""):
    return {"type": "track", "id": tid, "name": title, "duration_ms": seconds * 1000, "is_local": tid is None,
            "artists": [{"name": a} for a in artists],
            "album": {"name": album, "images": [{"url": image}] if image else []},
            "external_ids": {"isrc": "XX" + tid.upper()} if tid else {}}


def track(tid, title, artists, album, seconds, image=""):
    """A Liked Songs entry (GET /me/tracks keeps "track")."""
    return {"added_at": "2026-01-01T00:00:00Z", "track": song(tid, title, artists, album, seconds, image)}


def item(tid, title, artists, album, seconds, image=""):
    """A playlist entry since February 2026: the song under "item", "track" a leftover boolean."""
    return {"added_at": "2026-01-01T00:00:00Z", "is_local": tid is None, "track": True,
            "item": song(tid, title, artists, album, seconds, image)}


LIKED = [
    track("t01", "Highway", ["The Seek Bars"], "Night Drive", 30),
    track("t02", "Main Theme", ["Juxtopposed"], "Redesign OST", 20),
    track("t03", "Neon Rain - 2026 Remaster", ["The Seek Bars"], "Night Drive", 30),
    track("t04", "Midnight Signal", ["The Seek Bars"], "Night Drive", 214),
    track("t05", "Seek Bar Blues", ["Juxtopposed"], "Redesign OST", 20),
]
PLAYLISTS = {
    "roadtrip": {"name": "Road Trip", "owner": "demo", "tracks": [
        item("t01", "Highway", ["The Seek Bars"], "Night Drive", 30),
        item("t06", "Last Exit (feat. The Cones)", ["The Seek Bars", "The Cones"], "Night Drive", 30),
        item("t07", "Paper Planes Over Lisbon", ["Ana Vel"], "Atlantic", 187),
        item("t08", "Night Mode (Live)", ["Juxtopposed"], "Live at the Figma", 241),
        {"added_at": None, "is_local": False, "track": True,
         "item": {"type": "episode", "id": "e01", "name": "A podcast episode"}},
        item(None, "Garage Demo", ["The Seek Bars"], "", 95),   # a Spotify "local file": no id
        item("t02", "Main Theme", ["Juxtopposed"], "Redesign OST", 20),
        {"added_at": None, "is_local": False, "track": None, "item": None},   # removed from Spotify
    ]},
    "focus": {"name": "Focus", "owner": "demo", "tracks": [
        item("t09", "Night Mode", ["Juxtopposed"], "Redesign OST", 20),
        item("t10", "Quiet Hours", ["Ana Vel"], "Atlantic", 205),
    ]},
    # Followed, not owned: listed, but no count, and its items are refused (since March 2026).
    "editorial": {"name": "Today's Top Hits", "owner": "spotify", "tracks": []},
}
UNREGISTERED = "--unregistered" in sys.argv
# --big N: Liked Songs becomes N songs "Song k" by "Artist k%50" (for load and timing tests).
if "--big" in sys.argv:
    _n = int(sys.argv[sys.argv.index("--big") + 1])
    LIKED[:] = [track(f"b{k:05d}", f"Song {k}", [f"Artist {k % 50}"], f"Album {k // 12}", 60) for k in range(_n)]
ONCE = {"429": True, "401": True}
CHALLENGES = {}


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def send_json(self, obj, code=200):
        body = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def page(self, items, limit, offset, base):
        nxt = None
        if offset + limit < len(items):
            nxt = f"http://127.0.0.1:{self.server.server_port}{base}?" + urlencode({"limit": limit, "offset": offset + limit})
        return {"items": items[offset:offset + limit], "total": len(items), "limit": limit, "offset": offset, "next": nxt}

    def authorised(self):
        if self.headers.get("Authorization", "").startswith("Bearer fake-access"):
            return True
        self.send_json({"error": {"status": 401, "message": "Invalid access token"}}, 401)
        return False

    def do_GET(self):
        url = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(url.query).items()}
        limit, offset = int(q.get("limit", 50)), int(q.get("offset", 0))
        if url.path == "/authorize":
            CHALLENGES["last"] = q.get("code_challenge", "")
            self.send_response(302)
            self.send_header("Location", q["redirect_uri"] + "?" + urlencode({"code": "fake-code", "state": q.get("state", "")}))
            self.end_headers()
            return
        if not self.authorised():
            return
        if url.path == "/v1/me":
            if UNREGISTERED:
                self.send_json({"error": {"status": 403, "message": "User not registered in the Developer Dashboard"}}, 403)
            else:
                self.send_json({"id": "demo", "display_name": "Demo Listener"})
        elif url.path == "/v1/me/playlists":
            items = []
            for pid, p in PLAYLISTS.items():
                mine = p["owner"] == "demo"
                entry = {"id": pid, "name": p["name"], "collaborative": False, "snapshot_id": "s1", "images": None,
                         "owner": {"id": p["owner"], "display_name": "Demo Listener" if mine else "Spotify"}}
                if mine:
                    entry["items"] = {"href": "", "total": len(p["tracks"])}
                    entry["tracks"] = {"href": "", "total": len(p["tracks"])}   # deprecated copy
                items.append(entry)
            self.send_json(self.page(items, 1, offset, "/v1/me/playlists"))   # one per page: exercises paging
        elif url.path == "/v1/me/tracks":
            if ONCE["429"]:
                ONCE["429"] = False
                self.send_response(429)
                self.send_header("Retry-After", "1")
                self.send_header("Content-Length", "0")
                self.end_headers()
                return
            self.send_json(self.page(LIKED, min(limit, 2), offset, "/v1/me/tracks"))
        elif url.path.startswith("/v1/playlists/") and url.path.endswith("/items"):
            pid = url.path.split("/")[3]
            if limit > 50:
                self.send_json({"error": {"status": 400, "message": "Invalid limit"}}, 400)
            elif pid not in PLAYLISTS:
                self.send_json({"error": {"status": 404, "message": "Resource not found"}}, 404)
            elif PLAYLISTS[pid]["owner"] != "demo":
                self.send_json({"error": {"status": 403, "message": "Forbidden"}}, 403)
            elif ONCE["401"]:
                ONCE["401"] = False
                self.send_json({"error": {"status": 401, "message": "The access token expired"}}, 401)
            else:
                self.send_json(self.page(PLAYLISTS[pid]["tracks"], limit, offset, url.path))
        else:   # includes /v1/playlists/<id>/tracks, removed in February 2026
            self.send_json({"error": {"status": 404}}, 404)

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        form = {k: v[0] for k, v in parse_qs(self.rfile.read(length).decode()).items()}
        if urlparse(self.path).path != "/api/token":
            self.send_json({"error": "not_found"}, 404)
            return
        grant = form.get("grant_type")
        if grant == "authorization_code":
            verifier = form.get("code_verifier", "")
            challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).rstrip(b"=").decode()
            if form.get("code") != "fake-code" or challenge != CHALLENGES.get("last"):
                self.send_json({"error": "invalid_grant", "error_description": "PKCE check failed"}, 400)
                return
        elif grant != "refresh_token" or form.get("refresh_token") != "fake-refresh":
            self.send_json({"error": "invalid_grant", "error_description": "Refresh token revoked"}, 400)
            return
        self.send_json({"access_token": "fake-access", "token_type": "Bearer", "expires_in": 3600,
                        "refresh_token": "fake-refresh", "scope": "user-library-read playlist-read-private"})


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 and sys.argv[1].isdigit() else 0
    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    print("ready", server.server_port, flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
