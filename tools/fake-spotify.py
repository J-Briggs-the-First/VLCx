#!/usr/bin/env python3
"""A stand-in for Spotify's accounts and Web API, for VLCx's tests and UI check (phase 8).

    python3 tools/fake-spotify.py [port]      # prints "ready <port>" when listening

Answers what SpotifyAccount uses, with the same shapes as the real service:
  GET  /authorize            consent page: redirects straight back to redirect_uri with a code
  POST /api/token            authorization_code (checks PKCE) and refresh_token grants
  GET  /v1/me                the profile
  GET  /v1/me/playlists      two playlists (paged)
  GET  /v1/me/tracks         Liked Songs (paged, limit/offset)
  GET  /v1/playlists/<id>/tracks
The tracks mix songs in the UI check's demo library (some with "Remaster" or "feat." in the title,
one live version) with songs that aren't there, so matching has found, likely and missing results.
Nothing here talks to the real Spotify.
"""

import base64
import hashlib
import json
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlencode, urlparse


def track(tid, title, artists, album, seconds, image=""):
    return {"track": {"type": "track", "id": tid, "name": title, "duration_ms": seconds * 1000,
                      "artists": [{"name": a} for a in artists],
                      "album": {"name": album, "images": [{"url": image}] if image else []},
                      "external_ids": {"isrc": "XX" + tid.upper()}}}


LIKED = [
    track("t01", "Highway", ["The Seek Bars"], "Night Drive", 30),
    track("t02", "Main Theme", ["Juxtopposed"], "Redesign OST", 20),
    track("t03", "Neon Rain - 2026 Remaster", ["The Seek Bars"], "Night Drive", 30),
    track("t04", "Midnight Signal", ["The Seek Bars"], "Night Drive", 214),
    track("t05", "Seek Bar Blues", ["Juxtopposed"], "Redesign OST", 20),
]
PLAYLISTS = {
    "roadtrip": {"name": "Road Trip", "tracks": [
        track("t01", "Highway", ["The Seek Bars"], "Night Drive", 30),
        track("t06", "Last Exit (feat. The Cones)", ["The Seek Bars", "The Cones"], "Night Drive", 30),
        track("t07", "Paper Planes Over Lisbon", ["Ana Vel"], "Atlantic", 187),
        track("t08", "Night Mode (Live)", ["Juxtopposed"], "Live at the Figma", 241),
        track("t02", "Main Theme", ["Juxtopposed"], "Redesign OST", 20),
        {"track": None},                                     # a track that was removed from Spotify
    ]},
    "focus": {"name": "Focus", "tracks": [
        track("t09", "Night Mode", ["Juxtopposed"], "Redesign OST", 20),
        track("t10", "Quiet Hours", ["Ana Vel"], "Atlantic", 205),
    ]},
}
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
            self.send_json({"id": "demo", "display_name": "Demo Listener"})
        elif url.path == "/v1/me/playlists":
            items = [{"id": pid, "name": p["name"], "owner": {"display_name": "Demo Listener"}, "snapshot_id": "s1",
                      "images": [], "tracks": {"total": len(p["tracks"])}} for pid, p in PLAYLISTS.items()]
            self.send_json(self.page(items, 1, offset, "/v1/me/playlists"))   # one per page: exercises paging
        elif url.path == "/v1/me/tracks":
            self.send_json(self.page(LIKED, min(limit, 2), offset, "/v1/me/tracks"))
        elif url.path.startswith("/v1/playlists/") and url.path.endswith("/tracks"):
            pid = url.path.split("/")[3]
            if pid not in PLAYLISTS:
                self.send_json({"error": {"status": 404}}, 404)
            else:
                self.send_json(self.page(PLAYLISTS[pid]["tracks"], limit, offset, url.path))
        else:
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
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 0
    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    print("ready", server.server_port, flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
