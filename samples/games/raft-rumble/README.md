# 🛟 Haylen Raft

Haylen Raft is a small brawl for several players, written in Lua on top of Haylen. Animals in swim rings stand on a raft and push each other into the water. Its three modes play over the network with the three models of the [multiplayer guide](../../../docs/network/multiplayer.md), each one in the kind of match that it suits, so the sample shows whole models in a game that works. Every mode also plays against bots, without a network.

| Mode | How it plays | Model | Who runs the match | How the players meet |
| --- | --- | --- | --- | --- |
| Duel | Two riders on a raft that shrinks. The first one to win three rounds wins the match. | [Rollback](../../../docs/network/multiplayer.md#rollback) | Both players, each one all of it. | An invite code. |
| Star party | Two to eight riders collect stars for a minute and a half, and a splash costs half of them. Bots fill the raft up to four riders. | [Replicated state](../../../docs/network/multiplayer.md#replicated-state) | The player who hosts. | An invite code. |
| Open arena | Up to twelve riders come and go, and each one scores for every rider that it pushes into the water. Bots fill the raft up to six riders. | [Prediction](../../../docs/network/multiplayer.md#prediction-with-a-server) | The dedicated server. | The server itself. |

The rules, the bots and the drawing are the same code in every mode. Only the file of the model changes. A desktop, a phone and a page play in one match, because pages reach the server over WebSocket, native apps over UDP, and the server joins both in the same lobbies and in the same arena.

## Running it

The commands run from the root of the repository. Start the server in one terminal and one app for each player in others:

```sh
HAYLEN_SERVER_TICK_RATE=60 haylen app run samples/games/raft-rumble --target server
haylen app run samples/games/raft-rumble
haylen app run samples/games/raft-rumble --target web --open
```

| Where | Command |
| --- | --- |
| Desktop player with hot reload | `haylen app run samples/games/raft-rumble` |
| macOS app | `haylen app run samples/games/raft-rumble --target macos` |
| iPhone and iPad simulator | `haylen app run samples/games/raft-rumble --target ios-simulator` |
| Apple TV simulator | `haylen app run samples/games/raft-rumble --target tvos-simulator` |
| Android device or emulator | `haylen app run samples/games/raft-rumble --target android --device <serial>` |
| Browser | `haylen app run samples/games/raft-rumble --target web` |
| Dedicated server | `HAYLEN_SERVER_TICK_RATE=60 haylen app run samples/games/raft-rumble --target server` |

The option `--with-server` builds the server too, starts it first and ends it with the game, which plays with it at once, whatever address the settings hold:

```sh
HAYLEN_SERVER_TICK_RATE=60 haylen app run samples/games/raft-rumble --target web --open --with-server -- --mode arena --play enter
```

The settings of the game hold the address of the server, which is `127.0.0.1` until the player changes it. That address is right for apps on the machine of the server. Another device takes the address of that machine in the local network, such as `192.168.1.20`.

To play a duel or a party, one player opens the mode and invites, which shows a code. The other one opens a mode, types the code and joins. The lobby knows its mode, so a code works from both screens.

### Start a match from the command line

The launch arguments open a match without the menus, which helps to try a change with two players at once. `--mode` takes `duel`, `party` or `arena`, and `--play` takes `practice`, `host`, `join` or `enter`. A join also takes `--code`, and `--server` gives the address of the server for this run alone, with its first port after a colon when it is not `7400`.

```sh
haylen app run samples/games/raft-rumble -- --mode duel --play host
haylen app run samples/games/raft-rumble -- --mode duel --play join --code K7QX2M
haylen app run samples/games/raft-rumble -- --mode arena --play enter --server 192.168.1.20
```

With `--check <seconds>` the match plays by itself: a bot moves the rider, the app writes what it saw to the log and it quits after those seconds. With `--network` and `wifi`, `mobile` or `poor` the player who joins simulates such a network. The script `tools/check-matches.py` starts a server and any number of devices this way, on one machine or on several, and compares what they saw, as the [testing guide](../../../docs/tools/testing.md#the-check-of-matches-between-machines) describes.

### Permission for the local network

Apple systems ask the person before an app reaches the local network, and `haylen.json` holds the sentence that they show. From Android 17 on, an app that targets API level 37 needs a permission that a plugin asks for, as the [networking guide](../../../docs/network/networking.md) explains. This sample has no plugin, so on such a phone it plays with a server on the internet, which needs no permission on any system.

## Running your own server

The same package is the game and its server. The file `source/main.lua` opens `scenes/server.lua` when `haylen.launchReason()` is `server`, and the menu otherwise. The server keeps the lobbies of the duels and the parties and plays the arena, on four ports in a row, from `7400` or from the port that the launch argument `--port` names:

| Port | Protocol | Who comes |
| --- | --- | --- |
| `7400` | TCP | Pages that meet in a lobby. |
| `7401` | UDP | Native apps that meet in a lobby. It also tells the players their addresses, so two of them can connect directly. |
| `7402` | TCP | Pages in the arena. |
| `7403` | UDP | Native apps in the arena. |

The arena runs 60 steps in each second, so the server takes a tick rate of `60`. A Linux machine builds the container image of a release, as the [guide of the dedicated server](../../../docs/network/dedicated-server.md#building-and-publishing-the-server) describes:

```sh
haylen app package samples/games/raft-rumble --target server --format container
docker run --publish 7400:7400 --publish 7401:7401/udp --publish 7402:7402 --publish 7403:7403/udp raft-server:1.0.0 --tick-rate 60
```

A page from an `https://` address connects only to a `wss://` address. Put a proxy with a certificate in front of the two TCP ports, with the path `/lobby` for the port `7400` and `/arena` for the port `7402`, and give the players a whole address, such as `wss://play.example.com`. Behind a proxy every page has one address, so raise `maxAddressFailedJoinsPerMinute` of `net.newLobbyServer` in `source/scenes/server.lua`, or a few wrong codes keep everyone out for a minute.

The server decides everything in the arena, and a host decides everything in its party. A client sends only its commands, and a message that does not follow the format disconnects its sender. In a duel both players hold the whole match, so each one compares the state with the other one and the match ends when they differ.

## Controls

| Action | Keyboard and mouse | Gamepad | Touch |
| --- | --- | --- | --- |
| Move | WASD or arrow keys | Left stick or directional pad | Floating stick on the left |
| Dash | Space or left click | South button | Large button |
| Guard | Left Shift or right click | West button | Small button |
| Leave | Escape | Start | Button at the top left |

A dash pushes whoever it hits. A guard stops a dash and throws the attacker back, but it holds for one second, and a rider that holds it to the end stands dizzy. The touch controls appear once the screen is touched, and the settings can turn them off.

## Art

Every image of the game is an SVG file drawn for it, and the engine draws each one sharp at every size. The art follows the style of [Haylen Island](../tiny-island/README.md#art), and these rules keep it in one family.

| Part | Rule |
| --- | --- |
| Look | Chunky cute shapes and simple forms that read at a small size. The head of a rider takes more than half of its height. |
| Outline | One outline of even thickness with round corners. It is `#1E1B33` and 7 units wide around riders, stars and the raft, in a drawing of 200 units, and `#15172A` around the pieces of the interface. Lines inside a shape take 4 or 5 units. |
| Light | It comes from the top left. Every material has two flat tones, the darker one at the lower right, and one soft highlight at the upper left. No drawing holds a gradient, a texture or a blur. |
| Shadows | The game draws them, never the image: a flat ellipse of `#1E1B33` at 30 percent under the feet, so a rider that hops leaves its shadow on the raft. |
| Palette | Water `#2FB3C4`, planks `#C98A4E` to `#A66B38`, rope `#E9C39B` and `#A67C3C`, red `#F0473E`, blue `#2F86F6`, yellow `#FFD23F`, green `#7BC74D`, pink `#FFA3B8`, orange `#FF9A3D`. Panels are slate indigo `#2F3352`, and the focus ring is `#FFC93C`. |
| Riders | A square of 200 by 200 units, seen from the side in a slight view from above and facing right. The feet stand at the point 100, 180, which is the pivot of every part, so the riders never slide or dance. |
| Colors of the players | The stripes of the swim ring take the color of the player from the game, through `currentColor` in `ring-stripes.svg`, so one drawing serves all twelve. The same color marks the player in the ranking. |
| Raft | A square of 1024 units with a round raft of a radius of 470 units in its middle. The game scales it to the size of the raft in the rules. |
| Interface | Nine-slices with a corner of even radius, a lighter line at the top edge and a darker lip at the bottom, which a pressed button loses. |
| Letters | Lilita One, white or yellow with an outline of `#1E1B33` over the water, and white without an outline inside panels. |

A rider is a stack of drawings on the same square, from the back to the front: the body with its feet, the ring, its stripes, the head and the eyes. The eyes are separate files, `open`, `shut`, `brave` and `dizzy`, so every animal has every expression. The game moves them by code: the hop of a step, the lean of a dash, the squash of a guard and the bob in the water.

Each drawing is a file of its own. To add an animal, draw `<name>-body.svg` and `<name>-head.svg` on the square of 200 units with the feet at 100, 180, add the name to `skins` in `source/view/riders.lua` and raise `skins` in `source/matches/profile.lua`.

## Package layout

The sample folder is the package. Only `haylen.json`, `source/` and `content/` ship, while this README and the tools stay behind.

```text
raft-rumble/
  haylen.json            Window, design resolution of 1920 by 1080, identifier and the name of the server.
  source/
    main.lua             Opens the server or the game.
    rules/               The match without a network: the commands, the riders, the three modes, the raft with its stars, and the bots.
    matches/             The models: the rollback of a duel, the authority and the mirror of a party, the prediction of the arena and the practice against bots.
    online/              The addresses of the server and the way into a match, by a lobby or straight into the arena.
    scenes/              Menu, start of a mode, settings, match and server.
    view/                The raft, the riders, the water and the effects, which draw any match.
    ui/                  The HUD, the choice of the rider and shared widgets.
    systems/             The start of the game, its launch arguments, the preferences, the sounds and the check of a match.
  content/
    riders/              The parts of the riders.
    world/               The raft and the star.
    ui/                  The theme with its images and icons.
    input/actions.json   The action map.
    locale/              English and Portuguese text.
    audio/               The sounds.
    fonts/               The font of the interface with its license.
    preload.json         The files that load before the menu.
  tools/
    make-sounds.py       The generator of the splash, the star and the sea.
    check-matches.py     The check of matches between machines.
    match_device.py      A device of that check, with what it wrote to its log.
    match_report.py      The comparison of two devices of a match.
    server_ports.py      The question to each port of the server.
```

A model hands the rest of the game one object with the same fields: `world` with the state to draw, `slot` with the rider of the player, `alpha` with the place between two steps, `smoothing` for corrections, and `ended` with the reason once the match is over. So `scenes/match.lua` and `view/stage.lua` never ask which model plays, and a new model needs one file in `source/matches/` and one line in `source/online/entry.lua`.

## Credits

The sounds are made for the project or released into the public domain (CC0). The command `uv run samples/games/raft-rumble/tools/make-sounds.py` writes the ones that code makes. The font keeps its license in `content/fonts/lilita-one-license.txt`.
