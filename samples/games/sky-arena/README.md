# ✈️ Haylen Aces

Haylen Aces is a game of planes for many players, written in Lua on top of Haylen. The planes are seen from straight above, over a sea of islands, air bases and clouds. A pilot shoots, brings others down, gathers the stars that fall and climbs in rank. The game plays over the network with the three models of the [multiplayer guide](../../../docs/network/multiplayer.md), each one in the kind of match that it suits, so the sample shows whole models in a game that works. Every mode also plays against bots, without a network.

| Mode | How it plays | Model | Who runs the match | How the players meet |
| --- | --- | --- | --- | --- |
| Fly now | An open sky of up to 48 pilots who come and go. Bots fill it up to 32 planes. | [Prediction](../../../docs/network/multiplayer.md#prediction-with-a-server) | The dedicated server. | The server itself. |
| Duel | Two planes in a storm that closes in. The first one to win three rounds wins the match. | [Rollback](../../../docs/network/multiplayer.md#rollback) | Both players, each one all of it. | Anybody who looks for a pilot, or an invite code. |
| With friends | Up to eight pilots gather stars for three minutes. Bots fill the sky up to six planes. | [Replicated state](../../../docs/network/multiplayer.md#replicated-state) | The player who hosts. | Anybody who looks for pilots, or an invite code. |

The rules, the bots and the drawing are the same code in every mode. Only the file of the model changes. A desktop, a phone and a page play in one match, because pages reach the server over WebSocket, native apps over UDP, and the server joins both in the same lobbies and in the same arena.

## Running it

The commands run from the root of the repository. Start the server in one terminal and one app for each player in others:

```sh
haylen app run samples/games/sky-arena --target server
haylen app run samples/games/sky-arena -- --server 127.0.0.1
haylen app run samples/games/sky-arena --target web --open -- --server 127.0.0.1
```

| Where | Command |
| --- | --- |
| Desktop player with hot reload | `haylen app run samples/games/sky-arena` |
| macOS app | `haylen app run samples/games/sky-arena --target macos` |
| iPhone and iPad simulator | `haylen app run samples/games/sky-arena --target ios-simulator` |
| Apple TV simulator | `haylen app run samples/games/sky-arena --target tvos-simulator` |
| Android device or emulator | `haylen app run samples/games/sky-arena --target android --device <serial>` |
| Browser | `haylen app run samples/games/sky-arena --target web` |
| Dedicated server | `haylen app run samples/games/sky-arena --target server` |

The option `--with-server` builds the server too, starts it first and ends it with the game, which plays with it at once, whatever address the settings hold:

```sh
haylen app run samples/games/sky-arena --target web --open --with-server -- --mode arena --play enter
```

The settings of the game hold the address of the server, which is empty until the player names one, so a page of a site or an app of a store never looks for a server that is not there. Without an address, `Fly now` flies against bots, and the screens of a duel and of a match with friends say that they need a server before anybody presses a button. The address `127.0.0.1` is right for apps on the machine of the server. Another device takes the address of that machine in the local network, such as `192.168.1.20`. When no server answers there, the game says so and offers the same sky with bots.

A match against bots stands still while the app is not active, such as under a call or the app switcher. An online match flies on, because the other players do. A player of the arena whose connection drops keeps the plane and its stars for a minute, while a bot flies on, and comes back to it as soon as the network is back, in the page of a browser too.

The button "Find other pilots" joins a public lobby with a free place, or hosts one that the next player finds. The two pilots of a duel tell the lobby that they fly, and the host then locks it. A pilot who came and never took off within ten seconds loses the place, so another one can come. Players with another version of the game never meet, and an invite code of theirs says which side to update.

To play a duel or a match with friends, one player opens the mode and invites, which shows a code. The other one opens a mode, types the code and joins. The lobby knows its mode, so a code works from both screens.

### Start a match from the command line

The launch arguments open a match without the menus, which helps to try a change with two players at once. `--mode` takes `arena`, `duel` or `squad`, and `--play` takes `practice`, `quick`, `host`, `join` or `enter`. A join also takes `--code`, and `--server` gives the address of the server for this run alone, with its first port after a colon when it is not `7400`.

```sh
haylen app run samples/games/sky-arena -- --mode duel --play host --server 127.0.0.1
haylen app run samples/games/sky-arena -- --mode duel --play join --code K7QX2M --server 127.0.0.1
haylen app run samples/games/sky-arena -- --mode arena --play enter --server 192.168.1.20
```

With `--check <seconds>` the match plays by itself: a bot flies the plane, the app writes what it saw to the log and it quits after those seconds. With `--network` and `wifi`, `mobile` or `poor` the player who joins simulates such a network, and with `--leave <seconds>` the player who hosts goes back to the menu after those seconds, as a pilot does who leaves its friends. The script `tools/check-matches.py` starts a server and any number of devices this way, on one machine or on several, and compares what they saw.

### Permission for the local network

Apple systems ask the person before an app reaches the local network, and `haylen.json` holds the sentence that they show. From Android 17 on, an app that targets API level 37 needs a permission that a plugin asks for, as the [networking guide](../../../docs/network/networking.md) explains. This sample has no plugin, so on such a phone it plays with a server on the internet, which needs no permission on any system.

## Running your own server

The same package is the game and its server. The file `source/main.lua` opens `scenes/server.lua` when `haylen.launchReason()` is `server`, and the menu otherwise. The server keeps the lobbies of the matches between friends and plays the arena, on four ports in a row, from `7400` or from the port that the launch argument `--port` names:

| Port | Protocol | Who comes |
| --- | --- | --- |
| `7400` | TCP | Pages that meet in a lobby. |
| `7401` | UDP | Native apps that meet in a lobby. It also tells the players their addresses, so two of them can connect directly. |
| `7402` | TCP | Pages in the arena. |
| `7403` | UDP | Native apps in the arena. |

The arena runs 60 steps in each second, which is the tick rate of a server by default. A Linux machine builds the container image of a release, as the [guide of the dedicated server](../../../docs/network/dedicated-server.md#building-and-publishing-the-server) describes:

```sh
haylen app package samples/games/sky-arena --target server --format container
docker run --publish 7400:7400 --publish 7401:7401/udp --publish 7402:7402 --publish 7403:7403/udp aces-server:1.0.0
```

A page from an `https://` address connects only to a `wss://` address. Put a proxy with a certificate in front of the two TCP ports, with the path `/lobby` for the port `7400` and `/arena` for the port `7402`, and give the players a whole address, such as `wss://play.example.com`. Behind a proxy every page has one address, so raise `maxAddressFailedJoinsPerMinute` of `net.newLobbyServer` in `source/scenes/server.lua`, or a few wrong codes keep everyone out for a minute.

## How each model is used

- **The arena predicts.** The own plane runs the rules ahead of the server, so it turns and fires at once, and every state of the server corrects it. The others show as far in the past as the network needs, about a tenth of a second on a usual line. With its commands, a player tells which step it sees, and the server looks back to that step when a shot meets a plane, for at most 45 steps. So a shot that hits on the screen hits on the server, also with a slow network.
- **The arena sends what is near.** Each player receives the planes, the loot and the balloons within 2100 units of its own plane, a little more than its screen shows. The ranking and the place of the leader reach everyone.
- **A squad replicates.** The host decides what gets hit, who falls and who gathers what. Each player writes the place of its own plane, through fields whose writer is their owner, so it flies without a wait. Friends trust each other with that, and strangers meet in the arena. A host who leaves hands the lobby to a friend who flies already, with `lobby:transferOwnership`. The new owner opens the next sky and the others join it, so the friends fly on. The match ends for everybody only when the connection of the host drops, since the lobby keeps the place of a player who may come back.
- **A duel rolls back.** Both sides run the whole sky from the commands of both, guess the ones that are late and play the last steps again when a guess was wrong. They compare a hash of the state every second, and the match ends when they differ.
- **No message carries a shot.** A plane counts its shots, and each screen draws them from the picture of the plane as the count grows. So every model shares the same drawing, and a busy sky takes few bytes.

A message that does not follow the format disconnects its sender. A server or a host also drops a player who connects and does not tell who it is within ten seconds.

## Controls

| Action | Keyboard and mouse | Gamepad | Touch | TV remote |
| --- | --- | --- | --- | --- |
| Turn | WASD, the arrow keys, or the mouse, which the plane follows | Left stick or directional pad | Floating stick on the left | Directional pad or swipe |
| Fire | Space or left click | South button or right trigger | Large button | Select |
| Boost | Left Shift or right click | West button or left trigger | Small button | Play and pause |
| Leave | Escape | Start | Button at the top left | Back |

A plane always flies on. The direction that a player holds is where the nose turns to. The boost burns fuel, which comes back by itself, and a tank that ran dry fills up to a third before the boost works again. The setting that lets the guns fire by themselves shoots whenever a plane flies right ahead. It starts turned on for phones, tablets and TVs, where one thumb flies and shoots.

## The rules

| Thing | What it does |
| --- | --- |
| Star | One point. A plane that falls drops some and loses half of its own, and whoever brought it down takes three. |
| Rank | 12, 30, 60 and 100 stars raise the plane to the ranks 2 to 5, with more strength, faster guns and more barrels. |
| Balloon | Drops three stars and one of the powers when it bursts. |
| Wrench | Mends 45 points of strength. |
| Fan | Five shots at once for twelve seconds. |
| Bolt | Guns twice as fast for twelve seconds. |
| Shield | Takes the next 60 points of damage. |
| Air base | Every plane starts from one, and mends over it once it kept out of the fight for a moment. |
| Storm | Turns back every plane that flies over it. In a duel it closes in after 20 seconds. |

## Art

Every image is painted for the game with the `codex` command line and its `$imagegen` skill, as the project rules describe, with finished images of [Haylen Island](../tiny-island/README.md#art) as the reference, and cut by `tools/pack-art.py`. The art follows the style of that game, and these rules add what a view from above needs.

| Part | Rule |
| --- | --- |
| Camera | Exactly from the zenith, straight down, as on a map. Trees show as round crowns, palms as stars of leaves, houses as roofs. Nothing shows its side. |
| Outline | One bold outline of `#1E1B33` around planes, trees, rocks and roofs. Water and clouds have none. |
| Light | On the ground it comes from the top left, with a short shadow at the lower right. What turns, such as planes and boats, is lit evenly from the zenith, and the game draws its shadow. |
| Planes | Six liveries, each with a silhouette of its own. Three frames roll the plane by 0, 25 and 50 degrees toward the right wing, the game mirrors them for the left wing and squeezes them to the exact roll. The nose points right, and the pivot is the middle of the body. The propeller is drawn by the game. |
| Islands | One picture each, from the grass over the sand and a white line of foam to a band of shallow water that fades into the sea. A crown is about 80 pixels wide on every island. No outline of an island is a circle but the volcano and the atoll. |
| Sea | One seamless tile of low contrast, which the game draws twice at two sizes that drift apart. |
| Palette | Sea `#27A7C7`, shallow water `#6ADCE0`, sand `#F3D58D`, grass `#7BC74D`, and the colors of the interface of Haylen Island. |
| Colors with a meaning | The own shots are yellow and those of others pink, and the strength is blue until it turns orange, so no pair depends on telling red from green. |

The map of `source/view/chart.lua` places the pieces: the bases on a ring, then the islands, the islets, the boats and the animals wherever there is room. Each place takes the look whose twin lies farthest, so no eye finds the repetition.

## Package layout

The sample folder is the package. Only `haylen.json`, `source/` and `content/` ship, while this README, the tools and the UI tests stay behind.

```text
sky-arena/
  haylen.json            Window, design resolution of 1920 by 1080, identifier and the name of the server.
  source/
    main.lua             Opens the server or the game.
    rules/               The match without a network: the commands, the flight, the guns, the ranks, the bases, the three modes, the sky with its loot and balloons, and the bots.
    matches/             The models: the rollback of a duel, the authority and the mirror of a squad, the prediction of the arena and the practice against bots.
    online/              The addresses of the server and the way into a match, by a lobby or straight into the arena.
    scenes/              Menu, start of a match with friends, settings, match and server.
    view/                The chart of the map, the sea, the planes, the shots and the effects, which draw any match.
    ui/                  The HUD, the radar, the choice of the plane and shared widgets.
    systems/             The start of the game, its launch arguments, the controls, the preferences, the sounds and the check of a match.
  content/
    art/                 The atlas of everything that flies, floats or bursts, and the sea.
    map/                 The islands, the bases and the clouds.
    ui/                  The theme with its images, icons, planes and the logo.
    input/actions.json   The action map.
    locale/              English and Portuguese text.
    audio/               The sounds.
    fonts/               The font of the interface with its license.
    preload.json         The files that load before the menu.
  tools/
    pack-art.py          Cuts the paintings into the images of the game.
    painted_map.py       The cut of the islands, whose shallow water fades out.
    make-sounds.py       The generator of the sounds.
    check-matches.py     The check of matches between machines.
    match_device.py      A device of that check, with what it wrote to its log.
    match_report.py      The comparison of two devices of a match.
    server_ports.py      The question to each port of the server.
  ui-tests/
    apple/               The UI test that starts a flight from the menu, with a tap or the remote of the Apple TV.
    android/             The same with a finger, and the way back to the menu.
    web/                 The same with the mouse and the keys of a page, and a duel of two pilots from the menu to its end, one who finds the other and one with an invite code.
    server/              The lobbies where the two pilots of those tests meet.
```

A model hands the rest of the game one object with the same fields: `world` with the state to draw, `slot` with the plane of the player, `alpha` with the place between two steps, `smoothing` for corrections, and `ended` with the reason once the match is over. So `scenes/match.lua` and `view/stage.lua` never ask which model plays, and a new model needs one file in `source/matches/` and one line in `source/online/entry.lua`.

## Credits

The sounds of the sky come from `tools/make-sounds.py`, and the three clicks of the interface are released into the public domain (CC0). The font keeps its license in `content/fonts/lilita-one-license.txt`.
