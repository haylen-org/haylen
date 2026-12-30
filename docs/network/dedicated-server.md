# 🖥️ Dedicated server

This guide shows how the same app, in Lua or in C++, runs as a dedicated server: a program without a window that a person sees, without a GPU and without an audio device, which plays the app at a fixed tick rate for the players of a match. It explains how to start the server, its options and variables, the ticks, how it stops, its health checks and metrics, its log, how the app knows that it runs as a server and how a small app serves the lobbies of a game. The [multiplayer guide](multiplayer.md) shows the match that a server plays.

## What the server is

The server is the program `haylen-server`. It plays an app package the way the player does, through the same engine and the same Lua API, but on a device that has no screen. The server spends its time on the code of the app, its physics and its network. A match on a server usually opens a [WebSocket server](../lua-api/net.md#netnewwebsocketserveroptions), a [UDP session](../lua-api/net.md#netnewudpsessionoptions) or a WebTransport server, which the [network architecture guide](architecture.md) describes, and the clients of every platform connect to it.

Nobody sees or hears a server, so it draws and mixes nothing:

- **No picture.** The app draws until its first complete frame, which tells the health checks that it loaded. From then on, the hooks `render` and `ui` of [scenes](../lua-api/scene.md#scene-tables) and autoloads never run, no GUI lays out, the stages `prepareRender`, `render`, `ui` and `overlay` of plugins never run, and what needs a picture, such as [`graphics.captureScreenAsync`](../lua-api/graphics.md#graphicscapturescreenasyncoptions), the captures and picks of 3D and the bakes of lightmaps and impostors, rejects at once with the code `unsupported`, from the start of the app on. What only prepares a picture, such as `graphics3d.prepareAsync` and `graphics3d.setQualityAsync`, resolves at once. Everything else runs in every tick: `fixedUpdate`, `update`, `lateUpdate`, timers, tweens, animations, physics, scene changes, the network and the stage `endFrame`. So move the match in `fixedUpdate` or `update`, never in `render`, and keep in `render` only what draws.
- **No sound.** A voice plays its length without a device, so its event `complete` comes in the same tick as anywhere else. The mixer mixes only while a voice, a fade or a recording of the mix needs it, and ten seconds longer for the echoes, and otherwise only its time goes on.

An app that restarts, such as one that reloads in development, draws again until it loaded.

Run the server with the folder or the zip file of the app. Without one, it plays the app that ships next to it, in the folder `app` beside the program.

```sh
haylen-server my-game --tick-rate 60 --health-port 8081 -- --port 7400
```

Every argument after `--` reaches the app as its launch arguments, which [`haylen.launchArguments()`](../lua-api/haylen.md#haylenlauncharguments) returns, so the app reads its own options, such as the port of its match.

## Options

Each option of the command line has a variable of the environment, which suits containers. The command line wins over the variable, and every option has a default, so the server runs with none.

| Option | Variable | Default | Meaning |
| --- | --- | --- | --- |
| `--tick-rate <ticks>` | `HAYLEN_SERVER_TICK_RATE` | The `window.frameRate` of `haylen.json`, or `60` | The ticks in each second, from `1` to `1000`. |
| `--health-port <port>` | `HAYLEN_SERVER_HEALTH_PORT` | None | The port of the health checks and the metrics. Without it the server answers none. |
| `--health-host <address>` | `HAYLEN_SERVER_HEALTH_HOST` | `0.0.0.0` | The address of the health checks. `0.0.0.0` takes every network of the machine. |
| `--stop-seconds <seconds>` | `HAYLEN_SERVER_STOP_SECONDS` | `8` | How long the app may take to quit after the first stop signal, from `0` to `3600`. |
| `--data <folder>` | `HAYLEN_SERVER_DATA` | `data` in the current folder | The folder of the user data of the app and of the content store of a protected release. |
| `--log-format <format>` | `HAYLEN_SERVER_LOG_FORMAT` | `text` | The format of the log, `text` or `jsonLines`. |
| `--dev` | None | Off | Runs the app in development with hot reload of its folder. |
| `--dev-server <address>` | None | None | Runs the app in development with the development server at the address, which pushes saved files. |
| `--plugins <list>` | None | None | The list of the libraries of the plugins of the app, as for the player. |
| `--help` | None | None | Prints the options. |

A value that the server cannot take stops it before the app starts, with a sentence that names the option or the variable and what it takes, and the exit status `2`.

```text
The value of "--tick-rate" is "0", and it takes a whole number from 1 to 1000.
```

## Ticks

The server plays one frame of the app in each tick, and every tick hands the app the same time step, one second divided by the tick rate, so the simulation of a match advances the same way on every run. A tick runs every fixed step that its time holds, however few ticks there are: at 4 ticks per second and the default `fixedRate` of 60, each tick runs 15 steps. The function [`window.frameRate()`](../lua-api/window.md#windowframerate) returns the tick rate on a server. A tick that ends late lets the next ticks run back to back until the server catches up. So a pause of the machine, such as a timer of the system that fires late, costs the match no time, and the players, whose clocks go on by the real time, stay with the server. The server catches up at most a quarter of a second. When a stall leaves it further behind, it drops the whole ticks that it missed instead of running them all at once, which would hold the match up again, and its metrics count them in `haylen_server_skipped_ticks_total`. It never drops a part of a tick, so below 4 ticks per second it catches up almost one whole tick. A server that drops ticks all the time is too slow for its tick rate: its match runs slower than the real time, and the commands of its players come early. Give it a lower tick rate or a faster machine.

The system holds the packets that arrive while the server stands still. A server over UDP or WebTransport asks it to hold a megabyte, which covers a quarter of a second of 60 players. Linux gives a program at most `net.core.rmem_max` bytes, so raise that setting of the machine for more players.

The app picks its tick rate with `window.frameRate` in its `haylen.json`, and `--tick-rate` changes it for one server. The default of 60 ticks is the step rate of [`net.newMatchClock`](../lua-api/net.md#netnewmatchclockoptions), so each tick runs one step of the match, and a command waits at most 17 milliseconds for it. Keep the two rates equal in a match that moves.

A server with 30 ticks runs two steps of the match in each one, so it saves only a part of the processor time, and every command waits longer. This table shows both rates on the arena of the sample `samples/games/sky-arena`, on a lobby server and on a small app that sends every message back:

| Measure | 30 ticks | 60 ticks |
| --- | --- | --- |
| Processor time of a match with 48 players, of one core | 10 to 11 % | 13 to 15 % |
| Processor time of a lobby server without a player, of one core | 0.3 to 0.4 % | 0.5 to 0.9 % |
| Memory of a match with 48 players | 126 MB | 126 MB |
| Memory of a lobby server without a player | 77 MB | 72 to 77 MB |
| Time from a small message to its answer, in the frames of a player at 60 hertz | 25 ms | 17 ms |

The numbers come from Release builds on a rented Linux machine with 32 virtual processors of an AMD EPYC 7543 that did nothing else, with the players on the same machine, so no network adds its own time. Measure your own app on your own machine before you choose.

A turn-based game or another app that only answers messages can ask for 30 ticks, or for 10 and fewer, which costs less processor time, and an answer then waits up to one tick, a tenth of a second at 10 ticks. A lobby server carries the messages of the matches whose players reach each other in no other way, so it keeps the rate of a match.

```json
{
    "window": {
        "frameRate": 30
    }
}
```

## Stopping

The server stops when the app quits, such as through [`haylen.quit()`](../lua-api/haylen.md#haylenquitoptions). The stop signals of the system, `SIGTERM` and `SIGINT` on Linux and macOS and Control+C, a console that closes and a container that stops on Windows, ask it to stop too. The first signal makes the app hear `appQuitRequested`, so it tells its players that the match ends, saves what it keeps and quits. Once the app quit, the server ends with the status the app quit with. An app that does not quit within `--stop-seconds` is stopped there, and a second signal stops the server at once. Both end with the status `1`. Windows ends a process whose console closed after about five seconds, whatever the option says, so save there first.

Container platforms send `SIGTERM` and wait a moment before they end the process, ten seconds by default for Docker and thirty for Kubernetes, so the default of eight seconds fits both. A server that needs longer raises `--stop-seconds` together with the wait of its platform.

```lua
local events = require('haylen.events')
local haylen = require('haylen')

-- Tells every player that the match ends before the server stops.
local match = {host = nil, players = {}}
events.on('appQuitRequested', function()
    for _, player in ipairs(match.players) do
        match.host:send(player, 'The server is closing.')
    end
    haylen.quit()
end, {owner = match})
```

No person reads the error screen of a server, so an error that stops the app ends the server with the status `1`, and the platform that runs it starts it again. In development the server keeps running, so a fix that hot reload brings resumes the app.

## Health checks and metrics

With `--health-port`, the server answers HTTP requests on that port between its ticks.

| Path | Answer |
| --- | --- |
| `/health` | `200` while the process runs, for the liveness check of a container platform. |
| `/ready` | `200` once the app plays its first complete frame and until the first stop signal, and `503` before and after, for the readiness check that decides whether players reach the server. |
| `/metrics` | The metrics in the text format of Prometheus. |

The metrics are `haylen_server_ticks_total`, the ticks that the server played, `haylen_server_late_ticks_total`, the ticks that ended after their time, `haylen_server_skipped_ticks_total`, the ticks that the server dropped after it fell behind, `haylen_server_tick_rate`, `haylen_server_tick_seconds`, the time that the last tick took, `haylen_server_tick_seconds_max`, the longest one, `haylen_server_uptime_seconds` and `haylen_server_ready`, which is `1` while `/ready` answers `200`.

```sh
curl http://127.0.0.1:8081/ready
```

## Log

The server writes its log to the standard output, with warnings and errors on the standard error, as every desktop app does. With `--log-format jsonLines`, each line is one JSON object, which the log collectors of container platforms read field by field, as the [formats of `haylen.log`](../lua-api/log.md#formats) describe.

```json
{"time":"2026-01-02T10:00:00.123Z","level":"info","name":"haylen","message":"The match started."}
```

## Knowing the server

The engine of the server starts with the launch reason `'server'`, which [`haylen.launchReason()`](../lua-api/haylen.md#haylenlaunchreason) returns, so one app holds the code of the client and of the server and picks its first scene by it.

```lua
local haylen = require('haylen')
local scene = require('haylen.scene')

if haylen.launchReason() == 'server' then
    scene.push(require('scenes.match-server')())
else
    scene.push(require('scenes.menu')())
end
```

## Running the server in development

The target `server` builds an app as the dedicated server of this machine, on macOS, Windows or Linux, against the desktop SDK. The option `--with-server` of `haylen app run` plays that server beside a client with one command:

```sh
haylen app run my-game --target web --open --with-server
```

The command builds the server and the client, starts the server, waits until its `/ready` answers and then launches the client. A saved file of the app reloads in both, and a change of a native file builds and starts each of them again. The lines of the server carry the mark `[server]` in the log, and the keys of the terminal act on the client. The server ends with the client, whether the client quits, fails or stops with Ctrl+C. A server that ends first stops the client, and the command fails with the last lines of the server.

The server and the client are the same app, so both read their side of the match from their launch arguments:

| Launch argument | Who gets it | Meaning |
| --- | --- | --- |
| `--port <port>` | The server | The port of the match, `7400`, the next free one when something else uses it, or the one that `--server-port` names. An app that needs more ports takes the ones after it. |
| `--server <host>:<port>` | The client | The address of the server as the device of the client reaches it, with an IPv6 address in brackets. |

The words after `--` reach both, after these. A deployed server takes the same `--port`, so the app reads one argument everywhere:

```lua
local haylen = require('haylen')
local net = require('haylen.net')

-- Reads one value of the launch arguments, such as the port that follows `--port`.
local Launch = {}

function Launch.value(name, default)
    local arguments = haylen.launchArguments()
    for index = 1, #arguments - 1 do
        if arguments[index] == name then
            return arguments[index + 1]
        end
    end
    return default
end

if haylen.launchReason() == 'server' then
    Launch.peer = net.newWebSocketServer({port = tonumber(Launch.value('--port', '7400'))}):addPeer()
else
    Launch.peer = net.connectWebSocket('ws://' .. Launch.value('--server', 'play.example.com:7400')):addPeer()
end
```

Both sides then play through `Launch.peer`, as the [first match](multiplayer.md#your-first-match) does with the peer of its host and of its players.

The host of the address follows the way in which `app run` reaches the device, and none of them needs a permission of the app:

- A simulator, a browser and an app on this machine reach the server at `127.0.0.1`.
- An Android device or emulator reaches it at `127.0.0.1` too, through the port that `adb reverse` forwards. That port carries TCP alone, so a client over UDP takes the address of this machine on the network, which `--host` names, such as `--host 192.168.1.20`.
- A connected Apple device reaches it at the address of this machine on the tunnel of the device. That is an IPv6 address, so the server takes `host = '::'` for its WebSocket server or its UDP session, which listens for IPv4 and IPv6 alike.

The command checks the port before it builds, and one that something else uses stops it. It takes no other port by itself, since the clients of other machines would look for the server at the wrong one. The option plays the Debug server alone, so a command with `--config Release` refuses it. The debugger of the server listens on the port after the one of the client, `4712` by default.

The server also runs alone, with its clients in other terminals, on this machine or on others. It then takes its options from the environment, as the table of options lists, and its launch arguments after `--`:

```sh
HAYLEN_SERVER_HEALTH_PORT=8081 haylen app run my-game --target server -- --port 7400
haylen app run my-game --target web --open -- --server 127.0.0.1:7400
```

The variables of the environment reach the server of `--with-server` too, such as `HAYLEN_SERVER_TICK_RATE=60`.

## A lobby server

A game whose players host their own matches still needs a place where they meet. The [lobby server](architecture.md#the-lobby-server) of the engine is that place, and a small app serves it. Two commands create the app and run it on this machine:

```sh
haylen app new lobbies --starter lobby-server
haylen app run lobbies --target server
```

This is its whole `source/main.lua`, which pages reach over WebSocket and native apps over UDP, in the same lobbies. It takes the port of the pages from `--port` and the one after it for the native apps.

```lua
-- The place where the players of a game meet: it keeps their lobbies, carries their messages when they reach each other in no other way and tells each one its own address, so two of them can connect directly. Pages come over WebSocket and native apps over UDP, in the same lobbies.
local events = require('haylen.events')
local haylen = require('haylen')
local log = require('haylen.log')
local net = require('haylen.net')
local timer = require('haylen.timer')

local LobbyApp = {defaultPort = 7400, maxPlayers = 500}

-- Returns the port that the launch argument `--port` names, which the pages use, while the native apps use the one after it.
function LobbyApp.readPort(arguments)
    for index, argument in ipairs(arguments) do
        if argument == '--port' then
            return tonumber(arguments[index + 1]) or LobbyApp.defaultPort
        end
    end
    return LobbyApp.defaultPort
end

function LobbyApp.start()
    local port = LobbyApp.readPort(haylen.launchArguments())
    LobbyApp.sockets = net.newWebSocketServer({port = port, maxConnections = LobbyApp.maxPlayers})
    LobbyApp.session = net.newUdpSession({role = 'server', port = port + 1, maxConnections = LobbyApp.maxPlayers})
    LobbyApp.lobbies = net.newLobbyServer({maxLobbies = 2000, maxMembers = 8})
    LobbyApp.lobbies:addPeer(LobbyApp.sockets:addPeer())
    LobbyApp.lobbies:addPeer(LobbyApp.session:addPeer())
    log.info('The lobbies listen on the port ' .. port .. ' of TCP and ' .. port + 1 .. ' of UDP.')

    timer.every(60, LobbyApp.report, {owner = LobbyApp})
    events.on('appQuitRequested', LobbyApp.stop, {owner = LobbyApp})
end

function LobbyApp.report()
    local stats = LobbyApp.lobbies:stats()
    log.info(stats.players .. ' players are in ' .. stats.lobbies .. ' lobbies.')
end

-- Closing the lobbies tells every player that the server leaves.
function LobbyApp.stop()
    LobbyApp.lobbies:close()
    haylen.quit()
end

LobbyApp.start()
```

Start it like any server and open both ports, `7400` of TCP and `7401` of UDP. A page that comes from an `https://` address connects only to a `wss://` address, so a published server stands behind a proxy with [a certificate](#a-certificate-for-pages) or holds one itself. Behind a proxy every page has the address of the proxy, so give `maxAddressFailedJoinsPerMinute` of the [lobby server](../lua-api/net.md#netnewlobbyserveroptions) room for all of them.

```sh
haylen-server lobbies --health-port 8081 -- --port 7400
```

The lobbies live in the memory of one server, so every player of a region connects to the same one, and a server that starts again starts empty. The messages between players without a direct connection pass through it too, so its host pays for that traffic, which `relayedBytes` of [`server:stats`](../lua-api/net.md#serverstats) counts.

The UDP session of this server also answers over STUN, so it helps the players find the direct connections that spare that traffic. The app names its port in `iceServers`:

```lua
net.connectLobbies('my-game.Lobbies', {
    peer = net.newUdpSession({host = 'play.example.com', port = 7401}):addPeer(),
    playerName = 'Ana',
    iceServers = {{urls = {'stun:play.example.com:7401'}}},
})
```

The guide of the [direct sessions](architecture.md#direct-sessions) tells which networks open one and what the players learn of each other.

## Building and publishing the server

A server ships from Linux, so only a Linux machine builds the Release of the target `server`, with the protected release of the app and its bootstrap in the binary, as every release does. The command `haylen app package` with the format `container` builds it and turns it into a container image with Docker, tagged with the executable of the server and the version of the app, such as `my-game-server:1.2.0`. The image takes the processor of the machine that builds it, so an x86-64 machine builds the image of x86-64 servers and an arm64 machine the one of arm64 servers.

```sh
haylen app package my-game --target server --format container
docker run --publish 7400:7400 --publish 8081:8081 --volume my-game-data:/data my-game-server:1.2.0 -- --port 7400
```

The image starts from Debian, runs the server as a user without rights, keeps the data of the server in the volume `/data`, writes the log as JSON lines and answers its health checks on port 8081, which a host of containers asks with `/health` to know that the server lives and with `/ready` to know that it takes players. A host stops a container with `SIGTERM` and waits ten seconds by default, which the default stop time of the server fits. The image publishes like any other, with `docker push` to the registry of the cloud that runs it. It holds the certificates of the authorities that Debian trusts, so the requests and the sockets of the app reach `https` and `wss` addresses. The server links the C library of the machine that builds it, so build it on a Linux whose C library is as old as the one of the image or older, such as Debian stable itself. The `Dockerfile` comes from the project of the server, and an app that needs another one, such as a base image of its own or more ports, puts its own file in its place with `platforms.server.files` of `haylen.json`, and names the executable of the server with `platforms.server.executableName`, any name but `app` and `licenses`, the folders next to the executable.

```json
{
    "platforms": {
        "server": {
            "executableName": "match",
            "files": {"Dockerfile": "server/Dockerfile"}
        }
    }
}
```

### A certificate for pages

A page from an `https://` address connects only to a `wss://` address, so a published server needs a certificate for its name. The easiest way is a proxy in front of the server that asks an authority for the certificate, renews it and passes each WebSocket on. The server then holds no key and never stops for a new certificate. This `compose.yaml` runs the server of a game behind [Caddy](https://caddyserver.com), which does all of that with one command:

```yaml
services:
  match:
    image: my-game-server:1.2.0
    command: ["--", "--port", "7400"]
    restart: unless-stopped
    ports:
      - "7401:7401/udp"
    volumes:
      - match:/data
  proxy:
    image: caddy:2
    command: caddy reverse-proxy --from play.example.com --to match:7400
    restart: unless-stopped
    ports:
      - "80:80"
      - "443:443"
    volumes:
      - certificates:/data
volumes:
  match:
  certificates:
```

1. Let the name, such as `play.example.com`, point to the address of the machine.
2. Open the ports `80` and `443` of TCP and `7401` of UDP in its firewall. The authority checks the name through the port `80`.
3. Run `docker compose up --detach`. The certificate arrives within a minute, and the proxy renews it by itself, so keep the volume `certificates`.

Pages and apps then connect to `wss://play.example.com`, without a port. UDP goes straight to the server, since its sessions are [encrypted by themselves](architecture.md). The port of the health checks stays inside, where only the other containers reach it.

A server without a proxy takes the PEM files in the `certificateFile` and the `keyFile` of [`net.newWebSocketServer`](../lua-api/net.md#netnewwebsocketserveroptions), and a WebTransport server always does, since such a proxy passes no WebTransport on. Two things need care then. The image runs the server as the user `server`, while the key of an authority usually belongs to `root` alone, so give the server a copy that this user may read. And the server reads the files once, as it starts, so start it again after a renewal, at a time without a match.

### The files of plugins

A server on Windows or Linux carries what the [product contributions](../reference/plugin-json.md#product-contributions) of the plugins of its app put into a product: every `productLibrary` beside its native libraries, every `helperExecutable`, every `productFile` at its `destination` and the notices of every `license` in `licenses/`, all in the folder of its executable. A server starts by itself, so a `launcher` has no part in it, and the container image holds no [`systemLibrary`](../reference/plugin-json.md#libraries-of-linux) of a plugin, so an app that needs one brings a `Dockerfile` of its own that installs its package. A server of a Mac serves development alone and takes none of them.

## Servers of C++ apps

The desktop SDK holds the server as the library `haylen-server`, which CMake imports as `haylen::server`. A project that builds its app with [`haylen_add_app`](../tools/embedding.md#haylen_add_app) passes `SERVER`, and the function links the server instead of the runtime, so the program takes its `main` from the server and holds no window, no GPU device and no audio device. A C++ app gives its own application, and a Lua app takes the Lua player, as every app does.

```cmake
find_package(haylen REQUIRED)

haylen_add_app(match-server CPP SERVER SOURCES src/App.cpp PLUGINS CONTENT "${CMAKE_CURRENT_SOURCE_DIR}/package")
```
