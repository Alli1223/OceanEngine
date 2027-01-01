#!/usr/bin/env python3
"""Does what the status page asks for. Runs as root, started by ocean-control.path.

The page has no rights of its own: it leaves one request in a file, and nothing but the
actions below can come of it. The request is not trusted.
"""
import json
import os
import pathlib
import re
import stat
import struct
import subprocess
import sys
import time

REQUEST = pathlib.Path("/run/ocean-status/request.json")
RESULT = pathlib.Path("/run/ocean-control/result.json")
SAVES = pathlib.Path("/run/ocean-control/saves.json")
STATUS = pathlib.Path("/run/ocean-server/status.json")
SETTINGS = pathlib.Path("/etc/default/ocean-server")
WORLD = pathlib.Path("/var/lib/private/ocean-server/world.sav")
LARGEST = 16 << 20 # bytes of a save, as for the server
SERVER = "ocean-server.service"
WEATHER = ("dynamic", "clear", "rain", "gale", "storm", "fog")


class Refused(Exception):
    pass


def systemctl(*args):
    done = subprocess.run(["/usr/bin/systemctl", *args], capture_output=True, text=True, timeout=100)
    if done.returncode:
        raise Refused(f"systemctl {args[0]} failed: {done.stderr.strip()[:200]}")


def status():
    try:
        if time.time() - STATUS.stat().st_mtime < 3:
            return json.loads(STATUS.read_text(errors="replace"))
    except (OSError, ValueError):
        pass
    return None


def comes_up(since):
    """Whether a server started after `since` is running. A new world takes a few seconds."""
    for _ in range(40):
        time.sleep(0.5)
        state = status()
        if state and STATUS.stat().st_mtime > since and state["uptime"] <= time.time() - since + 1:
            return True
    return False


def restart():
    systemctl("reset-failed", SERVER)
    since = time.time()
    systemctl("restart", SERVER)
    return comes_up(since)


# --- Settings: the options in OCEAN_SERVER_ARGS. Those that are not ours stay as they are.

def whole(value, low, high, name):
    if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
        raise Refused(f"{name} must be a whole number from {low} to {high}")
    return value


def arguments(wanted):
    """The server's options for the settings on the page, checked."""
    if not isinstance(wanted, dict) or set(wanted) != {"seed", "ship", "weather", "traders", "hour"}:
        raise Refused("These settings are not complete")
    out = ["--seed", str(whole(wanted["seed"], 0, 2**32 - 1, "The seed"))]
    ship, weather, hour = wanted["ship"], wanted["weather"], wanted["hour"]
    if ship:
        if not isinstance(ship, str) or not re.fullmatch(r"[a-z0-9-]{1,30}", ship):
            raise Refused("There is no such ship")
        out += ["--ship", ship]
    if weather not in WEATHER:
        raise Refused("There is no such weather")
    out += ["--weather", weather, "--traders", str(whole(wanted["traders"], 0, 12, "Trading ships"))]
    if hour is not None:
        out += ["--time", str(whole(hour, 0, 23, "The hour")), "--freeze-time"]
    return out


OURS = ("--seed", "--ship", "--weather", "--traders", "--time", "--freeze-time")


def merged(text, new, instead_of=OURS):
    """The settings file with these options in it."""
    lines = text.splitlines()
    at = [i for i, line in enumerate(lines) if line.startswith("OCEAN_SERVER_ARGS=")]
    old = lines[at[-1]].partition("=")[2].strip().strip("\"'").split() if at else []
    kept, i = [], 0
    while i < len(old):
        if old[i] in instead_of:
            i += 1 if old[i] == "--freeze-time" else 2
            continue
        kept.append(old[i])
        i += 1
    line = f'OCEAN_SERVER_ARGS="{" ".join(kept + new)}"'
    if at:
        lines[at[-1]] = line
    else:
        lines.append(line)
    return "\n".join(lines) + "\n"


def write(path, text):
    fresh = path.with_name(path.name + ".new")
    fresh.write_text(text)
    fresh.chmod(0o644)
    fresh.replace(path)


# --- Actions: each returns what to tell the player

def do_save(_):
    state = status()
    if not state:
        raise Refused("The game server is not running")
    if "saved_at" not in state: # an older one would be ended by the signal
        raise Refused("This version of the server saves by itself, but not on request")
    since = int(time.time())
    systemctl("kill", "--kill-whom=main", "--signal=SIGUSR1", SERVER)
    for _ in range(12):
        time.sleep(0.5)
        if (status() or {}).get("saved_at", 0) >= since:
            return "World saved"
    raise Refused("The server did not save the world. See: journalctl -u ocean-server")


