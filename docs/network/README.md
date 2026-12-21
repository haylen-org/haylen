# 🌐 Network

Network reaches servers and peers from every platform, with every result on the frame thread.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Network architecture | How the network stands in layers: the transports, the peers of a session that every transport offers, the local network, threads, what each platform carries, peers of plugins, the clock of a match, the pieces of a network model and the performance goals. | [`architecture.md`](architecture.md) |
| Networking | How an app reaches servers and peers: when to use HTTP, WebSockets, raw TCP and UDP or a server inside the app, with examples, what each platform allows, timeouts, owners, backpressure and errors. | [`networking.md`](networking.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.net` | WebSocket connections with reconnection, pings, owners and backpressure, MessagePack, and the peers of sessions on a local network, over a WebSocket server and over UDP. | [`lua-api/net.md`](../lua-api/net.md) |
