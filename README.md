# OceanEngine

## Building

The game needs Vulkan 1.3 and a C++23 compiler:

    cmake --preset release && cmake --build --preset release
    build/release/bin/ocean

It starts with a menu: join a server, or host a game on this computer (`--host` does that
at once). Esc opens the menu while playing. The player's name, the latest servers and
what is chosen under Settings are kept in `~/.config/ocean/menu.conf`.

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
The address filled in for new players is `kDefaultServer` in `game/src/Menu.hpp`.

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

`creator` and `barber` show the two places where players change how they look.

The fonts, Berkshire Swash and Overlock, are under the SIL Open Font License; the licences are
beside them in `assets/fonts`.

## Characters

Players and villagers are the same kind of person, in `engine/src/engine/characters`: one
skeleton, one control rig and one set of motions. Each header says how to add to it.

| To add | Where |
|---|---|
| a hair style, hat, coat, colour | a row in `Appearance.cpp`, modelled in `parts/`; the creator and the barber then offer it |
| a motion | a name in `Motions.hpp`, key poses in `Motions.cpp` |
| the clothes of a trade | `Outfits.hpp` |
| a joint | `Skeleton.hpp`, driven in `Rig.cpp` |

Walking and running are worked out from the speed, so feet do not slide; swimming, ladders,
tools and work are clips on top. Hands can be told to hold something in the world, such as
the ship's wheel.

Players choose their look when they first host or join, and later under "Your sailor" in the
menu or at a barber's in a village. It is kept in `menu.conf`, and the server tells the others.

### Using furniture

Look at a piece of furniture and press F to sit, sleep, bathe, play or eat, aboard and in the
houses. F or Space gets up again; V switches between your own eyes and the view from outside.
To make something usable, add a row to `items/Uses.cpp`; its sound goes in
`audio/layers/UseLayer.cpp`. To try one:

    ocean --host --use bathtub            # on deck; sofa:2 for its third place, sofa@150 to turn the view
    ocean --host --use-ashore country-bed # in a house at home

To look at the work:

    ocean --stage walk --stage run        # a motion, moment by moment
    ocean --stage hair                    # everything there is to choose
    ocean --meet fishing --time 8.5       # a villager who is busy with that
    ocean --host --post 0 --third-person  # at a station of the ship; 0 is the helm

### Fishing

Every ship has a rack of rods and a fish chest near the stern; both can be moved like other
furniture. Press F at the rack to take a rod (B for another one), hold the mouse button to cast and
let go. When the bobber goes under, click to strike. Hold to wind the line in, let go before it
snaps, and look away from where the fish runs to tire it. Under way the bobber drags behind, so
fish from the stern: elsewhere the line gets under the hull.

F puts a fish on a stove or campfire, or into a chest; X eats a cooked one. J opens the catch book.
Merchants buy fish and sell better rods and bobbers. Fish, rods and bobbers are the tables in
`engine/src/engine/fishing/` (`FishType.cpp`, `Tackle.cpp`).

    ocean --host --fish tuna --rod admiral   # fishes by itself, at the stern; without --rod it takes one from the rack
    ocean --host --rod all --fish all --show book  # or tackle, bobbers, tackle-shop
    ocean --host --give salmon --use stove
    ocean --camera 11 --watch fish