def do_restart(_):
    if not restart():
        raise Refused("The server did not come up. See: journalctl -u ocean-server")
    return "Server restarted"


def do_start(_):
    do_restart(_)
    return "Server started"


def do_stop(_):
    systemctl("stop", SERVER)
    return "Server stopped, world saved"


def do_settings(request):
    before = SETTINGS.read_text() if SETTINGS.exists() else ""
    after = merged(before, arguments(request.get("settings")))
    if after == before:
        return "Nothing to change"
    write(SETTINGS, after)
    if restart():
        return "Settings saved, server restarted"
    write(SETTINGS, before)
    restart()
    raise Refused("The server does not start with these settings. The old ones are back")


# --- Saves: files beside the world the server is using. They are the server's: links are not
# followed, and what is in them is only shown.

def look_into(path):
    """The bytes of a save."""
    handle = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(handle, "rb") as file:
        if not stat.S_ISREG(os.fstat(handle).st_mode):
            raise OSError("not a file")
        return file.read(LARGEST)


def made_of(data):
    """(version, seed, the rest of what makes the islands) of a save, or None. See WorldSave.cpp."""
    if len(data) < 40 or data[:8] != b"OCEANSAV":
        return None
    version, length = struct.unpack_from("<IQ", data, 8)
    seed, size = struct.unpack_from("<II", data, 28)
    if length != len(data) - 28 or 36 + size + 8 > len(data):
        return None
    return version, seed, data[40:36 + size], struct.unpack_from("<d", data, 36 + size)[0]


def saves():
    """What can be loaded, the latest first."""
    try:
        now = made_of(look_into(WORLD))
    except OSError:
        now = None
    out = []
    for path in list(WORLD.parent.glob("*.sav")) + list(WORLD.parent.glob("world.sav.*")):
        if path == WORLD or path.name.endswith(".new"):
            continue
        try:
            made, when = made_of(look_into(path)), path.lstat().st_mtime
        except OSError:
            continue
        if made:
            out.append({"file": path.name, "at": int(when), "seed": made[1], "sailed": int(made[3]) if 0 <= made[3] < 1e12 else 0,
                        "older": bool(now) and made[2] != now[2], "newer": bool(now) and made[0] > now[0]})
    return sorted(out, key=lambda s: -s["at"])


def chosen(request):
    """The file of the save the request names, which must be one of the list."""
    wanted = request.get("settings")
    name = wanted.get("file") if isinstance(wanted, dict) else None
    for save in saves():
        if save["file"] == name:
            return WORLD.with_name(name), save
    raise Refused("There is no such save")


def twin(path):
    """Another save with the same in it."""
    data = look_into(path)
    for save in saves():
        other = WORLD.with_name(save["file"])
        if other != path and look_into(other) == data:
            return other
    return None


def set_aside():
    """The files the server made of worlds it could not go on with."""
    return set(WORLD.parent.glob("world.sav.*"))


def begin_again(before, after, load=None):
    """Another world, with these settings: an empty one, or a save. Returns what became of the
    old one. If the server does not take it, everything is put back."""
    systemctl("stop", SERVER)
    kept, aside = None, set_aside()
    if WORLD.exists():
        name = time.strftime("world-%Y%m%d-%H%M%S")
        kept = next(p for p in (WORLD.with_name(name + more + ".sav") for more in ("", *(f"-{n}" for n in range(2, 99)))) if not p.exists())
        WORLD.rename(kept)
    try:
        if load:
            os.link(load, WORLD, follow_symlinks=False) # the server replaces its file, and never writes into it
        if after != before:
            write(SETTINGS, after)
        up = restart()
        refused = [p for p in set_aside() - aside if not p.name.startswith("world.sav.seed-")]
        if up and not (load and refused):
            for path in set_aside() - aside: # the server's own copy of what was loaded
                if load and path.samefile(load):
                    path.unlink()
            same = kept and twin(kept)
            if same:
                kept.unlink()
            return ". The world before is in the list of saves" + (f" as {same.stem}" if same and not re.match(r"world[-.]", same.name) else "") if kept else ""
    except (OSError, Refused) as error:
        print("Error:", repr(error), file=sys.stderr)
    systemctl("stop", SERVER)
    for path in set_aside() - aside:
        if load and path.samefile(load):
            path.unlink()
    if after != before:
        write(SETTINGS, before)
    if kept:
        kept.replace(WORLD)
    else:
        WORLD.unlink(missing_ok=True)
    if restart():
        raise Refused("The server does not start with this world. The one before is back")
    raise Refused("The server did not come up. The world before is back in its place. See: journalctl -u ocean-server")


