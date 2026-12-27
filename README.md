# OceanEngine

## Building

The game needs Vulkan 1.3 and a C++23 compiler:

    cmake --preset release && cmake --build --preset release
    build/release/bin/ocean

It starts with a menu: join a server, or host a game on this computer (`--host` does that
at once). Esc opens the menu while playing. The player's name and the latest servers are
kept in `~/.config/ocean/menu.conf`.

The dedicated server and the tests need neither Vulkan nor a window:

    cmake --preset server && cmake --build --preset server
    ctest --test-dir build/server --output-on-failure

## Running a server

`ocean_server` is headless: it runs the simulation and nothing else.

    build/server/bin/ocean_server --port 27500 --seed 1234

`ocean --headless` (or `--server`) does the same from the full game. To install the
server as a systemd service that starts with the machine, and to update it later:

    server/install.sh

| | |
|---|---|
| Settings | `/etc/default/ocean-server`, then `sudo systemctl restart ocean-server` |
| Log | `journalctl -u ocean-server -f` |
| Stop, start | `sudo systemctl stop ocean-server`, `sudo systemctl start ocean-server` |
| Uninstall | `sudo systemctl disable --now ocean-server`, then delete the service, the settings and `/usr/local/bin/ocean_server` |

A status page shows the tick rate, players, memory and the machine's load at
`http://<this machine>:8080`. It answers the local network only (`--public` in
`/etc/default/ocean-status` changes that) and reads what the server writes with
`--status-file`. To install or update it:

    server/web/install.sh

To let people in from the internet, forward **UDP** port 27500 on the router to this
machine (TCP is not used) and allow it in the firewall if there is one
(`sudo ufw allow 27500/udp`).

Players start the game, choose "Join a server" and enter your address, with `:port` behind
it if it is not 27500. `ocean --join your.address` skips the menu.

Good to know:

- Game and server must be built from versions with the same protocol
  (`kProtocolMagic`). With a different one, the client keeps saying "Connecting to".
- There is room for 16 players. There is no password: whoever knows the address can join.
- While nobody is there, time stands still.
- The world is made from the settings. Ships' positions and the clock are not saved: a
  restart begins again at the start.
