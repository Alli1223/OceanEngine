#!/usr/bin/env python3
"""Status page of the Fairwinds game server: the machine's load and the game's own numbers.

Needs nothing but Python. With a password it also has controls. It has no rights to carry them
out itself: it leaves a request for ocean_control.py, which does only what is on its list.
"""
import argparse
import collections
import hmac
import http.cookies
import http.server
import ipaddress
import json
import os
import pathlib
import secrets
import threading
import time

PERIOD = 2.0  # seconds between samples
KEPT = 450    # samples: 15 minutes
STALE = 5.0   # seconds after which the game's file is no longer believed
SESSION = 12 * 3600 # seconds a login lasts
PATIENCE = 180      # seconds to wait for a request to be carried out
CGROUP = pathlib.Path("/sys/fs/cgroup")
PAGE = pathlib.Path(__file__).with_name("index.html")
HEADERS = {
    "Cache-Control": "no-store",
    "X-Content-Type-Options": "nosniff",
    "X-Frame-Options": "DENY",
    "Referrer-Policy": "no-referrer",
    "Content-Security-Policy": "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; img-src data:; base-uri 'none'; form-action 'none'; frame-ancestors 'none'",
}


def read(path):
    try:
        return pathlib.Path(path).read_text(errors="replace")
    except OSError:
        return ""


def table(path):
    """'name value' or 'name: value kB' lines."""
    out = {}
    for line in read(path).splitlines():
        parts = line.replace(":", " ").split()
        if len(parts) >= 2 and parts[1].isdigit():
            out[parts[0]] = int(parts[1])
    return out


def network():
    received = sent = 0
    for line in read("/proc/net/dev").splitlines()[2:]:
        name, _, rest = line.partition(":")
        if name.strip() == "lo" or name.strip().startswith(("docker", "br-", "veth")):
            continue
        fields = rest.split()
        received, sent = received + int(fields[0]), sent + int(fields[8])
    return received, sent


class Sampler:
    def __init__(self, status_file, unit):
        self.status_file = pathlib.Path(status_file)
        self.group = CGROUP / "system.slice" / unit
        self.lock = threading.Lock()
        self.history = collections.deque(maxlen=KEPT)
        self.current = {}
        self.last = None

    def counters(self):
        # In a container /proc/stat may tell of the whole host; the root group tells of this machine.
        used = table(CGROUP / "cpu.stat").get("usage_usec")
        if used is None:
            ticks = [int(v) for v in read("/proc/stat").splitlines()[0].split()[1:9]]
            used = (sum(ticks) - ticks[3] - ticks[4]) * 1e6 / os.sysconf("SC_CLK_TCK")
        return {"at": time.monotonic(), "cpu": used, "game": table(self.group / "cpu.stat").get("usage_usec"), "net": network()}

    def game(self):
        try:
            if time.time() - self.status_file.stat().st_mtime > STALE:
                return None
            state = json.loads(self.status_file.read_text(errors="replace"))
            return state if isinstance(state, dict) else None
        except (OSError, ValueError):
            return None

    def sample(self):
        now, before = self.counters(), self.last
        self.last = now
        if before is None:
            return
        passed = now["at"] - before["at"]
        cores = os.cpu_count() or 1
        memory = table("/proc/meminfo")
        total = memory.get("MemTotal", 0) * 1024
        disk = os.statvfs("/")
        system = {
            "cpu": round(max(0.0, now["cpu"] - before["cpu"]) / passed / 1e4 / cores, 2),  # % of all cores
            "cores": cores,
            "load": [float(v) for v in read("/proc/loadavg").split()[:3]],
            "memory_used": total - memory.get("MemAvailable", 0) * 1024,
            "memory_total": total,
            "disk_used": (disk.f_blocks - disk.f_bfree) * disk.f_frsize,
            "disk_total": disk.f_blocks * disk.f_frsize,
            "uptime": float((read("/proc/uptime") or "0").split()[0]),
            "received": round((now["net"][0] - before["net"][0]) / passed),
            "sent": round((now["net"][1] - before["net"][1]) / passed),
        }
        game = self.game()
        if game is not None:
            for private in ("host", "answer"): # for those who have logged in
                game.pop(private, None)
            held = table(self.group / "memory.stat")
            game["memory"] = held.get("anon")
            both = now["game"] is not None and before["game"] is not None and now["game"] >= before["game"]
            game["cpu"] = round((now["game"] - before["game"]) / passed / 1e4, 2) if both else None  # % of one core
        g = game or {}
        point = {
            "t": round(time.time(), 1),
            "tick": g.get("tick_rate"),
            "step": g.get("slowest_step_ms"),
            "players": len(g["players"]) if "players" in g else None,
            "game_memory": g.get("memory"),
            "cpu": system["cpu"],
            "memory": system["memory_used"],
        }
        with self.lock:
            self.history.append(point)
            self.current = {"system": system, "game": game, "point": point, "period": PERIOD}

    def game_host(self):
        """What can be changed in the game, as it is now: fresher than the last sample."""
        return (self.game() or {}).get("host")

    def run(self):
        while True:
            try:
                self.sample()
            except Exception as error:  # one bad reading must not end the page
                print("sample failed:", error, flush=True)
            time.sleep(PERIOD)

    def answer(self, history):
        with self.lock:
            return dict(self.current, history=list(self.history)) if history else self.current