def do_save_as(request):
    wanted = request.get("settings")
    name = wanted.get("name") if isinstance(wanted, dict) else None
    if not isinstance(name, str) or not re.fullmatch(r"\w[\w -]{0,38}\w|\w", name):
        raise Refused("A name has up to 40 letters, digits, spaces, - and _")
    path = WORLD.with_name(name + ".sav")
    if name.lower() == "world" or any(name.lower() == p.stem.lower() for p in WORLD.parent.glob("*.sav")):
        raise Refused("There is a save with this name already")
    if status():
        do_save(request)
    try:
        data = look_into(WORLD)
    except FileNotFoundError:
        raise Refused("There is no world to save yet")
    owner = WORLD.lstat()
    handle = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o644)
    try:
        with os.fdopen(handle, "wb") as file:
            file.write(data)
            file.flush()
            os.fsync(handle)
            os.fchown(handle, owner.st_uid, owner.st_gid)
    except OSError:
        path.unlink()
        raise
    return f"Saved as {name}"


def called(path):
    return "Save" if re.match(r"world[-.]", path.name) else path.stem


def do_load(request):
    path, save = chosen(request)
    if save["newer"]:
        raise Refused("This save is from a newer version of the server")
    before = SETTINGS.read_text() if SETTINGS.exists() else ""
    after = merged(before, ["--seed", str(save["seed"])], ("--seed",)) # else it is another world to the server
    old = begin_again(before, after, path)
    return f"{called(path)} loaded" + (", but the islands have changed since: only its gold and furniture came along" if save["older"] else "") + old


def do_delete(request):
    path, _ = chosen(request)
    path.unlink()
    return f"{called(path)} deleted"


def do_list(_):
    return "" # main() writes the list after every request


def do_new_world(request):
    """With another seed if one is given, else the same islands."""
    wanted = request.get("settings")
    before = after = SETTINGS.read_text() if SETTINGS.exists() else ""
    if wanted is not None:
        if not isinstance(wanted, dict) or set(wanted) != {"seed"}:
            raise Refused("There is no such world")
        after = merged(before, ["--seed", str(whole(wanted["seed"], 0, 2**32 - 1, "The seed"))], ("--seed",))
    return "New world started" + (f" with seed {wanted['seed']}" if wanted else "") + begin_again(before, after)


def do_defaults(_):
    """All settings on the page as they come, and an empty world."""
    before = SETTINGS.read_text() if SETTINGS.exists() else ""
    return "Everything is back to the defaults, in a new world" + begin_again(before, merged(before, []))


def do_update(_):
    systemctl("start", "--no-block", "ocean-update.service")
    return "Looking for a new version. It is installed once nobody is playing"


ACTIONS = {"save": do_save, "restart": do_restart, "start": do_start, "stop": do_stop,
           "settings": do_settings, "new_world": do_new_world, "defaults": do_defaults,
           "save_as": do_save_as, "load": do_load, "delete": do_delete, "list": do_list, "update": do_update}


def main():
    # The directory belongs to the page: do not follow a link, or wait for a pipe.
    handle = os.open(REQUEST, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        raw = os.read(handle, 4096)
    finally:
        os.close(handle)
        REQUEST.unlink()
    number, ok, message = None, False, "This request makes no sense"
    try:
        request = json.loads(raw)
        if isinstance(request, dict) and isinstance(request.get("id"), int):
            number = request["id"]
            action = ACTIONS.get(request.get("action")) if isinstance(request.get("action"), str) else None
            if action:
                ok, message = True, action(request)
    except Refused as why:
        ok, message = False, str(why)
    except Exception as error:
        ok, message = False, "Something went wrong. See: journalctl -u ocean-control"
        print("Error:", repr(error), file=sys.stderr)
    if message:
        print(message)
    try:
        write(SAVES, json.dumps(saves()))
    except OSError as error:
        print("Error:", repr(error), file=sys.stderr)
    write(RESULT, json.dumps({"id": number, "ok": ok, "message": message}))


if __name__ == "__main__":
    main()
