#!/usr/bin/env bash
# Brings the installed game server and status page up to date with the repository's
# main branch. Runs as root from ocean-update.timer; everything that comes from the
# repository is fetched, built and tested as the unprivileged user ocean-build.
#
#   ocean_update.sh           update if there is something new, once nobody is playing
#   ocean_update.sh --force   also retry a version that failed, and do not wait for players
set -euo pipefail

REPO=${OCEAN_UPDATE_REPO:-https://github.com/Alli1223/OceanEngine.git}
BRANCH=${OCEAN_UPDATE_BRANCH:-main}
JOBS=${OCEAN_UPDATE_JOBS:-2}
SMOKE_PORT=${OCEAN_UPDATE_SMOKE_PORT:-27590}
TESTS='^(session|handshake|hostile_input|bad_network|restart|config|pause|full_server)$'
RETRY=$((6 * 3600)) # seconds until a version that failed is tried again

HOME_DIR=/var/lib/ocean-build # ocean-build's: untrusted
STATE=/var/lib/ocean-update   # root's
SOURCE=$HOME_DIR/source
PROGRAM=fairwinds_server # as the build and ocean-server.service call it
SERVER=/usr/local/bin/$PROGRAM
WEB=/usr/local/lib/ocean-status
STATUS=/run/ocean-server/status.json

force=false
[[ ${1:-} == --force ]] && force=true
exec 9> "$STATE/lock"
flock -n 9 || { echo "Another update is under way"; exit 0; }

as_builder() { setpriv --reuid=ocean-build --regid=ocean-build --init-groups env -i HOME="$HOME_DIR" PATH=/usr/bin:/bin LANG=C.UTF-8 GIT_TERMINAL_PROMPT=0 "$@"; }
# Reads as ocean-build, so that a link in the build cannot name a file only root may read.
take() { as_builder cat -- "$1" > "$2" && [[ -s $2 ]]; }
saved() { cat "$STATE/$1" 2> /dev/null || true; }
# A number from a server's status file, or nothing if it is missing or older than 5 seconds.
status() {
    python3 -I - "$1" "$2" <<'PY' 2> /dev/null || true
import json, os, sys, time
if time.time() - os.stat(sys.argv[1]).st_mtime < 5:
    value = json.load(open(sys.argv[1]))[sys.argv[2]]
    print(len(value) if isinstance(value, list) else int(value))
PY
}
# Whether it runs as it should: at full speed, or a few steps a second while nobody is there.
ticking() {
    local rate least=45
    rate=$(status "$1" tick_rate)
    [[ $(status "$1" paused) == 1 ]] && least=2
    [[ -n $rate && $rate -ge $least ]]
}
fail() {
    echo "$commit $(date +%s)" > "$STATE/failed"
    echo "NOT updated to ${commit:0:7}: $1" >&2
    exit 1
}

commit=$(as_builder git ls-remote "$REPO" "refs/heads/$BRANCH" | cut -f1)
[[ $commit =~ ^[0-9a-f]{40}$ ]] || { echo "Cannot find branch $BRANCH of $REPO" >&2; exit 1; }
[[ $commit == "$(saved deployed)" ]] && ! $force && exit 0
read -r failed when <<< "$(saved failed)" || true
if ! $force && [[ $commit == "${failed:-}" ]] && (($(date +%s) - when < RETRY)); then exit 0; fi

# --- Build and test, while the old server goes on
if [[ $commit != "$(saved built)" ]] || $force; then
    echo "Building ${commit:0:7}"
    [[ -d $SOURCE/.git ]] || as_builder git clone -q --no-checkout "$REPO" "$SOURCE"
    as_builder git -C "$SOURCE" fetch -q --force "$REPO" "$commit"
    as_builder git -C "$SOURCE" checkout -q --force --detach "$commit"
    cd "$SOURCE"
    as_builder rm -rf build/server/bin # if a program changes its name, the old one must not pass for the new
    # Without debug information, which takes most of the disk space and much of the memory.
    build() { as_builder cmake --preset server -DCMAKE_CXX_FLAGS_RELWITHDEBINFO='-O2 -DNDEBUG' && as_builder cmake --build --preset server -j "$1"; }
    # The second time one file at a time: perhaps the memory did not last.
    if ! build "$JOBS" > "$STATE/build.log" 2>&1 && ! build 1 > "$STATE/build.log" 2>&1; then
        tail -n 25 "$STATE/build.log" >&2
        fail "it does not build (all of it: $STATE/build.log)"
    fi
    if ! as_builder ctest --test-dir build/server -R "$TESTS" --no-tests=error --repeat until-pass:3 --timeout 180 -j "$JOBS" --output-on-failure > "$STATE/test.log" 2>&1; then
        tail -n 25 "$STATE/test.log" >&2
        fail "its tests fail (all of it: $STATE/test.log)"
    fi
    # With the options it will be given, on another port.
    smoke=$HOME_DIR/smoke.json
    as_builder rm -f "$smoke"
    # shellcheck disable=SC2086
    as_builder timeout 12 build/server/bin/$PROGRAM ${OCEAN_SERVER_ARGS:-} --port "$SMOKE_PORT" --status-file "$smoke" > "$STATE/smoke.log" 2>&1 &
    good=false
    for _ in {1..9}; do sleep 1; ticking "$smoke" && good=true; done
    wait $! || true
    $good || { tail -n 10 "$STATE/smoke.log" >&2; fail "it does not run"; }

    rm -rf "$STATE/new" && mkdir "$STATE/new"
    take build/server/bin/$PROGRAM "$STATE/new/ocean_server" || fail "there is no $PROGRAM in it. If it has another name now: PROGRAM in ocean_update.sh"
    for f in ocean_status.py index.html; do take "server/web/$f" "$STATE/new/$f" || fail "server/web/$f is missing"; done
    for f in ocean-server.service web/ocean-status.service web/ocean-control.service web/ocean-control.path web/ocean_control.py update/ocean_update.sh; do # root's word: not installed unseen
        case $f in
            *.py) installed=/usr/local/lib/ocean-control/${f##*/} ;;
            *.sh) installed=/usr/local/lib/ocean-update/${f##*/} ;;
            *) installed=/etc/systemd/system/${f##*/} ;;
        esac
        as_builder cat "server/$f" 2> /dev/null | cmp -s - "$installed" || echo "Note: server/$f differs from the installed one. To use it, run the install.sh of its directory"
    done
    echo "$commit" > "$STATE/built"
fi

# --- Put it in place
if ! cmp -s "$STATE/new/ocean_server" "$SERVER"; then
    players=$(status "$STATUS" players)
    if ! $force && ((${players:-0} > 0)); then
        echo "${commit:0:7} is ready; waiting for $players player(s) to leave"
        exit 0
    fi
    cp -p "$SERVER" "$STATE/ocean_server.old"
    install -m 755 "$STATE/new/ocean_server" "$SERVER.new" && mv "$SERVER.new" "$SERVER"
    if systemctl is-active -q ocean-server; then # someone who stopped it wants it stopped
        systemctl restart ocean-server
        sleep 8
        if ! ticking "$STATUS"; then
            install -m 755 "$STATE/ocean_server.old" "$SERVER.new" && mv "$SERVER.new" "$SERVER"
            systemctl reset-failed ocean-server || true
            systemctl restart ocean-server
            fail "the service did not come up; went back to the version before"
        fi
    fi
    echo "Game server updated"
fi
if [[ -d $WEB ]] && ! { cmp -s "$STATE/new/ocean_status.py" "$WEB/ocean_status.py" && cmp -s "$STATE/new/index.html" "$WEB/index.html"; }; then
    rm -rf "$STATE/web.old" && cp -a "$WEB" "$STATE/web.old"
    install -m 644 "$STATE/new/ocean_status.py" "$STATE/new/index.html" "$WEB/"
    if systemctl is-active -q ocean-status; then
        systemctl restart ocean-status
        sleep 3
        if ! systemctl is-active -q ocean-status; then
            install -m 644 "$STATE/web.old/ocean_status.py" "$STATE/web.old/index.html" "$WEB/"
            systemctl reset-failed ocean-status || true
            systemctl restart ocean-status
            fail "the status page did not come up; went back to the version before"
        fi
    fi
    echo "Status page updated"
fi
echo "$commit" > "$STATE/deployed"
rm -f "$STATE/failed"
echo "Up to date with $BRANCH at ${commit:0:7}"