def settings(path):
    """What the server's options say, as the page shows it."""
    out = {"seed": 1337, "ship": "", "weather": "dynamic", "traders": 6, "hour": None, "world": {}}
    words, frozen, hour = [], False, 0.0
    for line in read(path).splitlines():
        if line.startswith("OCEAN_SERVER_ARGS="):
            words = line.partition("=")[2].strip().strip("\"'").split()
    for word, value in zip(words, words[1:] + [""]):
        try:
            if word in ("--seed", "--traders"):
                out[word[2:]] = int(value)
            elif word in ("--ship", "--weather"):
                out[word[2:]] = value
            elif word == "--world" and "=" in value:
                out["world"].update([value.split("=", 1)])
            elif word == "--time":
                hour = float(value)
            elif word == "--freeze-time":
                frozen = True
        except ValueError:
            pass
    if frozen:
        out["hour"] = int(hour) % 24
    return out


class Control:
    """Who may use the controls, and the one request under way."""

    def __init__(self, password, folder, result, settings_file, sampler):
        self.sampler = sampler
        self.password = password
        self.request = pathlib.Path(folder) / "request.json"
        self.result, self.settings_file = result, settings_file
        self.saves = pathlib.Path(result).with_name("saves.json")
        self.lock = threading.Lock()
        self.sessions = {}  # token: when it ends
        self.failures = collections.deque()  # when, whoever it was
        self.pending = None  # id, since when

    def login(self, password):
        """A session, None for a wrong password, False for too many tries."""
        with self.lock:
            now = time.monotonic()
            while self.failures and now - self.failures[0] > 60:
                self.failures.popleft()
            if len(self.failures) >= 10:
                return False
            if not hmac.compare_digest(password.encode(), self.password.encode()):
                self.failures.append(now)
                return None
            self.sessions = {k: v for k, v in self.sessions.items() if v > now}
            token = secrets.token_urlsafe(32)
            self.sessions[token] = now + SESSION
            return token

    def known(self, token):
        with self.lock:
            return self.sessions.get(token, 0) > time.monotonic()

    def logout(self, token):
        with self.lock:
            self.sessions.pop(token, None)

    def state(self):
        last, saves = None, None
        try:
            last = json.loads(read(self.result) or "null")
            saves = json.loads(read(self.saves) or "null")
        except ValueError:
            pass
        with self.lock:
            if self.pending and ((last or {}).get("id") == self.pending[0] or time.monotonic() - self.pending[1] > PATIENCE):
                self.pending = None
            busy = self.pending[0] if self.pending else None
        return {"settings": settings(self.settings_file), "busy": busy, "result": last, "saves": saves, "host": self.sampler.game_host()}

    def ask(self, action, wanted):
        """The number of the request, or None while another is under way."""
        self.state()
        with self.lock:
            if self.pending:
                return None
            number = secrets.randbits(48)
            fresh = self.request.with_name("request.new")
            fresh.write_text(json.dumps({"id": number, "action": action, "settings": wanted}))
            fresh.replace(self.request)
            self.pending = (number, time.monotonic())
            return number


