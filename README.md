# Fairwinds

## Playing

Every [release](https://github.com/Alli1223/OceanEngine/releases) has the game and the
dedicated server for Windows and Linux. Unpack it and run `fairwinds`. It needs a graphics driver
with Vulkan 1.3, and on Linux glibc 2.38 or newer (such as Ubuntu 24.04).

## Building

The game needs Vulkan 1.3 and a C++23 compiler:

    cmake --preset release && cmake --build --preset release
    build/release/bin/fairwinds

Or `make run`, which builds what has changed and starts the game. Options go in `ARGS`:
`make run ARGS="--host --ship royal-clipper"`.

It starts with a menu: join a server, or host a game on this computer (`--host` does that
at once). Esc opens the menu while playing. The player's name, the latest servers and
what is chosen under Settings are kept in `~/.config/fairwinds/menu.conf`, or on Windows in
`%APPDATA%\Fairwinds\menu.conf`. The game was called Ocean before: whoever has a
folder `ocean` there from that time keeps it, and it is used as before.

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

On Windows the same commands work in the UCRT64 shell of [MSYS2](https://www.msys2.org); the
packages to install are in `.github/workflows/tests.yml`.

## Releasing

Push a version tag. GitHub runs the tests, builds the game for Windows and Linux, and
publishes the release if all of it passes:

    git tag v0.2.0 && git push origin v0.2.0

A tag with a hyphen, such as `v0.2.0-beta1`, makes a pre-release.

## Ships of your own

"Your ships" in the title menu is where you design ships. "Design a new ship" takes you to a quiet
bay with nothing to do but furnish her: choose which ship (the "Royal Clipper, unfurnished" has the most
empty rooms), then press B aboard. Every piece of furniture is there, and free. In the pause menu, "Save
your design" keeps her on this computer under a name, and can empty or furnish the whole ship at once.
You can also save the ship of any game you are in, as she is furnished now.

Bring her to any game, your own or somebody else's: in the pause menu, "Your ships", "Bring her". She
drops anchor near the others and you go aboard; everybody sees her as you furnished her, and can sail her.
Whoever is asked to choose the first ship finds their designs in that list as well.

- Brought ships stay in the world, and are saved with it. Bring the same design again and you go back
  aboard; if you have changed it at home since, she is refitted.
- There is room for six in one game. After that, an empty one of your own, or of somebody who has left,
  makes way for the next.
- What comes with a brought ship can be moved about and put in the store, but not sold.
- The files are in `~/.local/share/fairwinds/ships` (`%APPDATA%\Fairwinds\ships` on Windows), one `.ship`
  for each. They can be copied and given to others.

## Playing with others

The first player in a world has the first ship. Whoever joins later is asked "With whom do you sail?", and sees
each ship from out at sea while choosing:

- **Join somebody's crew**: go aboard their ship. The list says whose she is and who sails on her.
- **Sail your own ship**: one of your designs, one of any type new from the yard, one that you left here the
  last time, or one that lies here and belongs to nobody. She drops anchor near the first ship.
- **Start ashore**: in the town that is your home, if you have one in this world.

"Ships and crews" in the pause menu shows the same list at any time, to change over. H always takes you back to
the ship you sail on, and that is also where you wake up when you run out of breath.

Shipmates have a golden name tag that you see at any distance and through anything; from 60 m on it says how far
away they are. Everybody else has a tag only within 14 m, which also says on whose ship they sail. Ships
of others have their owner's name over them, up to 450 m away.

A town belongs to whoever claimed the island, until they move out; then the next resident takes over. On somebody
else's island, B makes their town your home too: you then build there as they do, and give the villagers their
work. Anybody can bring goods to the yard without living there. "Residents" on the stock board lists who lives
there, how many things they have built, and the worth of what they have given. You have one home, but can live in several towns.

Ships, crews and homes go by the names of the players, and are saved with the world. If two players have the
same name, the second one gets a number behind it. Names are not protected: whoever joins under your name while you are away
has your ship. Gold, the store and the hired crew are shared by everybody on the server.

## Saved worlds

"Host a game" lists the worlds saved on this computer. "Sail on" continues one where it was left:
the ship and where she lies, her furniture, the gold, the chart, the basket and the books. Below the
list a new world can be named and begun. It saves every 30 seconds, and when the host leaves or
closes the game.

The files are in `~/.local/share/fairwinds/worlds` (`%APPDATA%\Fairwinds\worlds` on Windows), one `.sav`
each, the same as a server's `--save-file`: copy one to a server to move the world there.
`fairwinds --saved NAME` hosts one by its name without the menu. `--host` alone saves nothing, unless
`--save-file` is given.

## Running a server

`fairwinds_server` is headless: it runs the simulation and nothing else.

    build/server/bin/fairwinds_server --port 27500 --seed 1234

`fairwinds --headless` (or `--server`) does the same from the full game. To install the
server as a systemd service that starts with the machine, and to update it later:

    server/install.sh

The service is called `ocean-server`, after the earlier name of the game, so that servers keep
their world and settings when they are updated.

| | |
|---|---|
| Settings | `/etc/default/ocean-server`, then `sudo systemctl restart ocean-server` |
| Log | `journalctl -u ocean-server -f` |
| Stop, start | `sudo systemctl stop ocean-server`, `sudo systemctl start ocean-server` |
| The saved world | `/var/lib/ocean-server/world.sav` |
| Uninstall | `sudo systemctl disable --now ocean-server`, then delete the service, the settings, `/usr/local/bin/fairwinds_server` and the saved world (`/var/lib/private/ocean-server`) |

A status page shows the tick rate, players, memory and the machine's load at
`http://<this machine>:8080`. It answers the local network only (`--public` in
`/etc/default/ocean-status` changes that) and reads what the server writes with
`--status-file`. To install or update it:

    server/web/install.sh

With the password from `sudo cat /etc/ocean-status.password` it can also save the world,
restart, stop and start the server, change its settings, save it under a name, load or delete saves, reset the world, begin one with
another seed, put everything back to the defaults and look for updates. The controls answer the local network only, even with `--public`; the connection is
not encrypted. To choose another password (8 characters or more), write it into that file and
`sudo systemctl restart ocean-status`; without one there are no controls. What they may do is
the list in `server/web/ocean_control.py`. "In the game now" has what the host of a game finds in the debugging window: gold, goods for the crew's own islands,
teleporting a player to an island, a ship or another player, time, weather, sea and ships. The running server does those itself
(`--command-file`, `game/session/HostTools.cpp`; `fairwinds_server --help` lists them).

To follow the main branch automatically:

    server/update/install.sh

Every five minutes it looks for a new version, builds and tests it as a separate user,
waits until nobody is playing, installs it and goes back to the old one if it does not
come up. Settings are in `/etc/default/ocean-update`; changes to the systemd units still
need the install scripts.

| | |
|---|---|
| Log | `journalctl -u ocean-update` |
| Update now, players or not | `sudo systemd-run --pty -p EnvironmentFile=-/etc/default/ocean-update -p EnvironmentFile=-/etc/default/ocean-server /usr/local/lib/ocean-update/ocean_update.sh --force` |
| Turn off | `sudo systemctl disable --now ocean-update.timer` |

To let people in from the internet, forward **UDP** port 27500 on the router to this
machine (TCP is not used) and allow it in the firewall if there is one
(`sudo ufw allow 27500/udp`).

Players start the game, choose "Join a server" and enter your address, with `:port` behind
it if it is not 27500. `fairwinds --join your.address` skips the menu.
The address filled in for new players is `kDefaultServer` in `game/src/Menu.hpp`.

Good to know:

- Game and server must be built from versions with the same protocol
  (`kProtocolMagic`). With a different one, the client keeps saying "Connecting to".
- There is room for 16 players. There is no password: whoever knows the address can join.
- While nobody is there, time stands still and the server sleeps; it wakes when somebody joins.
- In a new world the first player to join chooses the ship at the pier; the others see who is
  choosing. If they keep the others waiting for a minute and a half, she stays as she is. With
  `--ship galleon`, `galleon-80s`, `sloop`, `barge`, `junk`, `war-galleon`,
  `great-britain`, `royal-clipper` or `royal-clipper-bare` in the settings nobody is asked.
- The world starts at a harbour town of 50 houses. `--world size=210` makes it a village.
- The world is made from the settings. What the crew has changed is saved: see below.

### The saved world

With `--save-file PATH` the server keeps its world in a file and goes on from there after a
restart. The systemd service does so by itself; a server started by hand only if told to.

- Saved are the gold, the furniture in the store and aboard, the ships (which one was chosen,
  where they are, sails, anchor, lines, leaks), what lies about, treasure maps, deliveries, the
  markets, what the villages think of the crew, the chart, the fishing tackle, the catch book, the
  fish in the chests, the basket and collection book, the weapons, what every player has in their bag (by name) and the clock. Players come back aboard the first ship, and what
  they had in their arms lies where they stood.
- It is saved every 30 seconds (`--save-interval SECONDS`) and when the server is stopped, so a
  crash costs half a minute at most. The old file is only replaced once the new one is
  complete.
- `--time` sets the hour of a new world only, unless the clock is stopped with `--freeze-time`.
- With another `--seed` or other `--world` settings it is another world: the gold, the
  furniture, the weapons and the fishing tackle come along, everything else begins again. The old file stays beside the new one, as
  `world.sav.seed-1234`. To go back, stop the server, rename it to `world.sav` and restore the
  settings.
- A damaged file is kept as `world.sav.damaged` and the world begins again; one from a newer
  version of the server as `world.sav.newer`. If the file is there but cannot be read, the
  server does not start.
- To begin again from nothing, stop the server and delete `world.sav`. To make a backup, copy it.

## What the villages think of the crew

Villages remember who brings them things. Every village has its own opinion, shared by the whole
crew and never lost; the merchant's board shows it as hearts.

| For | Points |
|---|---|
| a delivery on time; one that only friends are given | 10; 20 |
| a delivery that is late | 4 |
| something a villager wished for | 6 |
| goods sold that are not made there | 1 |

A parcel that arrives damaged counts for less.

| From | They are | It brings |
|---|---|---|
| 10 | a known face | 3 % off, and 4 % more for what they bring |
| 30 | a friend | 6 % and 8 %, and special deliveries that pay about twice as much |
| 60 | a dear friend | 9 % and 12 %, and a festival, with another every 40 points |
| 120 | one of the family | 12 % and 16 % |

At a festival the village dances on its square from 17:00 to 23:00, and the first of the crew to
come is given a present of gold. It is held the same evening, or the next if it is late already.
The numbers are in `engine/src/engine/items/Reputation.hpp` and `Reputation.cpp`. To see one at once:

    fairwinds --host --standing 60 --time 19 --freeze-time --camera 8

## Ships

`--ship NAME` chooses the ship to start on; with the fleet, one of every other kind lies at
anchor nearby. The host can change ships in the menu.

| `NAME` | Ship |
|---|---|
| `sloop` | small and quick, one sail |
| `galleon`, `galleon-80s` | the big one, with rooms on three decks, for a full crew |
| `barge` | Dutch barge: as long as the galleon, one sail for a crew of one to three, an iron hull that takes twice the knocks, a wide hold and a home aft |
| `war-galleon` | the galleon with ten cannons, see [Cannons and shots](#cannons-and-shots) |
| `junk` | Chinese junk: three battened sails, a captain's cabin behind a round door, the helm in a pavilion |
| `great-britain` | the SS Great Britain of 1843: an iron ship 98 m long, three times the galleon, with four masts and a funnel. Four decks from end to end: ten staterooms, dining and promenade saloon, library, galley, second class, steerage, baths, engine room and holds, some 500 pieces of furniture |
| `royal-clipper`, `royal-clipper-bare` | Royal Clipper: as long as the SS Great Britain, white with a dark blue band, five masts of square sails and three pools on the sun deck. Inside, an atrium three decks high with a glass pool floor for a ceiling, piano bar, library, observation lounge, eighteen cabins, dining room, a lounge with ports under the water, and galley. Or the same ship with empty rooms, to furnish yourself: see [Ships of your own](#ships-of-your-own) |

**Rowing boats.** Each crew has one on a rope behind their ship; the SS Great Britain carries four in
davits instead. F does all of it:

- in the boat, amidships: take the oars (W / S, A / D). Two can row, and are faster for it
- in the bow: make the rope fast to a ship nearby, cast it off, or have the boat hoisted into free davits.
  Under the davits both are in the list: choose with the mouse wheel
- at the stern of a ship: throw a rope to a loose boat, or cast one off
- at the gap in the rail above a ladder: bring the boat there, then climb down into her. To get back
  aboard, walk against the ladder
- beside a boat in her davits: lower her. She stays on a rope; beside the empty davits, hoist her again
- jump towards a pier to pull yourself up onto it (from the water, swim at one of the ladders on its sides)

**Run aground?** Climb down and stand or swim beside the ship, and hold R: she goes back out to sea, slowly, and
faster with more people at it (`engine/src/engine/boats/Stranding.cpp`).

Row up onto a beach and the boat stays there. A loose boat that nobody has been near for a while returns to
her ship.

Plain rowing boats also lie at the pier of every village, for anybody to borrow: cast one off at her bollard
and jump in. Another takes her place, and one that is left behind somewhere disappears after a while.

**Large harbours.** A harbour town lies on a wide bay: the main pier reaches far out for the largest ships, the side
piers stand well apart for the smaller ones. Warehouses, net lofts and boat sheds line the shore, with cranes, cargo and
nets. Some of these harbours, always the one at home, have a stone quay right round the bay, with steps out of the water and a light
at either end; the others have a beach with landing stages. Laid out in `world/Village.cpp` (`survey`, `quayWall`,
`landings`, `stored`), measures in `world/Quay.hpp`, meshes in `world/meshes/Harbour.cpp`. To look:
`fairwinds --watch place:quay_crane@24,9,60` or `place:pier_gate@230,90,20`.

**The harbour master.** Every town and harbour town has an office on the beach where the pier begins, on the paved way up
to the square. For gold one gets there (F at the counter):

- up to three more rowing boats, and for all of the crew's own: better oars, a coppered bottom, a deeper
  keel, a lantern in the bow, diving helmets, a coat of paint
- for the ship: another steering wheel, the colour of the sails, a pattern on them and its colour, flags, and
  the light of her lanterns
- for the crew's hands: every tool, lantern, instrument, rod and weapon, and half the price back for what nobody wants

The crew shares it, on whichever ship they sail, and what has been bought once can be changed back and forth
for nothing. Prices and choices are tables in `engine/src/engine/boats/Shipyard.cpp`.

A ship is a `BoatType` in `engine/src/engine/boats/types`. One with rooms has a layout header
beside it (`BargeLayout.hpp`): decks, walls, doors, stairs, rails and furniture, from which both
the collision and the meshes are made. A sail with a `boom` swings about its mast; one without
hangs from a yard. To look at one from outside, or from a spot aboard:

    fairwinds --host --ship junk --at-anchor --camera 9 --ship-angle 60
    fairwinds --host --ship barge --at-anchor --aboard 0.3 1.6 -8.4 25   # x y z, and degrees to port

## Food, wood and the manifest

Every ship carries food for the crew and wood for repairs, and sets out half full. Both are kept on shelves
in her stockpile room (on the sloop in a locker on deck), which fill and empty with what there is.
The manifest, a board at the mast near the crew board, lists it with everything else aboard (F). So do the shelves.

- Nailing planks over a hole takes a plank for each of its sizes. Without wood scraps do as well, three times as slowly.
- The crew eats cooked fish first, then from the stores. You can have a bite as well, at the manifest.
- Merchants sell both, on top of their list of goods. Crates of fruit, vegetables or cheese, cooked food, timber and planks can go into the stores too:
  carry them to the shelves (F), or send them there from the hold on the manifest.

How much a ship holds is `stockpile` in her `BoatType`; lots and prices are in `engine/src/engine/items/Stores.cpp`.
To look: `--show manifest`, `manifest-board` or `stores`, with `--ship`.

## Hired hands

Every harbour town has a job board on the square, opposite the merchant (F). Four people look for a
ship there, others every day; one pays once to hire them, and lets them go at the same board. A
ship has room for up to eight, and they are kept with the saved world.

The crew board aboard shows who does what (F). A word with somebody face to face does the same.

| Task | What they do |
|---|---|
| Time off | wander about the ship, sit down with the others, sleep at night |
| Navigate | sail to the next mark on the chart, round islands and shoals, and anchor there, on the side of the island that is marked. To a port they go alongside: click its anchor on the chart |
| Sails | set the sails when the ship is free, trim them, furl them at anchor |
| Fish and cook | catch fish into the fish chest, cook what is in there, and fill the ice box, from which the crew eats before it touches the stores |
| Lookout | climb to the crow's nest and call out islands, ships, whales and storms |
| Carpenter | nail planks over holes, man the pump or bail. In an emergency whoever has time off helps |
| Gunner | load the cannons of a war galleon and fire a broadside where you look (K) |
| Shore party | come ashore with you, gather, help to dig, and carry chests and goods aboard |
| Trader's mate | in harbour: bring aboard what you have bought, and sell what fetches a good price there |

**Orders from the helm.** With a hand on Sails or Navigate, W and S at the helm call for more sail or less, in
quarters. The crew walks to the masts and sets them to that, and keeps them trimmed there.

There are eight characters, from the sunny one to the rascal. Each is good at other things, talks
differently and gets into trouble more or less often: more when hungry or unhappy. Tell them off, and
if that does not help there is the plank. It is only for those who have been told off or caught, and only out at sea.
Whoever walked it washes up on the nearest beach, sorry or furious, and can be taken back there. Left
alone, they turn up at the job boards, where the angry ones make new hands dearer.

- They get better at what they do: up to five stars for each task.
- Some are friends and some can't stand each other, which everybody's mood shows. They chat, quarrel and sulk.
- Each has a bunk with a few things of their own; on the SS Great Britain, which has the room, a cabin.
- They get tired. Worn out, or with nothing to eat for long, they go there and don't work until that is better.
  Only whoever fishes and cooks goes on, and a leak gets everybody up. A navigator takes in the sails first.
- From a quarter past five to seven they have dinner together at the table below. Whoever steers stays at
  the wheel and is brought a plate.
- In the evening somebody plays the concertina and the others dance.
- Now and then somebody has a wish: another kind of island, their family's village, whales, a treasure.
- A share of the gold you earn is theirs. Pay it out at the crew board, where you also choose what they wear.
- A crew of three or more that is unhappy for long takes the ship and sails to the nearest village. Pay
  them, praise them and feed them to get her back.

Characters, tasks and prices are tables in `engine/src/engine/crew/Crew.cpp`, what they say is in
`CrewTalk.cpp` and what they do in `CrewMind.cpp`, `CrewWork.cpp` and `CrewLife.cpp`, on the server. To try it out:

    fairwinds --host --ship galleon --hire navigate,sails,galley,lookout,relax
    fairwinds --host --ship galleon --at-anchor --hire trouble,plank
    fairwinds --host --ship war-galleon --at-anchor --hire gunner,gunner,carpenter
    fairwinds --host --ship galleon --at-anchor --time 19.3 --hire relax,relax,relax
    fairwinds --host --ship galleon --at-anchor --hire sails,relax,mutiny

## Life of the sea

Humpback whales and dolphins live in the deep water between the islands, orcas near the snowy
ones. They follow from the world and the clock, so everybody sees the same and nothing is sent.

- Whales breathe a few times in a row and go down again; humpbacks show their tails as they do.
  Now and then one leaps. They stay below while a ship is above them. Calling out (the lookout)
  when they are up tells the crew: "There she blows!"
- Dolphins travel in groups, and now and then some ride the bow wave of a ship under way by day.
- Around tropical islands there are turtles, which come up for air and crawl up the beaches at
  night, and manta rays.
- Under water one hears the whales sing.
- `SeaLife.cpp` has a row for every kind of the open sea; those that keep to an island are in its
  `wildlife`. `--watch whales`, `orcas` or `pod` shows the nearest; `whales@20,3,-100` from 20 m
  away, 3 m up and 100 degrees round from ahead.

## Diving

Left Ctrl dives. Under water one swims where one looks, Space goes up and Left Ctrl down. A breath
lasts 45 seconds; the harbour master sells diving helmets for the crew, with which it lasts 150.
Whoever has none left is carried up, and pulled out by the crew if that takes too long. What they
carried floats.

- Around more than half of the islands lies a wreck. Those in shallower water still show the top
  of the mast. The chest is under what is left of the deck.
- Hollow rocks stand off about half of the islands. The way in is under water, on the side of the
  open sea; inside there is air, and a chest by the light of crystals.
- Some treasure maps lead there: the X is out in the water. A chest that has been brought up is
  gone for good, for everybody, and the saved world knows it.
- Near the start there is always one of each. `--dive wreck` and `--dive cave` swim in by
  themselves; with `:helmet` the crew has helmets. `--watch place:wreck@13,5,70` shows it.
- The places follow from the world alone (`Undersea.cpp`; meshes in `Sunken.cpp`). Trading ships
  sail round the rocks. The view from below is in `composite.frag`.

## Trading ships

The islanders have ships of their own, which carry goods from village to village. They unload,
take on what is made there, sail to another island and wait at anchor outside when there is no
free place at a pier. A pier where the crew's own ship lies is not free either. Villages have
one pier, larger ones and towns two, harbour towns three, where the bay is wide enough.

- The spyglass shows where a trader is bound and what she carries. One can climb aboard and
  sail along; H leads back to one's own ship.
- `--traders N` sets how many there are around the crew: 0 to 12, 6 unless told otherwise.
  They are not saved: after a restart others are about.
- Any type of ship can take part. `BoatType::trade` says how common she is among them (0 =
  never) and `BoatType::cargo` where the goods stand on deck.
- How they behave is in `engine/src/engine/traffic`, what their crews are seen doing in
  `items/CrewView.cpp`. To look at one: `fairwinds --host --watch trader-at-pier` (or `trader`,
  `trader-at-sea`, `trader-waiting`).

## An island of your own

Islands where nobody lives can be claimed: stand on one, press B, choose a place and click. For gold the
crew gets a main building (a small land office to begin with), a stockyard next to it and a stock board, with a little timber and stone.

- **Materials.** The axe (0) fells trees and the pickaxe (-) breaks up rocks, on any island; hold the button.
  Carry what falls to the ship and press X to stow it. Trees and rocks grow back after two and a half days.
  At home, "Unload the ship" on the stock board brings all goods ashore, or carry them to the yard yourself (F).
- **Wagons.** One lies in the ship's store. Take it by the handle (F), and it goes before you: F loads what lies
  about, up to what it holds, and unloads it at the stockyard; aboard, X puts the load into the store; a merchant
  buys all of it at once. The book on the table in the main building has more to order: a hand barrow, a freight
  wagon on four wheels, a lantern wagon, a festival wagon with a canopy. A wagon is a row in `wagonTypes()`
  (`engine/src/engine/items/ItemType.cpp`): its mesh, its load and its lamps follow from it. It turns about its wheels, and who holds the handle walks round.
- **The main building** can be made larger (small, medium, large) or given another style (logs, stone, whitewash,
  paper and tiles), from the same book. Its rooms are nearly empty, to be furnished. Furniture stays where it is
  in another style, and goes to the yard for another size. Styles: `engine/src/engine/world/houses/Offices.cpp`.
- **Ready-made harbours** come first in the Harbour group of the plans: from a fishing jetty for sloops to a grand
  harbour with room for two ships as long as the Great Britain and four galleons. They turn to the sea by themselves and dig it deep enough, and once they stand every section, crane
  and lamp can be moved or taken down by itself. A plan is a list of pieces: `engine/src/engine/homestead/HarbourPlan.cpp`.
- **The plans** on the table in the main building (F) open creator mode: the view flies over the island (WASD,
  Space / Ctrl, hold the right button to look), and one can build, move, take down, clear trees and shape the
  land. Raise, lower, level and smooth work under the sea as well, so a harbour can be dug.
- **Houses, room by room.** Every home has a main room, a bedroom and a washroom. Press B in or beside one to furnish it:
  the roof and whatever is above that floor are taken away, and one looks down into the rooms. The panel
  has a button for each floor. Beds come first in the list, as villagers need them. "Rooms" adds a wing with a bedroom and a washroom on either side, and up
  to three floors. Which houses can have them, and how a plan becomes a house: `engine/src/engine/world/HousePlan.cpp`.
- **Building together.** One sees what the others are about to put down, in their hands, with their name over it.
- **Search.** Long lists (the plans, furniture, recipes, trade, stock) have a search field at the top.
- **Height.** The decks of piers and quays stand 1.9 m above the sea (`kPierDeck` in `engine/src/engine/world/Quay.hpp`), out of
  reach of nearly all waves on a calm day; storms break over them. A pier that begins low on the beach gets steps.
  In fair weather the sea is calm near the land and grows the further out one sails (`offing()` in `SeaSurface.cpp`
  and `surf.glsl`).
- **A berth** is a place for a ship beside a pier. There are three sizes: small (a sloop) takes four sections in a row over two metres
  of water, medium (galleon, junk, barge) six over five metres, and large (Royal Clipper, Great Britain) ten, with open
  water beyond the end. While you build in the harbour or dig, a hull on the water shows each of them, and a card how many
  ships can lie there at the same time, and what the piece in your hands would change. The rules are in
  `engine/src/engine/homestead/Berths.cpp`.
- **Trading ships** call where there is a medium or large berth and business. The stock board says for every kind of goods
  whether they leave it, buy what is over a number, or bring some until there are enough. Their people carry
  it between the ship and the yard, crate by crate, and the gold follows each crate.
- **Farming.** Fields are in the plans under Farm, and join on to each other. F on an empty one opens the seeds;
  the watering can (=) is filled at a rain barrel, a well or a pond, and waters the field in front (hold the
  button). Crops grow while the soil is wet and wait when it is dry; when it rains nobody has to water anything. F harvests what is
  ripe, into crates to carry, or straight into the yard if a hand cart stands within 25 metres.
  Tea and fire peppers bear again. The crops are a table too: `engine/src/engine/homestead/Crop.cpp`.
- Nurseries, vegetable patches and beehives fill the yard slowly by themselves.
- **Crafting and cooking.** A stove, a millstone, an anvil, a loom (they come with the houses) or a saw bench (in the
  plans under Workshops): F there opens what can be made. What it takes comes out of the yard, and what is made goes
  into it: wheat to flour, flour to bread and pies, vegetables to stew, timber to planks, planks to furniture, iron to
  tools, wool to sailcloth. Order one, several, or as many as there can be. It goes on for as long as somebody works
  there. Made things are worth more than what went in; a meal can be carried along and eaten (Z), by everybody near.
  A recipe is a row in `engine/src/engine/homestead/Recipe.cpp`.
- **Animals.** A hen run or a paddock (in the plans under Farm); at its trough, F shows who lives there, and buys,
  sells and feeds. Hens lay eggs into the nests, goats and cows give milk, sheep are shorn. They want wheat, vegetables
  or what else the yard has every twenty minutes, and give more to somebody they are fond of: stroke them (F). Two
  that are happy have a young one if there is room. A herder does all of this by day. Eggs and milk make omelettes,
  pancakes and cheese. An animal is a row in `livestock()` (`engine/src/engine/homestead/Livestock.cpp`), and where
  each of them walks follows from the time, so nothing is sent for it.
- **Villagers** come over the sea when a house has a free bed, one after the other, five in a camp and up to twenty-four in a port. They sleep at
  night, eat from the yard (rather a meal than raw carrots) and work by day: farmer, woodcutter, quarry worker, fisher,
  porter, cook, crafter, herder. F on one of them is a word with them and another trade; the stock board lists all of them, and
  the orders at every workshop. With food, a bed and a pretty village they are happier, and quicker. A farmer pays for
  the seed when sowing again. Who they are is in `engine/src/engine/homestead/Settler.cpp`, what they do next in
  `HomesteadPeople.cpp`: the server plans one errand after the other, and everybody works out from the errand and the
  time where they are.

- **The town** grows from a camp to a hamlet, a village, a harbour town and a port. The stock board has a page for it: what
  the next stage asks for (people, a good mood, food, goods made there, a building or two), what the villagers wish for,
  and a button to hold the feast that makes it larger. Useful buildings wait for their stage; homes, paths, flowers,
  lamps and furniture never do, and "Plans: everything" opens all of it at any time. Nothing is lost by being away.
  Stages, wishes, people and prices: `engine/src/engine/homestead/Town.cpp`.
- **What the buildings do.** A tavern has a job board with practised hands, and a round for everybody brings a rumour of
  treasure once a day. A shipyard sells what a harbour master does and mends ships at the pier. In a school's town
  everybody works quicker. A lighthouse brings more trading ships. Market stalls and a museum earn gold every morning.
- **People with a story** come once something draws them there, and ask for something out of the yard (F on them).
  Who gets it gives something back: a skill, or a plan that nobody else has.
- **Fame.** Traders pay more for what an island has sold most of. Goods one island sells and another asks for
  are taken across every morning.
- **Rare plans** are found with treasure, or given by villages that trust the crew.
- **Great works** (a great lighthouse, a cathedral) are put down for a little gold and built in three steps with what
  anybody brings into the yard: "Give what there is" on the town's page.
- **Paths**: stepping stones, paving, gravel, planks, each as a sparse one with grass between and as one that covers the
  ground. Hold the button and draw: every piece goes on from the end of the last and lies as the ground does.
- **Quays** of stone or wood are blocks of four by four metres from the sea bed up to the height of the piers. They join on
  to each other and to piers on all sides, and the beach is cut and filled to meet them. Bollards and ladders come by
  themselves; there are steps down to the water. Trading ships still want a pier with a berth, which can start on a quay.

The crew can have three islands. They are saved with the world. Whoever claims one has founded a town, and the others can make it their home and build there too: see [Playing with others](#playing-with-others).

What can be built is a table: one row in `engine/src/engine/homestead/Buildable.cpp` gives something its name,
cost, footing and a function that puts it down, and creator mode, the rules, saves and drawing follow. Every
house in `houseTypes()` and every piece of floor furniture that is for sale gets its row by itself. Pictures:
`--host --show land` (also `land-plans`, `land-brush`, `land-stock`, `land-rules`, `land-pier`, `land-farm`, `land-sow`, `land-water`, `land-village`, `land-villagers`, `land-villager`, `land-craft`, `land-workshops`, `land-sawing`, `land-hens`, `land-paddock`, `land-animals`, `land-pets`, `land-food`, `land-town`, `land-paths`, `land-quay`, `land-house`, `land-house-rooms`, `land-house-tall`, `land-house-outside`, `land-built-cathedral@2` and others).

### Cats and dogs

Merchants sell three cats and three dogs. F strokes one, calls it to come along or tells it to stay, or takes it up in
your arms. A pet that comes along follows ashore, over fences and aboard; crews with one aboard are more cheerful, and a
dog leads to buried treasure within thirty metres of it if you are looking for some. They are rows in `petTypes()`
(`engine/src/engine/items/Pet.cpp`).

## What one carries

Everybody begins with a shovel, a map case, a hammer and a bucket. The rest is bought, found or made.

- **The belt** is the row at the bottom: ten places, for the keys 1 to 0. The same key again puts a thing away, and the
  mouse wheel goes from one to the next. X drops what is in hand.
- **The bag** (I) has twenty more. Drag things from place to place, or out of it to drop them; they lie where they
  fall until somebody picks them up (F). Aboard, they also go into the ship's store.
- **Buying and selling.** The harbour master and the main building of an island of your own ("Tools and things" in the
  book) have all of it, and take it back for half the price. Merchants have the basics.
- **Lanterns** light the way while they are held out, and where they are put down: a candle lantern, a ship's lantern, a
  paper lantern, a bullseye that throws its light far ahead, a glow jar that also works under water, and a storm
  lantern. Hold the left button to lift one higher. They are rows in `engine/src/engine/items/Lantern.cpp`.

What can be carried is an `ItemType` with a `gear` (`engine/src/engine/items/ItemType.cpp`), the pack itself is in
`Pack.hpp`, and its rules are in `AdventurePack.cpp`. Pictures: `--show bag`, `belt`, `harbour-tools`, `trade-tools`, `land-tools`.

## Music and gestures

Merchants and harbour masters sell a concertina, a fiddle, a tin whistle and a hand drum. With one in your hands, click to play and click again
to stop; T chooses the tune. Whoever starts within 13 metres of somebody who plays joins in on their own part, in time, and
another tune takes the whole band along. With empty hands, T opens a ring of gestures: wave, point, cheer, clap, bow,
laugh, dance, a hornpipe, think, sit down.

People nearby clap, sway and dance, and wave back. Villagers on their way stop to listen, and toss a coin now and then: 60
gold a day in one village, twice that at a festival. A crew with music aboard is more cheerful and dawdles less, dogs howl
along, animals grow fond of it, and villagers of your own like it. Build them a bandstand (in the plans under Garden), and
in the evening they play and dance there.

The server only says who does what since when; everybody works out from the clock where in the tune that is. Tables are in
`engine/src/engine/items/Music.cpp` (tunes, instruments, gestures), notes in `engine/src/engine/audio/Scores.cpp`, and what
an instrument sounds like in `engine/src/engine/audio/sounds/Shanties.cpp`. Pictures: `--show gestures`, `tunes`, `busking`,
`land-dance` or `emote0` to `emote9` with `--host`, and `--muster band` or `--muster gestures:SECONDS:DEGREES` without.

## The interface

What players see is drawn by the engine's own interface, in `engine/src/engine/ui`: `Ui`
(buttons, sliders, text, scrolling, by mouse or keys), `Canvas` (shapes and text) and
`shaders/ui.frag` (wood, paper, brass and rope). The game's boards, sheets and buttons are in
`game/src/Widgets.hpp`. Dear ImGui is only for the debugging windows (F1); the host finds buttons there that fill the yard of
an island with timber, stone, iron and every other good. Another takes you straight back to your island.

`fairwinds --show PAGE` opens one screen at once: `title`, `worlds`, `join`, `connecting`, `pause`,
`settings`, `trade`, `deliveries`, `shop`, `store`, `chart`, `ship` (the choice of a ship), `ships` (your own), `shipyard` or `shipyard-store` (designing one).

`crew`, `crew-talk` and `jobs` show the hired hands' screens; `creator` and `barber` the two places where players change how they look.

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

Where several things can be done with F in one place, such as a chest at a merchant's feet, a list shows them
all: the mouse wheel chooses, F does it. To see it: `fairwinds --host --show options`.

Look at a piece of furniture and press F to sit, sleep, bathe, play or eat, aboard and in the
houses. F or Space gets up again; V switches between your own eyes and the view from outside.
To make something usable, add a row to `items/Uses.cpp`; its sound goes in
`audio/layers/UseLayer.cpp`. To try one:

    fairwinds --host --use bathtub            # on deck; sofa:2 for its third place, sofa@150 to turn the view
    fairwinds --host --use-ashore country-bed # in a house at home

To look at the work:

    fairwinds --stage walk --stage run        # a motion, moment by moment
    fairwinds --stage hair                    # everything there is to choose
    fairwinds --meet fishing --time 8.5       # a villager who is busy with that
    fairwinds --host --post 0 --third-person  # at a station of the ship; 0 is the helm

### Fishing

Every ship has a rack of rods near the stern, and a fish chest in the galley beside the ice box (on the
sloop, which has none, on deck); all of them can be moved like other furniture. Press F at the rack to take a rod (B for another one), or carry your own, hold the mouse button to cast and
let go. When the bobber goes under, click to strike. Hold to wind the line in, let go before it
snaps, and look away from where the fish runs to tire it. Under way the bobber drags behind, so
fish from the stern: elsewhere the line gets under the hull.

F puts a fish on a stove or campfire, or into a chest; X eats a cooked one. J opens the collection book, with a page for fish.
Merchants buy fish and sell better rods and bobbers. Fish, rods and bobbers are the tables in
`engine/src/engine/fishing/` (`FishType.cpp`, `Tackle.cpp`).

    fairwinds --host --fish tuna --rod admiral   # fishes by itself, at the stern; without --rod it takes one from the rack
    fairwinds --host --rod all --fish all --show book  # the page of fish; or tackle, bobbers, tackle-shop
    fairwinds --host --give salmon --use stove
    fairwinds --camera 11 --watch fish

### Kinds of islands

There are five: tropical, temperate, volcanic, snowy and cherry blossom. Each has its own plants,
animals, houses, things to gather and goods to trade.

- **Volcanic**: a crater with a lake of lava, and streams of it that run down to the sea. Lava is hot
  underfoot: it makes one hop, but does no harm. Every few minutes the mountain rumbles and throws
  glowing rocks (`world/Volcano.hpp`: they follow from the island and the time, so everybody sees the
  same). There are hot springs to bathe in.
- **Snowy**: snow instead of rain, ice floes one can stand on, penguins, seals, and northern lights
  on clear nights.
- **Cherry blossom**: terraced hills under cherry trees, tall cedars and groves of bamboo, petals on the
  wind, a koi pond with an arched bridge, a pagoda and a gate by the sea. About two in three have rice
  paddies, with cranes in them. People live behind paper screens that glow at night, under tiled roofs,
  and sleep on futons around a sunken hearth; paper lanterns hang over the square.

An island type is a table in `engine/src/engine/world/islands/`, listed in `world/IslandType.cpp`.
A world saved before there were the last three goes on without them; begin a new one to see them.

    fairwinds --host --world home=volcanic    # or snowy, cherry, tropical, temperate
    fairwinds --host --world home=cherry --watch place:koi_pond    # or place:pagoda@24,9,25 : away, up, degrees
    fairwinds --host --world home=cherry --watch place:rice_paddy@20,9,30
    fairwinds --host --world home=cherry --world houses-min=20 --house ryokan 7 4 15 205 -4    # x y z degrees tilt
    fairwinds --host --world home=volcanic --use-ashore hot-spring --third-person
    fairwinds --host --world home=volcanic --clock 36 --watch place:smoke_of_a_volcano@160,45,200    # it erupts

### Gathering, and the collection book

Things to gather lie about on every island, and each kind of island has its own: honeycombs,
mushrooms, berries, apples, hazelnuts, lavender, four-leaf clovers and amber on temperate ones;
coconuts, mangoes, pineapples, bananas, hibiscus, orchids, conches and pearls on tropical ones;
obsidian, pumice, sulphur, fire opals, ash lilies and dragon fruit on volcanic ones; cloudberries,
lingonberries, snowdrops, pine cones, ice crystals and lost mittens on snowy ones; cherry blossom, tea
leaves, plums, bamboo shoots, persimmons and jade under the cherry trees; scallops on any beach. They glint now and then. F gathers one; it has grown again two days later (24 minutes).

What the crew finds goes into a basket they share, and into their collection book (J). A full page
earns 300 or 400 gold. Some of it can be eaten from the basket, which makes one as strong as a cooked fish
does. Merchants buy it on their page "Your finds", and pay 1.8 times as much for what does not grow
on their island.

Beehives stand at the edge of the woods. By day one can snatch a honeycomb and run: the bees keep
after the thief for 14 seconds, or until they are in the water. At night and in the rain the bees
stay in, and there is time for three.

The finds are a table, `engine/src/engine/foraging/FindType.cpp`, with a mesh each in
`world/meshes/Finds.cpp` and a drawing in `game/src/BookPanel.cpp`. Where they lie follows from the
world, so only what has been picked is sent.

    fairwinds --host --world home=temperate --gather honeycomb  # goes to one and takes it
    fairwinds --host --finds --show basket    # or book-temperate, book-tropical, book-volcanic, book-snowy, book-cherry, and finds at the merchant's

## Bug catching and rock pools

Most temperate islands have rock pools on their beaches: basins of rock with anemones, weed and small
animals in clear water, which glow at night. One can wade in them. Bugs live on every island, some only by day or
only at night.

Slow creatures are picked up with F. Quick ones need the net: key 9, then click to swing it. Walk up
to them; running, or a swing that misses, scares them off for seven seconds. The catch goes into
the basket and onto two pages of the collection book, worth 600 gold each.

The creatures are finds like any other (`FindType::habit`, `hours`, `net`, `lives`), with meshes in
`world/meshes/Creatures.cpp`. `findNow()` says where one is at any moment; only those that have been
startled are sent. The shape of a pool is in `world/RockPool.hpp`, its water in `shaders/pool.frag` and
`shadePool` in `shaders/composite.frag`.

    fairwinds --host --world home=temperate --watch place:rock_pool@2.6,1.8,30 --time 22
    fairwinds --host --world home=temperate --gather octopus   # goes there with the net
    fairwinds --host --finds --show book-pools                 # or book-bugs

## Cannons and shots

The war galleon (`--ship war-galleon`, and one of the ships in the fleet) carries five guns a
side, and comes with them loaded. Take one with F. A click fires it; then hold the button to load
it again, which takes one person seven seconds. A and D train it, W and S raise and lower the
muzzle, and the prompt says how far it carries the way she lies now. A hit holes the other ship:
two sizes near the waterline, one above it, one less in an iron hull like the barge's, and nothing
worse than splinters in the rigging. With damage switched off, shots do no harm, and nothing ever
holes the ships of the islanders. There is no end to powder and shot.

| To add | Where |
|---|---|
| guns to a ship | `addCannon()` in her type, and gun ports in her mesh (see `types/WarGalleon.cpp`) |
| another kind of shot | a name in `ShotKind` and a row in `combat/Shots.cpp`: speed, drop, damage, smoke, sound |

The server decides what a shot hits. Clients are only told how it began and where it ended, and
draw and sound everything else from that (`combat/ShotView.cpp`, `audio/layers/ShotLayer.cpp`).

    fairwinds --ship war-galleon --at-anchor --post 13          # at a gun, firing and loading
    fairwinds --ship war-galleon --at-anchor --camera 9 --salvo 0.5  # a broadside half a second old

### Hand weapons

Weapons are carried like everything else, on the belt or in the bag; Q and R change between them. The left button strikes or
fires, or draws a bow while it is held. The right one aims, or holds a blade up against blows. Guns
load by themselves afterwards, as long as there is ammunition. Nobody gets hurt: whoever is hit is
sent flying, and a parried blow hardly moves them. Villagers and the islanders' ships take no notice.

A new crew has a cutlass, in the ship's store. The weaponsmith by the square of every village sells the others (rapier,
greatsword, pistol, musket, blunderbuss, short bow, longbow), two or three upgrades for each, and
ammunition. Weapons go into the bag of whoever buys them; upgrades and ammunition are the whole crew's. All of it is saved with the world. Most
villages have two targets near the square, with up to ten points for a shot.

| To add | Where |
|---|---|
| a weapon | a row in `weapons()` in `combat/Weapons.cpp`, and a mesh for it in `world/meshes/Weapons.cpp` |
| an upgrade | a row in `upgrades()`: what it multiplies, and which kind of weapon it fits |
| ammunition | a name in `Ammo` and a row in `ammoType()`; what flies is a row in `combat/Shots.cpp` |
| another way to hold one | a name in `WeaponHold` and a row in `holdStyle()`, with motions from `characters/Motions.cpp` |

The shop, the chest, the save file, the hands, the display and the sounds follow from these rows.
Your own shots are predicted, so they go off at once whatever the connection; the server decides what
they hit.

    fairwinds --host --weapon musket:aim      # everything in the chest and this one in hand; also :fire and :load
    fairwinds --host --muster aim             # one person with each weapon, side by side: rest, aim, fire or load
    fairwinds --host --muster load:0.5:90     # half way through it, seen from the side
    fairwinds --host --show range --weapon longbow:fire  # practises by itself at the targets
    fairwinds --host --show weapons           # the weaponsmith's; or weapon-upgrades, weapon-ammunition
