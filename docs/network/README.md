# 🌐 Network

Network reaches servers and peers from every platform, with every result on the frame thread.

Pick the page by what you build:

1. An app that asks a web service, such as for scores or news, needs [Networking](networking.md) alone. It starts with a whole app that asks for a text.
2. A game that people play together starts with [Multiplayer](multiplayer.md), whose first match runs in two windows of your computer.
3. A match that runs on a server of yours goes on with [Dedicated server](dedicated-server.md).
4. [Network architecture](architecture.md) explains each part in depth. Look things up there once a match works.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Dedicated server | How the same app runs as a dedicated server without a window, GPU or audio at a fixed tick rate: its options and variables, the ticks, the stop signals, the health checks and metrics, the JSON log, the launch reason and a lobby server. | [`dedicated-server.md`](dedicated-server.md) |
| Multiplayer | How to build a match of several players: when to use rollback, replicated state or prediction with a server, a complete example of each, meeting in a lobby, direct connections and the relay, running and publishing a server, keeping a match fair, testing it and what plugins add. | [`multiplayer.md`](multiplayer.md) |
| Network architecture | How the network stands in layers: the transports, the peers of a session that every transport offers, the local network, the direct connections through the routers of the players, threads, what each platform carries, peers and sessions of plugins, the peers that the app and its plugins share, the clock of a match, the pieces of a network model, replicated state, the lobby server and the performance goals. | [`architecture.md`](architecture.md) |
| Networking | How an app reaches servers and peers: when to use HTTP, WebSockets, raw TCP and UDP or a server inside the app, with examples, what each platform allows, timeouts, owners, backpressure and errors. | [`networking.md`](networking.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.net` | WebSocket connections with reconnection, pings, owners and backpressure, MessagePack, and the peers of sessions on a local network, over a WebSocket server, over UDP and directly between two players. | [`lua-api/net.md`](../lua-api/net.md) |
