#!/usr/bin/env python3
"""Status page of the Fairwinds game server: the machine's load and the game's own numbers.

Needs nothing but Python. Reads files only; it cannot change anything.
"""
import argparse
import collections
import http.server
import ipaddress
import json
import os
import pathlib
import threading
import time

PERIOD = 2.0  # seconds between samples
KEPT = 450    # samples: 15 minutes
STALE = 5.0   # seconds after which the game's file is no longer believed
CGROUP = pathlib.Path("/sys/fs/cgroup")
PAGE = pathlib.Path(__file__).with_name("index.html")
HEADERS = {
    "Cache-Control": "no-store",
    "X-Content-Type-Options": "nosniff",
    "X-Frame-Options": "DENY",
    "Referrer-Policy": "no-referrer",
    "Content-Security-Policy": "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; img-src data:",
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


def handler(sampler, public):
    class Handler(http.server.BaseHTTPRequestHandler):
        server_version, sys_version = "ocean-status", ""
        timeout = 10

        def do_GET(self):
            who = ipaddress.ip_address(self.client_address[0])
            if not public and not (who.is_private or who.is_loopback):
                return self.reply(403, "text/plain", b"Only for the local network.\n")
            path = self.path.partition("?")[0]
            if path == "/":
                return self.reply(200, "text/html; charset=utf-8", PAGE.read_bytes())
            if path in ("/api/stats", "/api/history"):
                return self.reply(200, "application/json", json.dumps(sampler.answer(path == "/api/history")).encode())
            return self.reply(404, "text/plain", b"Not found.\n")

        def reply(self, code, kind, body):
            self.send_response(code)
            for name, value in {**HEADERS, "Content-Type": kind, "Content-Length": str(len(body))}.items():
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
    a = p.parse_args()
    sampler = Sampler(a.status_file, a.unit)
    threading.Thread(target=sampler.run, daemon=True).start()
    http.server.ThreadingHTTPServer((a.bind, a.port), handler(sampler, a.public)).serve_forever()


if __name__ == "__main__":
    main()
