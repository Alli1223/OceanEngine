# OceanEngine

## Building

The game needs Vulkan 1.3 and a C++23 compiler:

    cmake --preset release && cmake --build --preset release
    build/release/bin/ocean

It starts with a menu: join a server, or host a game on this computer (`--host` does that
at once). Esc opens the menu while playing. The player's name, the latest servers and
what is chosen under Settings are kept in `~/.config/ocean/menu.conf`.

### Slower computers

Under Settings, Picture:

- **Detail** (Low, Medium, High) sets the size and reach of the shadows, the steps through
  the fog, the density of the ocean's grid, the spray, the number of lamps and how far trees,
  rocks and houses are drawn.
- **Resolution** draws the world at 50 to 100 % of the window's size and scales it up
  (sharpened); the interface stays sharp. On a weak GPU this does the most.

On an integrated GPU (most laptops) the game starts at Low and 75 % until something else is
chosen. `--quality low|medium|high` and `--render-scale 0.5` override the settings for one run.
To measure: `--probe` logs the time of each GPU pass every 120 frames, and `--no-vsync` lets
the GPU draw as fast as it can.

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

## The interface

What players see is drawn by the engine's own interface, in `engine/src/engine/ui`: `Ui`
(buttons, sliders, text, scrolling, by mouse or keys), `Canvas` (shapes and text) and
`shaders/ui.frag` (wood, paper, brass and rope). The game's boards, sheets and buttons are in
`game/src/Widgets.hpp`. Dear ImGui is only for the debugging windows (F1).

`ocean --show PAGE` opens one screen at once: `title`, `join`, `connecting`, `pause`,
`settings`, `trade`, `deliveries`, `shop`, `store` or `chart`.

The fonts, Berkshire Swash and Overlock, are under the SIL Open Font License; the licences are
beside them in `assets/fonts`.