def handler(sampler, public, control=None):
    class Handler(http.server.BaseHTTPRequestHandler):
        server_version, sys_version = "ocean-status", ""
        timeout = 10

        def local(self):
            who = ipaddress.ip_address(self.client_address[0])
            return who.is_private or who.is_loopback

        def token(self):
            try:
                return http.cookies.SimpleCookie(self.headers.get("Cookie", ""))["ocean"].value
            except (KeyError, http.cookies.CookieError):
                return ""

        def do_POST(self):
            """The controls: always for the local network only, and never for another site's page."""
            origin = self.headers.get("Origin")
            if not control or not self.local() or self.headers.get_content_type() != "application/json" or (origin and origin.partition("://")[2] != self.headers.get("Host")):
                return self.say(403, {"error": "Not allowed"})
            try:
                size = int(self.headers.get("Content-Length", ""))
                body = json.loads(self.rfile.read(size)) if 0 < size <= 4096 else None
            except ValueError:
                body = None
            if not isinstance(body, dict):
                self.close_connection = True
                return self.say(400, {"error": "Cannot read that"})
            if self.path == "/api/login":
                token = control.login(str(body.get("password", "")))
                if token is False:
                    return self.say(429, {"error": "Too many tries. Wait a minute"})
                if token is None:
                    time.sleep(0.5)
                    return self.say(401, {"error": "Wrong password"})
                return self.say(200, control.state(), f"ocean={token}; Path=/; Max-Age={SESSION}; HttpOnly; SameSite=Strict")
            if not control.known(self.token()):
                return self.say(401, {"error": "Log in first"})
            if self.path == "/api/logout":
                control.logout(self.token())
                return self.say(200, {}, "ocean=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict")
            if self.path == "/api/control":
                number = control.ask(body.get("action"), body.get("settings"))
                return self.say(202, {"id": number}) if number else self.say(409, {"error": "Something else is under way"})
            return self.say(404, {"error": "Not found"})

        def do_GET(self):
            if not public and not self.local():
                return self.reply(403, "text/plain", b"Only for the local network.\n")
            path = self.path.partition("?")[0]
            if path == "/":
                return self.reply(200, "text/html; charset=utf-8", PAGE.read_bytes())
            if path in ("/api/stats", "/api/history"):
                return self.reply(200, "application/json", json.dumps(sampler.answer(path == "/api/history")).encode())
            if path == "/api/control":
                if not control or not self.local():
                    return self.say(404, {"error": "No controls"})
                return self.say(200, control.state()) if control.known(self.token()) else self.say(401, {"error": "Log in first"})
            return self.reply(404, "text/plain", b"Not found.\n")

        def say(self, code, what, cookie=None):
            self.reply(code, "application/json", json.dumps(what).encode(), {"Set-Cookie": cookie} if cookie else {})

        def reply(self, code, kind, body, more={}):
            self.send_response(code)
            for name, value in {**HEADERS, **more, "Content-Type": kind, "Content-Length": str(len(body))}.items():
                self.send_header(name, value)
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

    return Handler


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--port", type=int, default=8080)
    p.add_argument("--bind", default="0.0.0.0")
    p.add_argument("--status-file", default="/run/ocean-server/status.json")
    p.add_argument("--unit", default="ocean-server.service", help="whose memory and CPU time to show")
    p.add_argument("--public", action="store_true", help="also answer addresses outside the local network")
    p.add_argument("--settings-file", default="/etc/default/ocean-server")
    p.add_argument("--password-file", help="turns the controls on; the service gets it from systemd")
    p.add_argument("--request-dir", default=os.environ.get("RUNTIME_DIRECTORY", "/run/ocean-status"))
    p.add_argument("--result-file", default="/run/ocean-control/result.json")
    a = p.parse_args()
    if not a.password_file and "CREDENTIALS_DIRECTORY" in os.environ:
        a.password_file = os.path.join(os.environ["CREDENTIALS_DIRECTORY"], "password")
    password = read(a.password_file).strip() if a.password_file else ""
    sampler = Sampler(a.status_file, a.unit)
    control = Control(password, a.request_dir, a.result_file, a.settings_file, sampler) if len(password) >= 8 else None
    print("Controls are", "on" if control else "off: no password of 8 or more characters", flush=True)
    threading.Thread(target=sampler.run, daemon=True).start()
    http.server.ThreadingHTTPServer((a.bind, a.port), handler(sampler, a.public, control)).serve_forever()


if __name__ == "__main__":
    main()
