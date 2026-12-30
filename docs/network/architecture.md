# 🧱 Network architecture

This guide shows how the network of Haylen is built in layers, so a game never depends on one server or one service. It explains the transports of bytes, the peer that every transport offers to the code above it, the local network that runs a whole session inside one app, the sessions over a WebSocket server, the sessions over UDP of native apps and dedicated servers, the direct sessions of native apps, the WebRTC sessions that connect browsers and native apps, the WebTransport sessions and servers, the thread of each part, what each platform carries, how a plugin brings a peer of its own, the clock that numbers the steps of a match, how plugins open the sessions of the engine and share peers with the app, how they add transports, matchmakers and authenticators by name, how the tools follow and record a match and the goals that the benchmark of the network measures. Read the [networking guide](networking.md) first for HTTP, WebSockets and sockets, and the [multiplayer guide](multiplayer.md) to build a match step by step.

## The layers

Each layer reaches only the layer under it, so a layer changes without touching the ones above.

| Layer | What it holds | Where it lives |
| --- | --- | --- |
| Transports | The HTTP client, the WebSocket client, the TCP and UDP sockets and servers of Varn, and MessagePack. | The engine, on every platform that allows each one. |
| Peers | `net::Peer`, the connection of one player to a session of players, the local network, the WebSocket server with its clients, the UDP session, the direct session, the WebRTC session, the WebTransport session and the WebTransport server. | The engine, and plugins that bring a peer of their own transport, such as the network of a store. |
| Services | The transports that open the peers of a store or of a cloud service, the matchmakers where players meet in lobbies before a match, and the authenticators that sign the player in, which plugins add by name. | The engine holds the interfaces, `net::Lobby` and the registries, and plugins bring each service. |
| Sessions and models | The server of a game and the models that keep a match in step, such as one that rolls back. | Plugins and apps. |

The code of the top layer reaches the network only through `net::Peer` and the services that it names, so it runs on every transport and every store. The engine holds only the general pieces that every model of a match uses, and each model is a plugin that apps choose. A client of the game server of another company is a plugin too, written in Lua on the transports of the first layer with the model of its own server, so it skips the peers.

## The peer

A peer is the connection of one player to a session. Every player has an ID above `0` that is unique in its session. A peer has one of three roles:

- A `server` serves the session, and every client reaches it.
- A `client` reaches the server alone.
- A `member` reaches every other member, such as in a match that rolls back where every player sends its input to all the others.

A message travels on one of three channels. `reliableOrdered` delivers every message once and in order, such as chat and commands. `reliableUnordered` delivers every message once in any order, such as the pieces of a level. `unreliable` delivers a message at most once, such as the state of a moving player that the next message replaces. Each channel has a largest message, which `getMaxMessageSize` answers.

A peer never calls the app. The app asks for the events with `receive` once for each step of the match, which keeps the step in one place and costs nothing between steps. An event tells that a player `joined`, `left` or that a message was `received`, with its bytes. A client whose connection ended for good before it reached its server hears the server leave too, once, so the code that holds the peer needs no look at the transport. A direct session and a WebRTC session tell a failed attempt in events of their own instead, since the app may connect again. A connection may end at any moment, so a script may still send to a player until the call of `receive` after the one that told of its `left`, and those messages are lost.

```lua
local net = require('haylen.net')

local network = net.newLocalNetwork({latency = 0.05})
local server = network:addPeer('server')
local client = network:addPeer('client')

client:send(server.localPlayer, 'Jump.')
network:advance(0.1)
for _, event in ipairs(server:receive()) do
    print(event.kind, event.player, event.data)
end
```

In C++, `net::Peer` holds a peer and lets it go when it is destroyed. Its `receive` hands each event to a function without allocating, and the bytes of a message stay valid while the function runs.

```cpp
#include "haylen/net/LocalNetwork.hpp"

const std::shared_ptr<haylen::net::LocalNetwork> network = haylen::net::LocalNetwork::create({.latency = 0.05});
const haylen::net::Peer server = network->addPeer(haylen::net::Peer::Role::Server);
const haylen::net::Peer client = network->addPeer(haylen::net::Peer::Role::Client);

const std::array<std::byte, 2> input{std::byte{1}, std::byte{0}};
client.send(server.getLocalPlayer(), haylen::net::Peer::Channel::Unreliable, input);
network->advance(0.1);
server.receive([](const haylen::net::Peer::Event& event) { std::printf("%u sent %zu bytes.\n", event.player, event.data.size()); });
```

The [`haylen.net` reference](../lua-api/net.md#peer) lists every method of a peer.

## The local network

The local network runs every player of a session inside one app, with the latency, the jitter, the loss and the bandwidth that its options simulate. A lost message of the `unreliable` channel never arrives, and a lost message of a reliable channel arrives one round trip later for each loss, as a transport that sends it again would deliver it. A message of `reliableOrdered` waits for the ones sent before it. A leave takes the latency too, so what a player sends to one that left is lost without an error until it hears that the other one left.

Its clock moves only with `advance`, and its jitter and loss come from the seed of its options. So the same seed and the same steps deliver the same events on every platform, which makes a test of a match repeat exactly. A network holds one server with its clients, where the server comes first, or members.

```lua
local net = require('haylen.net')

-- Four members that roll back, on a network as bad as a busy phone network.
local network = net.newLocalNetwork({latency = 0.08, jitter = 0.03, loss = 0.05, seed = 42})
local members = {}
for index = 1, 4 do
    members[index] = network:addPeer('member')
end
```

## WebSocket sessions

A WebSocket server carries a session of a server and its clients on every platform, since the page of a browser connects to it too, which makes it the transport of a dedicated server and of a player who hosts a match on a desktop. The server listens while it holds its peer, the server of the session with the ID `1`, and every client that connects joins as the next ID from `2` up. A client is a WebSocket of the engine that makes its peer with `addPeer`, and the peer joins once the welcome of the server arrives. A WebSocket delivers every message once and in order, so all three channels arrive as `reliableOrdered` does, and a lost packet holds the messages behind it. A match that needs messages that may get lost in the browser takes WebRTC.

```lua
local net = require('haylen.net')

-- The app that hosts the match.
local server = net.newWebSocketServer({port = 7400})
local host = server:addPeer()

-- Every player, on any platform.
local socket = net.connectWebSocket('ws://192.168.1.20:7400')
local client = socket:addPeer()

local Scene = {}

-- The server is the player 1, which a client reaches once it joined.
function Scene:update()
    for _, event in ipairs(client:receive()) do
        if event.kind == 'joined' and event.player == 1 then
            client:send(1, net.encodeMessagePack({input = 'left'}))
        end
    end
end
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/WebSocketServer.hpp"

haylen::net::NetPlugin& plugin = engine.getService<haylen::net::NetPlugin>();
const std::shared_ptr<haylen::net::WebSocketServer> server = plugin.createWebSocketServer({.port = 7400});
const haylen::net::Peer host = server->addPeer();

const std::shared_ptr<haylen::net::WebSocket> socket = plugin.connectWebSocket("ws://192.168.1.20:7400");
const haylen::net::Peer client = socket->addPeer();
```

The form of the connection is open, so a server or a client of another language joins the same session. It starts with a greeting of three text messages:

1. The client speaks first, with `{}` for a new player or with `{"player":2,"key":"9f2c..."}` for one that comes back.
2. The server answers with its welcome, `{"player":2,"server":1,"maxMessageSize":262144,"key":"51ab...","returned":false}`: the IDs, the largest message of every channel, the key that brings the player back and whether it came back.
3. The client tells with `{}` that it has the key.

After the greeting, each message of a channel is one binary message in the form of `net::MessageFraming`, a channel byte and the bytes, in both directions. A client that breaks the form loses its connection, with the close code `1003` or `1002`, and so does one that says nothing for 10 seconds. A client peer closes its socket when the server breaks the form, with the reason on the `error` event of the socket. The greeting costs one round trip as a player joins.

### A player that comes back

A connection that ends without a close was lost, such as the one of a phone in a lift. The server then holds the place of its player for `resumeWindow` seconds, `60` by default, as the UDP session and the lobby server do, and a socket with `reconnect` brings its peer back in that time as the same player. A held place is a few hundred bytes and no connection, so it never turns a new player away. A server of WebSocket, WebTransport or UDP holds at most as many of them as its `maxConnections`, and beyond that the place that waits longest goes, whose player then joins as a new one.

- The peer of the server hears `left` with `mayReturn` as soon as it notices the loss, and `joined` with `returned` once the player is back. When the player can no longer come back, the peer hears a second `left`, without `mayReturn`, so nobody waits longer than the place. The peer of the client hears the same of the server. What was on its way when the connection ended is lost, so the app sends its state again when a player joins.
- The client often notices the loss first. Its new connection then takes the place of the old one, and the server hears `left` and `joined` one after the other. The old connection ends without a goodbye, since one that the network delivers late would read as a player who left on purpose.
- The key is what proves the player. It holds 32 random bytes, the server compares it in constant time, it travels in the greeting alone and never in the address, and no log holds it. Every return gives a new key, and the one before it ends once the client told that it has the new one. So a stranger who knows the ID of a player, or who has an older key, joins as a new player.
- The key travels as every other message does, so only a `wss://` address keeps it from those who listen on the network.
- A client that closed its connection, a page that the person left and a player that the server disconnected are gone at once. After the window, and on a server that started again, the client joins as a new player, `returned` is `false`, and its log says so.

The server runs on the HTTP server of Varn on the event loop of the engine, so its connections and their events stay on the frame thread. The server answers an HTTP request that is no WebSocket with the status `426`, and with a certificate and its key it takes `wss://` addresses. A page of a browser accepts no connections, so in the browser build `addPeer` of a server fails with `unsupported`, while the page joins a server as a client. The tests `WebSocketServerTest` run the suite `PeerContractTest` on a server and its clients on the loopback address of the machine.

## UDP sessions

A UDP session carries a session of a server and its clients between native apps and dedicated servers, with all three channels as they promise: the reliable channels send again what the network lost, `reliableOrdered` delivers in order and `unreliable` sends nothing again, so a message that the network lost or held up never holds up the ones behind it. A message larger than one packet travels in pieces of at most 1100 bytes, so no router splits a packet. The server holds the player with the ID `1`, and every client that joins takes the next ID from `2` up.

```lua
local net = require('haylen.net')

-- The dedicated server, or the app that hosts the match.
local server = net.newUdpSession({role = 'server', port = 7400, maxConnections = 16})
local host = server:addPeer()

-- Every player of a native app.
local session = net.newUdpSession({host = '192.168.1.20', port = 7400})
local client = session:addPeer()

local Scene = {}

function Scene:update()
    for _, event in ipairs(client:receive()) do
        if event.kind == 'joined' and event.player == 1 then
            client:send(1, net.encodeMessagePack({input = 'left'}), {channel = 'unreliable'})
        end
    end
    for _, notice in ipairs(session:receive()) do
        print(notice.kind, notice.message)
    end
end
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/UdpSession.hpp"

haylen::net::NetPlugin& plugin = engine.getService<haylen::net::NetPlugin>();
const std::shared_ptr<haylen::net::UdpSession> server = plugin.createUdpSession({.role = haylen::net::Peer::Role::Server, .port = 7400});
const haylen::net::Peer host = server->addPeer();

const std::shared_ptr<haylen::net::UdpSession> session = plugin.createUdpSession({.role = haylen::net::Peer::Role::Client, .host = "192.168.1.20", .port = 7400});
const haylen::net::Peer client = session->addPeer();
```

Each connection measures its round trip and the share of packets that the network loses, which `stats` reports. A packet counts as lost once three later packets arrived or once it waited a round trip and a quarter. A connection without messages asks the other side for an acknowledgement four times a second, so its round trip stays right while nobody has anything to say. The largest message of the reliable channels is the `maxMessageSize` of the server, at most 563200 bytes, and the largest unreliable message is at most 4400 bytes.

The congestion window is the number of bytes that a connection sends before their acknowledgements arrive. It protects a full line, whose queue would hold every message back. An unreliable message leaves whole while the window has room, and one that meets a full window is dropped, since a newer state follows it. The messages of the reliable channels wait for room.

- The window starts at 16 packets of 1200 bytes and grows while packets arrive, up to twice what the app sends and at most 512 packets.
- A lost packet alone changes nothing, since a mobile network loses a few percent of the packets whatever they carry. So a game that sends its state 60 times a second loses only what the network loses.
- A round trip twice as long as the shortest one of the last seconds, and at least 50 milliseconds longer, shows a queue once a second one in a row is as long. A single long one comes from an app that stood still, such as while it loads, and changes nothing. The window then goes down to half of what the line delivers in a round trip, until the queue is gone.
- A loss above 10 percent shows a line that drops what it cannot carry. The window then goes down to 1.25 times what arrives.
- The window never goes below 4 packets, 4800 bytes in each round trip. So a small state, such as 100 bytes 60 times a second, passes on every line with a round trip of up to half a second.

In the simulated network of the tests, an app that sends 250 kilobytes a second over a line that carries 125 fills it to more than 85 percent and keeps the round trip below 0.4 seconds, with a round trip of 0.1 on the empty line and room for a whole second in its queue.

A client keeps its connection when its address changes, such as a phone that moves from Wi-Fi to mobile data, since every packet names its connection by an ID that the server picked, and the server answers at the address of the newest packet that opened. A connection that hears nothing of the other side for `timeout` seconds ends and both sides hear its player leave. Within `resumeWindow` seconds the client joins again as the same player, such as an app that comes back from the background, and both sides hear it join again. The events say which: `mayReturn` of `left` and `returned` of `joined`. A server that started again answers at once that it does not know the player, and both ends of the window tell a last `left` without `mayReturn`. The messages that were in flight when the connection ended are gone, so the app sends its state again when a player joins. A client hears from `receive` of its session why the session failed, such as a full server or a server that never answered, and that the server closed it. A server and its clients on one Wi-Fi reach each other only with the [permission of the local network](networking.md#permission-to-reach-the-local-network) on Android and Apple platforms.

The session reads its socket at the start of every frame of an app in the foreground and writes what the app sent at the end of the frame, so a message leaves in the frame that sent it. The packets travel through a `net::UdpSocket` on the event loop of the engine, which turns once in a frame, before the app updates, so the network plugin hands the system what waits at the end of the frame instead of a frame later. The same holds for WebSockets, their server, WebTransport, direct sessions and the raw sockets. The form of the packets is open: a handshake of `Hello`, `Challenge`, `Accept` or `Refuse`, then sealed `Data` packets with a sequence, the acknowledgements of the 33 latest packets and the pieces of the messages, and a sealed `Disconnect`, all in little-endian order. A browser opens no UDP socket, so a page takes WebTransport or a WebSocket session instead. The tests `UdpSessionTest` run the suite `PeerContractTest` on a server and its clients on the loopback address of the machine, the tests `UdpConnectionTest` check the channels, the round trip, the loss and the congestion window over a simulated network that loses, doubles, delays, reorders and queues packets, and the fuzzer `haylen-udp-packet-fuzzer` reads hostile bytes as every packet and token.

### Security of UDP sessions

Every connection of a UDP session is encrypted and authenticated with the cryptography of the engine alone, from Monocypher:

- The client starts every handshake with a new ephemeral X25519 key in a `Hello` that fills the largest packet. The server answers a `Hello` without a valid cookie with a `Challenge` that holds one, a keyed BLAKE2b hash of the address, the port and the ephemeral key of the client under a secret of the server and the current span of 10 seconds, and the server takes the cookies of this span and of the one before it. The server keeps nothing of a client until its cookie proves that it receives at its address, and every answer is smaller than the hello that caused it, so nobody makes the server send large packets to an address that someone else owns.
- The server agrees a secret with a new ephemeral key of its own and, when the client asked for it, with its static key. Both sides hash the secrets with both ephemeral keys into a key of each direction and a key to resume, and the server seals its welcome under its key, so only the client that sent the hello opens it.
- Every packet after the handshake is sealed with XChaCha20-Poly1305, which encrypts its messages and authenticates its header, under a counter that grows with every packet. A side opens each counter once, within the 256 counters behind the newest, so a packet that someone recorded and sends again, from the same address or from another, delivers nothing. A server follows its client only to the address of the newest packet that opened, so a copy of an older packet moves nothing.
- A client that joins again within `resumeWindow` proves with the key to resume of its old connection that it held it, so nobody else takes its player.
- A server counts the handshakes of each address that proved it against `maxHandshakesPerSecond` and the packets of each connection against `maxPacketsPerSecond`, and drops the packets of a connection beyond its rate before it decrypts them.

A client without `serverKey` encrypts its connection against anyone who only listens, but it trusts the first server that answers. A client that knows the public static key of its server in `serverKey`, which the app ships or the backend hands over with the address of the server, reaches that server alone, since a server without the secret key cannot open the handshake. `net.sessionKeys` makes the static key pair of a server.

```lua
local net = require('haylen.net')

-- On the server, with the keys that the operator made once with net.sessionKeys().
local server = net.newUdpSession({role = 'server', port = 7400, secretKey = keys.secretKey})

-- In the app, which ships the public key of its server.
local session = net.newUdpSession({host = 'play.example.com', port = 7400, serverKey = serverPublicKey})
```

### Connect tokens

A server with a `tokenKey` takes only the players that bring a connect token of the backend of the game, so a player reaches a server only after the backend let it in, such as after it signed in and matchmaking picked the server. The backend keeps the secret key of an Ed25519 key pair from `net.tokenKeys`, and every server takes its public key. For each player that it sends to a server, the backend signs a token that names the `serverName` of that server, expires a short time later and carries data for the server, such as the account of the player, and hands it to the app with the address of the server. The server checks the signature, the name, the expiry by its clock and that no player joined with the token before, and hands the app the data with `session:tokenData(player)`.

```lua
local net = require('haylen.net')

-- On the backend, which may itself be a Haylen app without a window.
local token = net.connectToken(backend.secretKey, {server = 'eu-1', expiresIn = 30, data = 'account-7'})

-- On the server.
local server = net.newUdpSession({role = 'server', port = 7400, tokenKey = backendPublicKey, serverName = 'eu-1'})

-- In the app, with the token and the address that the backend answered.
local session = net.newUdpSession({host = 'eu-1.example.com', port = 7400, token = token})
```

A backend in another language writes the same bytes, every integer in little-endian order, and signs them with Ed25519 as RFC 8032 describes, which every common cryptography library offers:

| Bytes | Meaning |
| --- | --- |
| 1 | The version of the token, `1`. |
| 8 | The Unix time in seconds when the token expires, as a signed integer. |
| 16 | A random nonce, which a server takes once. |
| 1 | The size of the server name. |
| 1 to 255 | The server name in UTF-8. |
| 2 | The size of the data. |
| 0 to 677 | The data. |
| 64 | The Ed25519 signature of every byte before it. |

A whole token has at most 1024 bytes. The C++ API `net::ConnectToken` signs and verifies the same tokens, and `net::UdpSession::Options` takes the keys and the token as arrays and bytes. A plugin of any language, such as the backend of a game in a language runtime, makes the keys, signs a token and reads one through the service `haylen.net.ConnectTokens` of the [plugin contract](../reference/contract.md#haylennetconnecttokens), and hands the token to `openUdp` of [`haylen.net.Sessions`](#sessions-of-plugins).

## Direct sessions

A direct session connects the player of a native app to other players over UDP, without a server between them. The router of a home lets a packet in only as an answer to one that left, so two players behind two routers cannot simply call each other. They open the way together, which is known as hole punching:

1. Each player asks a STUN server, a server that answers with the address and the port that it sees the question come from. Every [UDP session](#udp-sessions) server is one, unless its option `stun` is `false`, so a game needs no other.
2. Each player tells the other one its addresses and a new public key in a signal, which the app carries, such as through its server.
3. Both send to every address of the other one at the same moment. Each router takes the packets of the other side as answers to its own, and the first way that carries packets in both directions becomes the connection.

```lua
local net = require('haylen.net')

local session = net.newDirectSession({iceServers = {{urls = {'stun:play.example.com:7401'}}}})
local peer = session:addPeer('member', 1)
session:connect(2)
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/NetPlugin.hpp"

haylen::net::NetPlugin& plugin = engine.getService<haylen::net::NetPlugin>();
const std::shared_ptr<haylen::net::DirectSession> session = plugin.createDirectSession({.iceServers = {{.urls = {"stun:play.example.com:7401"}}}});
haylen::net::Peer peer = session->addPeer(haylen::net::Peer::Role::Member, 1);
session->connect(2);
```

The app gives the players their IDs and carries the signals as for a [WebRTC session](#webrtc), whose example works for a direct session too. The peers of a [lobby server](#the-lobby-server) do all of it by themselves.

The routers of the two players decide whether a way opens:

| Router | What it lets in | With an open or full cone router | With an address restricted router | With a port restricted router | With a symmetric router |
| --- | --- | --- | --- | --- | --- |
| Open or full cone | Every packet to the port of the player. | Yes | Yes | Yes | Yes |
| Address restricted | The packets of the addresses that the player sent to. | Yes | Yes | Yes | Yes |
| Port restricted | The packets of the addresses and ports that the player sent to. | Yes | Yes | Yes | No |
| Symmetric | The same, with another port of the router for every address, which nobody can foretell. | Yes | Yes | No | No |

- A symmetric router stands in many companies and in the networks of some mobile providers. A network may also block UDP. The session then reports `failed` within a few seconds, and a server has to carry the messages, as the lobby server does.
- The session looks for a way over IPv4 and IPv6 at once. Two players with IPv6 have no translation of addresses between them, only firewalls, which open the same way.
- Two players of one house share a router, and many routers send no packet back into their own network. With `localAddresses` each player also tells its addresses inside its network, so the two meet there. The option is off by default, since whoever receives the signals then learns those addresses, such as `192.168.1.20` and the IPv6 addresses of the device, which say something about the home of the player. It also needs the [permission of the local network](networking.md#permission-to-reach-the-local-network) on Android and Apple platforms.
- Without `localAddresses` a player never sends to a private address that somebody names, so nobody makes an app reach a device of the home of its player. Only a player whose own STUN server sees it at a private address, such as in a game that runs on one local network, takes such addresses.
- Players who connect directly learn the public addresses of each other, as in every direct connection. A game that hides them sets `direct = false` in its lobbies, and the server carries everything.

Every packet is sealed with XChaCha20-Poly1305 under keys that the two players agree with X25519, as in a UDP session, and every attempt takes new keys. The keys travel in the signals, so whoever carries the signals vouches for the players: a server that the game trusts, over an encrypted connection such as `wss://`. A player keeps its connection when its address changes, such as a phone that moves from Wi-Fi to mobile data, when the other side still lets its packets in, and otherwise both hear the other one leave after `timeout` seconds and connect again.

A STUN server answers no question that is smaller than its largest answer, so nobody makes it send more bytes to a stranger than it received, and it counts the questions of each address against `maxHandshakesPerSecond`. The questions of the engine are large enough. WebRTC asks with small ones, so a game that players also open in a browser names another STUN server in `iceServers` next to its own.

The tests `DirectExchangeTest` connect players over a simulated internet with every pair of these routers, IPv6 firewalls, players of one house, an app that starts again, a player who changes networks and hostile signals. The tests `DirectSessionTest` run the suites `PeerContractTest` and `PeerMembersContractTest` over the UDP sockets of the machine.

## WebRTC

A WebRTC session connects the players of a match over the data channels of WebRTC, which run directly between two players where their networks allow it and through a TURN server where they do not. A page of a browser, a desktop, a phone and a TV all open them, so a player in a browser plays straight with a player in a native app. Two native players also have the [UDP session](#udp-sessions), which needs no signals on a network that both reach. A [direct session](#direct-sessions) connects them across networks without the library of WebRTC. The session holds the peer of its player, so a match runs on it as it runs on the local network. Every connection opens three channels, one for each channel of the peer, so a message of the `unreliable` channel is sent once and never again. The largest message is 256 KiB on the reliable channels and 1200 bytes on the unreliable one, which fits in one packet of a network.

The app gives every player its ID, a whole number above `0` such as the one that its server picked, and carries the signals between two players, since WebRTC needs a way to reach a player before the connection exists. The session hands each signal to the app with `receive`, the app sends it to the other player through its server or a WebSocket, and that player hands it to its session with `signal`. One of the two players connects, and the other answers the first signal it gets.

```lua
local net = require('haylen.net')
local json = require('json')

-- The server of the game numbered the three players of this match, and this app plays as the second one.
local players, player = {1, 2, 3}, 2
local session = net.newWebRtcSession({iceServers = {{urls = {'stun:stun.example.com'}}}})
local peer = session:addPeer('member', player)

-- The same server carries the signals between the players, so the session connects once the socket is open.
local socket = net.connectWebSocket('wss://play.example.com/signals')
socket:on('connected', function()
    for _, other in ipairs(players) do
        if other > player then
            session:connect(other)
        end
    end
end)
socket:on('message', function(text)
    local message = json.decode(text)
    session:signal(message.from, message.signal)
end)

local Scene = {}

function Scene:update(dt)
    for _, item in ipairs(session:receive()) do
        if item.kind == 'signal' then
            socket:send(json.encode({to = item.player, signal = item.text}))
        end
    end

    for _, event in ipairs(peer:receive()) do
        -- The same events as on the local network.
    end
end

return Scene
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/WebRtcSession.hpp"

haylen::net::NetPlugin& plugin = engine.getService<haylen::net::NetPlugin>();
const std::shared_ptr<haylen::net::WebRtcSession> session = plugin.createWebRtcSession({.iceServers = {{.urls = {"stun:stun.example.com"}}}});
haylen::net::Peer peer = session->addPeer(haylen::net::Peer::Role::Member, 1);
session->connect(2);
```

### A connection that does not open

The other player may have closed the game, or the networks may let nothing through. A WebRTC session and a direct session end such a connection by themselves and tell it once, as an item of `receive` with the kind `failed`. Its code is `timeout` when the other player answered no signal within `signalTimeout` seconds, 15 by default, and `failed` when no way opened. The app then does one of these:

- It tries again with `connect`. Every attempt has a number that its signals carry, so a late signal of an earlier attempt disturbs no later one. Both players may try again at the same time, and one connection comes out of it.
- It gives up and does nothing. The session forgot the player, and it still answers when that player connects later.

```lua
local tries = {}

local function readSession(session, socket)
    for _, item in ipairs(session:receive()) do
        if item.kind == 'signal' then
            socket:send(json.encode({to = item.player, signal = item.text}))
        elseif (tries[item.player] or 0) < 2 then
            tries[item.player] = (tries[item.player] or 0) + 1
            session:connect(item.player)
        else
            print('Player ' .. item.player .. ' is out of reach: ' .. item.message)
        end
    end
end
```

A connection that opened never ends with `failed`. When it breaks, such as when a friend closes the laptop in the middle of a match, the peer hears that the player left, and the app tries again the same way, with `connect`. A direct session notices the silence after its `timeout`, 5 seconds by default, and WebRTC after at most about 30 seconds, which no option changes. A game that must know sooner sends a small message a few times in a second and counts the time since the last one it got.

### The connections of each platform

The session connects through the service `haylen.platform.PeerConnections` of the plugin contract. The runtime of the web provides it with the `RTCPeerConnection` of the page, which also serves the worker that runs the engine in the Worker mode. The other platforms get it from the optional plugin `haylen.net.webrtc` of the engine, which runs the data channels with libdatachannel over the OpenSSL that Varn builds. An app that opens no WebRTC session removes the plugin in the `engine` section of `haylen.json`, so its binary holds none of that library, and a port that provides the service itself removes it too. The events of every connection reach the engine at the next frame, also in an app that redraws on change. The round trip of `stats` is the one that the browser or the library measures, and its loss is `0`, since the reliable channels send again what was lost.

Both sides follow the same rules, with a few limits to know:

- A native app reaches a TURN server over UDP alone, while a browser also reaches one over TCP and TLS. Give the session an address over UDP, such as `turn:turn.example.com:3478`, next to the others. A session that names no TURN server over UDP logs a warning on a native app and connects without a relay.
- The players learn only the public addresses of each other, which the STUN servers in `iceServers` find. With `localAddresses = true` the signals also name the addresses of a player inside its own network, such as `192.168.1.20`, and the session connects to such addresses of the other players. A match between devices of one network needs it on every player, and so does a session without a STUN server. Whoever receives the signals then learns those addresses. The peers of a [lobby](#the-lobby-server) take the same option in `net.connectLobbies`.
- A browser hides the local addresses of its device behind random names that end in `.local`, unless the person let the page use the microphone or the camera. The signals carry these names in every session, since they say nothing about the network. A native app that cannot look such a name up reaches the page only through its own address, so a page and an app of one network find each other surely when the app sets `localAddresses`, unless the network keeps its devices apart.
- The systems that guard the local network guard these connections too, so an app that plays with the devices around it declares what [the permission to reach the local network](networking.md#permission-to-reach-the-local-network) lists.

The tests `WebRtcConnectionsTest` run the suites `PeerContractTest` and `PeerMembersContractTest` on sessions whose connections run over the sockets of the machine, and the [match check](../tools/testing.md#the-match-check-of-the-web) of the web plays a match between a page and the headless player.

## WebTransport

A WebTransport session connects the player of a page or of a native app to the server of a session over HTTP/3, which brings messages that may be lost to the browser, where no UDP socket opens. A WebSocket delivers everything in order, so one lost packet holds back every message after it, while a datagram of WebTransport arrives on its own or never. The session holds the client peer of its player, so a match runs on it as it runs on the other peers. The server gives the player its ID as it joins, in the same greeting as [over a WebSocket](#websocket-sessions), whose messages are the first ones of the ordered stream. With the option `reconnect`, a player whose connection was lost [comes back](#a-player-that-comes-back) as the same one.

Once the session is ready, it opens two bidirectional streams: the first carries the messages of `reliableOrdered`, and the second those of `reliableUnordered`, so they never wait for the first. The messages of `unreliable` travel in datagrams, one message in each. Every message has the form of `MessageFraming`, so a server reads the channel of each from its first byte, whatever carried it. The largest message is 256 KiB on the reliable channels and the room of a datagram that the browser reports, less the channel byte, on the unreliable one. A larger unreliable message fails with a sentence that says to send it on a reliable channel, since a datagram is never split.

```lua
local net = require('haylen.net')

local session = net.newWebTransportSession({url = 'https://play.example.com/match', reconnect = true})
local peer = session:addPeer()
local joined = false
local Scene = {}

function Scene:update(dt)
    for _, item in ipairs(session:receive()) do
        print(item.kind .. ': ' .. item.message)
    end

    -- The server joins once it welcomed the player and leaves once the connection ends.
    for _, event in ipairs(peer:receive()) do
        if event.kind == 'joined' then
            joined = true
        elseif event.kind == 'left' then
            joined = false
        end
    end

    if joined then
        peer:send(1, net.encodeMessagePack({x = 4, y = 2}), {channel = 'unreliable'})
    end
end

return Scene
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/WebTransportSession.hpp"

haylen::net::NetPlugin& plugin = engine.getService<haylen::net::NetPlugin>();
const std::shared_ptr<haylen::net::WebTransportSession> session = plugin.createWebTransportSession({.url = "https://play.example.com/match", .reconnect = {.enabled = true}});
haylen::net::Peer peer = session->addPeer();
```

The session connects through the service `haylen.platform.WebTransports` of the plugin contract. The runtime of the web provides it with the `WebTransport` of the browser, on the page and in the worker of the Worker mode, since browsers offer WebTransport to workers too, and its events reach the engine at the next frame. The other platforms get it from the plugin `haylen.net.quic` of the engine, whose client runs each session on a QUIC connection of its own, through ngtcp2, with the TLS of the OpenSSL that Varn builds. It speaks the drafts 02 and 07 of WebTransport over HTTP/3 and picks the newer one that the server announces, so it reaches the servers that browsers reach. It looks up the name of the server on the event loop of the engine, takes the first address that the name has and reads, sends and runs the timers of QUIC at the start of every frame, also in an app that redraws on change, and sends what the frame wrote at its end. A port that provides the service itself removes the plugin `haylen.net.quic` in the `engine` section of `haylen.json`. A server for development with a certificate that no authority signed is reached through the SHA-256 hashes of its certificates in `serverCertificateHashes`, and every other server through the certificate authorities of the system. The round trip of `stats` is the one that the browser or QUIC measures, `0` in a browser that measures none, such as Chrome, and its loss is `0`, since a lost datagram leaves no trace. The tests `WebTransportSessionTest` run the suite `PeerContractTest` on a session whose server and connections a double carries in memory.

The session is one use of a WebTransport connection, whose streams and datagrams an app also takes whole through [`net.connectWebTransport`](networking.md#webtransport), such as for the protocol of a server that is no server of Haylen. The service hands both the same connections, `haylen.platform.WebTransportConnection`, which open any number of streams.

| Browser | WebTransport |
| --- | --- |
| Chrome, Edge and the other browsers of Chromium | Yes |
| Firefox | Yes |
| Safari on macOS, iOS and iPadOS | Yes, from version 26.4 |

### The WebTransport server

A `WebTransportServer` is the server of a session for the WebTransport sessions of every platform, the pages of browsers included, which a dedicated server or an app on a desktop or a device opens. It listens on a UDP port while it holds its peer, the server of the session with the ID `1`, and every client that greets it joins the peer as the next ID from `2` up, which both sides use. Like the WebSocket server, it holds the place of a player whose connection was lost for its `resumeWindow`. The server reads the messages of each client in the form of `MessageFraming`, the first stream of its session for `reliableOrdered`, the second for `reliableUnordered` and its datagrams for `unreliable`, and its peer answers on the same streams. The largest message of the reliable channels is the `maxMessageSize` of its options, up to 256 KiB, and the largest unreliable message is the room of the smallest datagram of its clients, less the channel byte. That bound holds for what the server sends. Each side measures the room of its own datagrams, so the server and its clients take a datagram of any size.

A server that the internet reaches names the PEM files of a certificate that an authority signed in `certificateFile` and `keyFile`. Only with `certificate = 'development'` does the server make a certificate for development of `localhost`, `127.0.0.1` and `::1` with a key of P-256, which lasts ten days, so browsers take it through its hash, and `certificateHash` gives that hash for the `serverCertificateHashes` of its clients. Without either the server raises an error, so no server ships with a certificate for development by mistake. The server reads its socket, runs the timers of its connections and sends what waits at the start of every frame, and sends what the frame wrote at its end. It holds at most the `maxConnections` of its options at once, 1024 by default, and lets the first packets of new clients go beyond them. Its `receive` gives the failures of its socket, such as a port that another program holds.

Either side ends a connection after 30 seconds without a packet of the other one, such as when a player loses the network. The server and the clients of native apps therefore ask for a sign of life after 10 seconds of silence, so a match in which nobody has anything to say lasts, and the option `keepAlive` of each one changes that time, such as for a server of others that ends a silent connection sooner, or turns it off with `0`. The page of a browser has no such setting, and the server keeps its session.

```lua
local net = require('haylen.net')

local server = net.newWebTransportServer({host = '0.0.0.0', port = 4433, certificate = 'development'})
local peer = server:addPeer()
print('Trust ' .. server.certificateHash .. ' on port ' .. server.port .. '.')

local Scene = {}

function Scene:update(dt)
    for _, item in ipairs(server:receive()) do
        print('The server failed: ' .. item.message)
    end

    for _, event in ipairs(peer:receive()) do
        if event.kind == 'received' then
            peer:send(event.player, event.data, {channel = event.channel})
        end
    end
end

return Scene
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/WebTransportServer.hpp"

haylen::net::NetPlugin& plugin = engine.getService<haylen::net::NetPlugin>();
const std::shared_ptr<haylen::net::WebTransportServer> server = plugin.createWebTransportServer({.host = "0.0.0.0", .port = 4433, .certificate = haylen::net::WebTransportServer::Certificate::Development});
haylen::net::Peer peer = server->addPeer();
```

A build without QUIC, such as the page of a browser, opens no WebTransport server, and `addPeer` raises the error of a platform without QUIC. The tests `WebTransportServerTest` run the suite `PeerContractTest` on a server and its clients on the loopback address of the machine, over the WebTransport client of the engine, and check a client that trusts another certificate, a client beyond `maxConnections`, the options that name no certificate and the close of the server. The [match check](../tools/testing.md#the-match-check-of-the-web) of the web plays a match between a page and a server in the headless player.

### The fallback over WebSocket

A browser without WebTransport offers the app no WebTransport client, so a session there connects only through its fallback. The option `fallbackUrl` names the `ws://` or `wss://` address of a `WebSocketServer` of the same session, and on a platform without a WebTransport client the session reaches it through a WebSocket of the plugin. The messages keep the form of `MessageFraming`, so the server reads them as it reads those of WebTransport. A WebSocket delivers every message once and in order, so the channel `unreliable` travels as a reliable one, and its first event, `fallback`, says so with a sentence. The welcome of the WebSocket server names the IDs of the player and of the server, which the peer reports once it joined. A session without `fallbackUrl` on such a platform raises the error of a platform without a WebTransport client.

```lua
local net = require('haylen.net')

local session = net.newWebTransportSession({url = 'https://play.example.com/match', fallbackUrl = 'wss://play.example.com/socket'})
local peer = session:addPeer(2)

for _, item in ipairs(session:receive()) do
    if item.kind == 'fallback' then
        print(item.message)
    end
end
```

The tests `WebTransportSessionTest` connect a session without a WebTransport client to a `WebSocketServer` of the machine and check the welcome, a message of the channel `unreliable` and the close of the server.

## Threads and the path of a message

Every peer and every transport of the engine works on the frame thread, and no call of a peer blocks it. A message of the local network is a copy in the memory of the network, which `advance` moves to the peer it goes to. Once the buffers of the network have grown to the size of a step, a send, a step and a receive allocate nothing.

A WebSocket of the engine, the WebSocket server, the UDP and direct sessions and the QUIC connections of WebTransport run on the sockets of the event loop of the engine on the desktops, iOS, iPadOS, tvOS, visionOS, Mac Catalyst and Android. The poll of the event loop at the start of each frame reads and writes the bytes and delivers the events on the frame thread. In the browser, the WebSocket of the page carries the bytes through the service `haylen.platform.WebSockets` of the plugin contract, in the worker that runs the engine in the Worker mode of the web, and its events reach the engine at the next frame.

## A client that does not keep up

A server meets strangers. One may connect and read nothing, and another may open a connection and never join. No client raises an error in the code of a server or takes its memory without a bound, on the servers of WebSockets, of WebTransport and of UDP alike:

- **A client that takes no messages leaves.** The server keeps the reliable messages that a client is slow to take. Once more than 16 MiB wait for one client, the next message to it ends its connection. The peer hears `left`, and the log names the player and the reason. A player on a bad line meets the same bound, but a game that still plays never comes near it: 16 MiB are more than a minute of a line of 2 megabits in a second.
- **A client that is gone leaves.** The server notices it by the option `keepAlive`, or by the option `timeout` of a UDP session.
- **A client that never joins goes.** A WebTransport server lets go of a client that did not open the streams of its session within 10 seconds, and a WebSocket server of one that did not send its request within 30. A UDP server keeps nothing of a client before it joins.
- **A flood of first datagrams keeps no player out.** The first datagram of a WebTransport client may carry the address of somebody else. So clients that have not confirmed their address yet take at most half of the free places of the server. Past that, the server keeps nothing of a new client and answers with the Retry packet of QUIC. The client sends its first datagram again with the token of that packet, which only its real address receives, and takes a place then. This costs the client one round trip, and the app sees nothing of it.
- **The option `maxConnections` bounds the clients at once.** Set it to the players that the match takes, and a few more for those who join again.

The client of a UDP session that sends faster than its server takes gets the code `busy` instead, since that app can wait and send again.

## What each platform carries

| Transport | Desktops | iOS, iPadOS, tvOS, visionOS and Mac Catalyst | Android | Web |
| --- | --- | --- | --- | --- |
| Local network | Yes | Yes | Yes | Yes |
| Direct session | Yes | Yes | Yes | No, since browsers open no UDP socket |
| WebRTC session | Yes, through the plugin `haylen.net.webrtc` | Yes, through the plugin `haylen.net.webrtc` | Yes, through the plugin `haylen.net.webrtc` | Yes, through the `RTCPeerConnection` of the page |
| WebTransport session | Server and client, through QUIC | Server and client, through QUIC | Server and client, through QUIC | Client alone, through the `WebTransport` of the browser, since a page cannot accept connections |
| WebSocket client | Yes | Yes | Yes | Yes, through the WebSocket of the page |
| WebSocket session | Server and client | Server and client | Server and client | Client alone, since a page cannot accept connections |
| UDP session | Server and client | Server and client | Server and client | No, since browsers open no UDP socket |
| HTTP client | Yes | Yes, through `NSURLSession` | Yes, through `HttpURLConnection` | Yes, through `fetch` of the page |
| TCP and UDP sockets | Yes | Yes | Yes | No, since browsers open no raw sockets |
| HTTP and WebSocket servers | Yes | Yes | Yes | No, since a page cannot accept connections |

The [networking guide](networking.md#what-each-platform-offers) explains each limit of the browser, of Android and of Apple platforms.

## A peer of a plugin

A peer is the interface `haylen.net.Peer` of the [plugin contract](../reference/contract.md), so a plugin of any language that calls C brings a peer of its own transport, such as the network of a store or a relay of a cloud service. A C++ plugin derives from `net::PeerProvider` and hands its peers as a `PeerClient`, which `net::Peer` holds. Its peer follows the contract of the interface:

- Every call comes on the frame thread and never blocks it.
- `send` fails for a player that the peer does not reach and for a message larger than the largest one of its channel, and it delivers by the rules of the channel.
- `receive` writes every event that arrived since the last call, in the order they arrived, and the bytes of a message stay valid while the sink runs.
- `disconnect` makes both sides hear that the other left, and `release` makes every player that the peer reached hear it leave, and no call reaches the peer after it.

```cpp
#include "haylen/net/PeerProvider.hpp"

class StorePeer final : public haylen::net::PeerProvider {
  public:
    std::uint32_t getLocalPlayer() noexcept override;
    haylen::net::PeerClient::Role getRole() noexcept override;
    std::uint64_t getMaxMessageSize(haylen::net::PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t player, haylen::net::PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink events) noexcept override;
    haylen::net::PeerClient::Stats getStats(std::uint32_t player) override;
    void disconnect(std::uint32_t player) override;
    void release() noexcept override;
};
```

Every transport of the engine carries the messages of a peer in one form, `net::MessageFraming`, which a plugin uses for its own transport too, so two transports that carry the same bytes, such as a WebSocket and a stream of WebTransport, reach the same server. On a stream, which carries bytes without bounds, a message is an unsigned LEB128 length of its bytes, a channel byte and its bytes. In a packet, which keeps the bounds of what was sent, such as a datagram or a WebSocket message, a message is a channel byte and its bytes. The channel byte is the value of `Peer::Channel`: `0` for `reliableOrdered`, `1` for `reliableUnordered` and `2` for `unreliable`. A reader refuses a length past 64 bits, a message larger than the largest one of the peer and an unknown channel with `MessageFraming::Error`, and the transport closes that connection.

<!-- example
void example(const std::vector<std::byte>& data, const std::vector<std::byte>& arrived)
-->
```cpp
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/WebRtcSession.hpp"

std::vector<std::byte> stream;
haylen::net::MessageFraming::writeStream(stream, haylen::net::Peer::Channel::ReliableOrdered, data);

haylen::net::MessageFraming::StreamReader reader(haylen::net::WebRtcSession::kMaxReliableSize);
reader.append(arrived);
haylen::net::MessageFraming::Message message;
while (reader.next(message)) {
    // The message lives until the reader changes.
}
```

The suite `PeerContractTest` of `engine/tests/net/PeerContractTests.cpp` checks these rules on any peer: joins, the delivery of each channel under loss, the refusals, the leaves and the counts of bytes. A transport runs it through a `PeerHarness` of `engine/tests/net/PeerHarness.hpp`, which starts its sessions, lets its transport carry what was sent for one step and waits for the events. A transport whose peers also join as members runs the suite `PeerMembersContractTest` too, through a `PeerMembersHarness`. The tests of the local network instantiate both in `engine/tests/net/LocalNetworkTests.cpp`, and a plugin compiles the suites into its own test program with a harness of its peer the same way.

## The clock of a match

A match runs its simulation in fixed steps, such as 60 in a second, apart from the frames of the app, so a phone at 120 hertz and a laptop at 60 hertz run the same steps. The players also agree on the number of each step, since the commands of a player and the state of the server name the step they belong to. `net::MatchClock`, `haylen.MatchClock` in Lua, does both and needs no transport of its own, so it works on every peer.

- The authority of the match, such as the server or the host of a match between peers, advances its clock with the time of each frame and runs the steps that `advance` answers.
- Every other player advances its clock the same way, sends the time of its clock in a ping every few frames and hands the answer, the time it sent and the precise step of the authority, to `addSample`.
- The clock of a player estimates where the authority is now from the answer with the shortest round trip among the latest ones, since it waited least in queues, and adds half that round trip. A server that fell behind and dropped steps answers steps that no older answer allows, so the clock lets go of the older answers once none of the latest eighth agrees with them, which are two of the 16 answers that it reads.
- A small gap to that step changes the speed of the clock by at most `maxSpeedChange`, so the steps of a player never jump while it catches up or waits. A larger gap, such as after a server that stood still for a moment, closes at up to half or one and a half times the speed, in about two seconds, since the commands of the player come too early or too late until then. A gap beyond `maxDrift` moves the clock to the step at once, which `resyncCount` counts, and the app then takes the state of the authority again.
- A frame that runs longer than `maxSteps` steps drops the rest, on every player. The clock closes that gap by its speed, so what the screen shows of the others at `getStep` never jumps, while `getInputStep` counts from the step where the authority is, so the next command already names a step that the authority has not run.
- The option `lead` keeps a player ahead of the authority by some steps, as a client that predicts its own moves does, so its commands reach the server before the server runs their step.

The input of a player waits some steps before the simulation applies it, so the commands of every player of a match between peers arrive before their step runs. The delay is half the round trip and twice the jitter, counted in steps, within `minInputDelay` and `maxInputDelay`, so it grows on a slow network and shrinks on a fast one, and equal bounds keep it fixed. An answer that took far longer than the middle one, more than twice its time and 50 milliseconds more, waited for a server that stood still, so it counts for neither and the delay stays as the network needs it. A game that rolls back takes a small delay to roll back fewer steps, and a game that waits for every input takes a delay that covers the whole latency.

The round trip does not tell how long the frames of a slow machine hold its commands back. At 10 frames in a second, a command waits a tenth of a second for its frame, while its pings look as fast as those of any other player. So a server tells each player how early its commands arrive, and the player hands that margin to `addArrival`. A late command raises the delay at once by the steps it was late, at most `maxInputRise`, and the delay keeps it until `calmTime` passed without a late one, so it does not swing. Then it gives one step back, and one more in each half second while every command arrives two steps early or more, so a burst of long frames is forgotten within seconds and the player never slows down visibly. A fast machine hears of no late command and pays nothing, and a clock that hears no margins keeps the delay of its samples. On a Wi-Fi network, a player at 10 frames in a second loses less than one command in a hundred this way. A machine that stands still for half of its time still loses about one in seven, since no delay brings back the commands of the time it stood.

A player that predicts its own moves runs every step up to `getInputStep` in each frame. After a long frame it therefore plays all the steps that passed at once, with the command that the person holds, and its own character ends where the server puts it. Bound the steps of one frame in the game, such as at half a second, and take the state of the server beyond them.

<!-- example
#include "haylen/net/CommandHistory.hpp"
extern haylen::net::CommandHistory commands;
extern std::uint32_t player;
extern std::uint32_t nextInput;
struct Match {
    void update(double seconds);
    void simulate(std::uint32_t step);
    std::vector<std::byte> readInput();
};
-->
```cpp
#include "haylen/net/MatchClock.hpp"

haylen::net::MatchClock matchClock({.stepRate = 60.0, .minInputDelay = 1, .maxInputDelay = 6});

void Match::update(double seconds) {
    const std::uint32_t steps = matchClock.advance(seconds);
    for (std::uint32_t index = 0; index < steps; ++index) {
        simulate(matchClock.getStep() - steps + index + 1);
    }

    // One frame may pass several steps, and each one takes the input that the player holds now.
    for (; nextInput <= matchClock.getInputStep(); ++nextInput) {
        commands.add(player, nextInput, readInput());
    }
}
```

A clock allocates nothing once its window of samples is full. The tests `MatchClockTest` play a server and a client over a `LocalNetwork` with latency and jitter, at frames of uneven length, and check that the client stays within one step of the server, ahead by its lead, with an input delay that follows the round trip, and that the commands of machines with slow and uneven frames reach the server in time.

## The pieces of a network model

A network model decides how the players of a match share one simulation, such as a model that rolls back, a model that waits for every input or a model where a server owns the state. The engine holds no model of its own. It holds the pieces that every model builds on, so a plugin or an app writes the model that its game needs.

- The snapshots of `core::Snapshots`, `haylen.snapshots` in Lua, save the state of the simulation by the number of its step, take a step back and forget the steps that no restore needs. The state belongs to parts with names, and each part keeps its own states, so a part may hold objects in memory, such as a physics world, while a script marks plain tables of its game.
- The hash of a step joins the hashes of its parts in the order of their names. Two players that send each other the hashes of a step find a desync, and `compare` names the parts that differ, so the report points at the physics, the score or the state of a plugin.
- The command history of `net::CommandHistory`, `haylen.CommandHistory` in Lua, keeps the commands of every player by step in a window that it reserves once. A step without the command of a player predicts the newest command of that player, and a late command that differs marks the step from which the model plays again.
- The state replicator of `net::StateReplicator`, `haylen.StateReplicator` in Lua, shares the state of the objects of an authority with every other player, as [replicated state](#replicated-state) describes.
- The timers and the tweens of the simulation run on schedulers of their own, `core::TimerScheduler` and `core::TweenScheduler` with `advance`, or `timer.newScheduler` and `tween.newScheduler` in Lua, which count the seconds of each step instead of the frames. Each scheduler joins the snapshots as a part, so a restore brings back the timers and the tweens of a step with the values the tweens started from. The simulation uses the timers and tweens of its schedulers, while what only shows it, such as the HUD, the camera and the effects, keeps the timers and tweens of the frames, since the frames of two players never match.
- The objects of the simulation that keep their own state join the snapshots as parts the same way: a physics world of 2D or 3D saves every body, contact and joint with every setting that the game changes, such as a shape, a mass, a material, a filter or a motor, its contact rules and every helper, such as a vehicle, a character, a grabber, a force field, a fluid of 2D or an articulation of 3D, exact to the bit, the animators of 2D and 3D save the clips, times, fades and weights of their layers, and the node trees of 2D and 3D save every node with its key, its place in the hierarchy, its local state and the properties of its components, so the nodes that the steps add again take the same keys.
- While the model plays steps again, it marks them through `setResimulating`. The engine publishes `Snapshots::ResimulationChanged`, and the audio plugin holds the plays of sounds until the steps catch up, so a jump sounds once. The bursts of 2D and 3D emitters wait the same way. A plugin with other effects that cannot be taken back listens to the same event.

A model that rolls back runs this loop in every step of its [clock](#the-clock-of-a-match). It saves the state before each step, so a restore of a step plays it from its start, and it forgets the steps that every player confirmed.

```lua
local net = require('haylen.net')
local snapshots = require('haylen.snapshots')

local Model = {}
Model.__index = Model

function Model.new(game, players)
    local self = setmetatable({game = game, step = 0}, Model)
    self.commands = net.newCommandHistory({players = players, steps = 120, commandSize = 2})
    snapshots.addTable('game', game.state)
    snapshots.save(0)
    return self
end

function Model:run(step)
    local inputs = {}
    for player = 1, self.commands.players do
        inputs[player] = self.commands:get(player, step)
    end

    self.game:step(inputs)
    snapshots.save(step + 1)
end

function Model:advance()
    local mismatch = self.commands:takeMismatch()
    if mismatch then
        snapshots.restore(mismatch)
        snapshots.setResimulating(true)
        for again = mismatch, self.step - 1 do
            self:run(again)
        end
        snapshots.setResimulating(false)
    end

    self:run(self.step)
    self.step = self.step + 1
    snapshots.discard(self.commands.unconfirmedStep)
end

return Model
```

The commands of the local player go into the history and over the network with the step of [`clock.inputStep`](../lua-api/net.md#clockinputstep), and the commands of the other players go into the history as they arrive, in any order. The players send each other the hash of a confirmed step from time to time, and a hash that differs runs `compare` on the hashes of its parts.

A C++ plugin adds its parts through `Engine::getSnapshots`, and a plugin of any language through the registry `haylen.core.Snapshots` of the plugin contract, whose `SnapshotPart` saves, restores and discards the states of one part. Each part ends with its owner. An app that runs one more simulation, such as each player of a match that a test plays inside it, keeps its states apart in a `core::Snapshots(engine.getEvents())` of its own, or in [`snapshots.newSnapshots`](../lua-api/snapshots.md#snapshotsnewsnapshotsoptions) in Lua.

<!-- example
class ScorePart;
extern ScorePart part;
extern haylen::core::Connection scores;
struct MatchPlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include <cstdint>
#include <map>

#include "haylen/core/Engine.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/Snapshots.hpp"

class ScorePart final : public haylen::core::SnapshotPartProvider {
  public:
    std::uint64_t save(std::uint64_t step) override {
        saved[step] = score;
        return static_cast<std::uint64_t>(score);
    }

    void restore(std::uint64_t step) override {
        score = saved.at(step);
    }

    void discard(std::uint64_t before) noexcept override {
        saved.erase(saved.begin(), saved.lower_bound(before));
    }

    std::int64_t score = 0;

  private:
    std::map<std::uint64_t, std::int64_t> saved;
};

void MatchPlugin::start(haylen::core::Engine& engine) {
    scores = engine.getSnapshots().add("score", part.getClient(), getLifetime());
}
```

An object that copies its whole state into a value, such as a timer scheduler, a tween scheduler or a world of physics, joins through `core::StatePart` instead of a class of its own. The object declares a `State` and three methods: `save(State&) const` fills a state, `restore(const State&)` takes it back and `computeStateHash() const` mixes every field into a `core::Fnv1a<std::uint64_t>` in a fixed order, with floats by their bits. The part keeps one state for each step and reuses the states of the discarded steps, so it allocates nothing once every state grew. The Lua binding of such an object calls `lua::SnapshotSubjects::add<T>` when it installs, and `snapshots.add` then takes the object itself. A binding whose part keeps more than the object, such as a tree of nodes that also keeps the `data` tables of its nodes, hands `add<T>` the function that makes its part. A binding whose objects hold the fields of a [replicated state](#replicated-state), or are handed to other parts of the engine by their registered type, calls `lua::RegisteredObjects::add<T>` the same way.

<!-- example
extern haylen::core::Connection timersConnection;
struct MatchPlugin {
    void start(haylen::core::Engine& engine);
    void step();
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TimerScheduler.hpp"

haylen::core::TimerScheduler timers;
haylen::core::StatePart<haylen::core::TimerScheduler> timersPart(timers);

void MatchPlugin::start(haylen::core::Engine& engine) {
    timersConnection = engine.getSnapshots().add("timers", timersPart.getClient(), getLifetime());
}

void MatchPlugin::step() {
    timers.advance(1.0F / 60.0F);
}
```

#### The snapshots of a closed model

A network model that ships as a plugin of any language, such as a closed one, saves the objects of the engine through the plugin contract. The services that hold such an object make its part with `makeSnapshotPart`: `haylen.physics2d.Worlds2D` and `haylen.physics3d.Worlds3D` the part of a physics world, `haylen.nodes.Trees` the part of a tree of nodes, and `haylen.animation2d.Animators2D` and `haylen.animation3d.Animators3D` the part of an animator. A part stays until its owner ends, so the plugin adds it to the snapshots under the same owner. What a plugin counts and draws at random by itself joins as a `SnapshotPart` of its own.

No physics world moves by itself. The model steps it with `step` of `Worlds2D` or `Worlds3D`, the first time and again after a restore, always by the same seconds.

The parts join `haylen.core.Snapshots`, which hold the one simulation of an ordinary game, or a store of `haylen.core.SnapshotStores`, which a plugin makes for one more simulation, such as a bot that tries its moves ahead. This function of C saves a 3D physics world in a store before a step and takes it back:

```c
static HaylenResult tryStep(const BotState* state, HaylenHandle world, HaylenOwner owner, HaylenError* error) {
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds.table;
    const HaylenCoreSnapshotStoresTable* stores = (const HaylenCoreSnapshotStoresTable*)state->stores.table;
    const HaylenString name = {"physics", 7};
    HaylenCoreSnapshotStoresOptions options = {0};
    HaylenObject part;
    HaylenHandle store = 0;
    HaylenHandle added = 0;
    uint64_t hash = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    options.header.type = HAYLEN_CORE_SNAPSHOT_STORES_OPTIONS_TYPE;
    result = stores->create(state->stores.self, owner, &options, &store, error);
    if (result == HAYLEN_RESULT_OK) {
        result = worlds->makeSnapshotPart(state->worlds.self, world, owner, &part, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = stores->add(state->stores.self, store, name, part, owner, &added, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = stores->save(state->stores.self, store, 0, &hash, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = worlds->step(state->worlds.self, world, 1.0F / 60.0F, error);
    }

    return result == HAYLEN_RESULT_OK ? stores->restore(state->stores.self, store, 0, error) : result;
}
```

The tests `SnapshotsTest` and `CommandHistoryTest` roll two machines back with commands that arrive late and reach the same hash on both, the tests `TimerSchedulerTest` and `TweenSchedulerTest` bring back the timers and the tweens of a step, and the Lua tests check that the steps that play again hold their sounds and that a generator of random numbers draws the same numbers after a restore.

## Replicated state

In a match where one player decides, such as a dedicated server, the authority runs the simulation and every other player sees its state. `net::StateReplicator`, `haylen.StateReplicator` in Lua, keeps that state the same for everyone over unreliable messages. It is a piece as the clock and the command history are: it makes and reads packets as bytes, and the model that uses it decides the steps, the peer and the messages around them.

- A type of objects, such as a soldier or a door, has fields with a kind, a range and a precision, so a position within one kilometer at one centimeter takes 17 bits for each axis instead of 32. A field also says who receives it, such as an ammunition that only its owner sees, and who writes it, such as the aim that the owner of a soldier sends to the authority.
- The authority captures the fields of every object once in a step, and each packet holds an object as the difference to the last state that its player confirmed. A lost packet needs no repeat, since the next one holds the newest state against the last confirmed one, so a loss never delays what comes after it.
- An object appears and leaves by itself. A player that joins in the middle of a match confirmed nothing yet, so its first packets hold every object whole.
- A player receives only what concerns it. An object has groups, such as the room it stands in, and a radius around the viewpoint of the player, with a margin of a tenth before an object that it shows leaves, so one that walks along the edge never flickers.
- A player on a slow network takes a bound of bytes in a step. The changes that do not fit wait, and they travel by the priority of the object, its nearness and the time it waited, so a near soldier moves smoothly while a far one moves in larger steps and none is forgotten.
- A player that confirms nothing keeps its place. The page of a hidden browser tab and an app under a full-screen ad keep their connection, but run no step. After 300 steps without a confirmation, which are 5 seconds at 60 steps in a second, the authority sends that player no state, only an empty packet every 20 steps that asks whether it is back. Once it confirms one, it gets the state of that moment: what was added meanwhile arrives whole, what was removed leaves, and what changed takes its newest values at once, without the way it took to get there. The authority drops nobody for this, so a match that wants such a player to go disconnects it by a rule of its own.
- A player shows the state some steps in the past, between two states that arrived, so movement is smooth although the packets are not. When the next state is late, a moving value goes on at its speed for up to `extrapolation` steps and then waits.

Every player runs the same steps. In each one it reads the packets that arrived, captures its step and sends the packets that `write` returns, and `update` shows a time. The authority first shows the values that the owners wrote, runs its simulation and then captures. An object that stopped sends its last state again after three steps, which tells a rest from a loss, so a view that lags the newest state by the jitter of the network and about three steps never overshoots.

The fields live where the game already keeps them. `bind` hands the fields of an object to a node, a body or any object of a registered type, whose properties have the names of the fields, or to a table of Lua. The capture then reads them and the update writes them in one call for the whole match, never one for each object.

```lua
local net = require('haylen.net')

local types = {
    {
        name = 'soldier',
        position = 'position',
        radius = 80,
        fields = {
            {name = 'position', kind = 'vec3', min = -500, max = 500, precision = 0.01, interpolate = true, snapDistance = 5},
            {name = 'health', kind = 'integer', min = 0, max = 100, initial = 100, notify = true},
            {name = 'ammunition', kind = 'integer', min = 0, max = 999, audience = 'owner'},
        },
    },
}

-- On the server, for a player that joined in any step of the match.
local state = net.newStateReplicator({types = types, authority = true})
state:addPlayer(player, {bytesPerStep = 400})
local soldier = state:addObject('soldier', {owner = player})
state:bind(soldier, node, {'position'})
state:setViewpoint(player, node.position)

-- On the player, which shows the state six steps behind.
for _, event in ipairs(view:update(clock.preciseStep - 6)) do
    if event.kind == 'created' then
        view:bind(event.object, tree:add({name = event.type}), {'position'})
    end
end
```

<!-- example
struct Match {
    std::vector<std::uint32_t> players;
    haylen::net::StateSchema describe();
    void send(haylen::net::StateReplicator& state, haylen::net::Peer& peer, std::uint64_t step);
};
-->
```cpp
#include "haylen/net/Peer.hpp"
#include "haylen/net/StateReplicator.hpp"

using haylen::net::StateReplicator;
using haylen::net::StateSchema;

StateSchema Match::describe() {
    StateSchema schema;
    schema.add({
        .name = "soldier",
        .fields = {
            {.name = "position", .kind = StateSchema::FieldKind::Vec3, .min = -500.0, .max = 500.0, .precision = 0.01, .interpolate = true, .snapDistance = 5.0},
            {.name = "health", .kind = StateSchema::FieldKind::Integer, .min = 0.0, .max = 100.0, .notify = true},
        },
        .position = "position",
        .radius = 80.0,
    });
    return schema;
}

void Match::send(StateReplicator& state, haylen::net::Peer& peer, std::uint64_t step) {
    state.capture(step);
    for (const std::uint32_t player : players) {
        for (std::span<const std::byte> packet = state.write(player); !packet.empty(); packet = state.write(player)) {
            peer.send(player, haylen::net::Peer::Channel::Unreliable, packet);
        }
    }
}
```

`getValueAt`, `state:valueAt` in Lua, looks at a time in the past, such as the place of a target in the step that a player saw when it fired, which a server that checks the shot compares with. `getNewestValue` reads the newest state that arrived, from which a client that predicts its own moves starts. An object that rests sends nothing more, so `isConfirmed`, `state:isConfirmed` in Lua, tells the server which clients hold the newest state of an object, and a client that hears it corrects an object that it moved on alone.

A match may go on after its authority left, such as when the player that hosted it closes the game. Every player that stays calls `changeAuthority`, `state:changeAuthority` in Lua, with the player that all of them agree on, such as the new owner of the lobby. That player becomes the authority and goes on from the newest state that it received, with the same objects, identifiers, owners and bound nodes. It adds each of the others with the objects that they show, which they tell it in a message, so an object that the new authority never heard of leaves their screens and every other one stays without a flicker. An object that belonged to the authority that left has no owner, and the game decides whether it goes on.

```lua
-- On every player that stays, once all of them know the new host.
local shown = state:objects()
local events = state:changeAuthority(host)
if not state.authority then
    peer:send(host, net.encodeMessagePack({shown = shown}))
end

-- On the new host, for the message of each of the others.
state:addPlayer(event.player, {objects = net.decodeMessagePack(event.data).shown})
```

The packets name the description of the types by its hash, and `getHash` lets two players compare it as they meet, since players of two versions of a game that describe their objects differently cannot read each other. A server hands every packet of a client to `read`, which checks each value against its field and refuses a damaged packet with the code `badData` without a change, and a client writes only the fields that the server lets an owner write, only on its own objects. The game still checks those values as it checks any input of a player.

The tests `StateReplicatorTest` play matches over a `LocalNetwork` with loss, late packets, limited bytes, players that join and leave and an authority that leaves, and the fuzzer `haylen-state-packet-fuzzer` hands both sides broken packets.

## Deterministic Lua

The players of a match reach the same state only when every step of the simulation computes the same on every machine. The Lua of the engine is the same on every platform, and these rules keep the code of a step the same too.

- Run the timers and the tweens of the simulation on its schedulers, as [the pieces of a network model](#the-pieces-of-a-network-model) describe.
- Draw random numbers from a generator of [`m.random(seed)`](../lua-api/math.md#mrandomseed) that joins the snapshots with `snapshots.add`, where every player gives the same `seed`, such as one that the session sent. So a restore draws the same numbers again and the state of the generator joins the hash of the step. A generator without a seed draws other numbers on every machine. The generator of `math.random` belongs to the Lua state, and no snapshot holds it.
- Read no clock of the machine, such as `os.time`, `os.clock` or `os.date`. Count the steps and the seconds of the simulation instead.
- Compute sines, cosines, arcsines, arccosines, arctangents, exponentials and powers with `m.sin`, `m.cos`, `m.asin`, `m.acos`, `m.atan2`, `m.exp` and `m.pow`, which give the same bits on every platform, while the functions of `math` call the C library of each system.
- Set the seed of the hashes of strings in `lua.hashSeed` of [`haylen.json`](../reference/haylen-json.md#lua), such as `{"lua": {"hashSeed": 1234}}`, so `pairs` visits string keys in the same order on every machine for tables that the steps build the same way. Without it, each Lua state takes a seed of its own. Keys that are tables, functions or userdata visit in the order of their memory addresses whatever the seed, so iterate those by an array with `ipairs` or a sorted list of keys instead of `pairs`.
- End what a step registered yourself, with `disconnect`, `cancel` or the end of a scene, and read no weak table in a step. The garbage collector frees a table that nothing holds at another moment on each machine, and what that table owned, such as a listener or a timer, runs until then.
- Give `table.sort` an order without ties, such as the distance and then the id, since the places of two items that compare as equal in a long table may differ between two runs.
- Mark the code of each step with [`snapshots.setSimulating`](../lua-api/snapshots.md#snapshotssetsimulatingvalue), `true` before the step runs and `false` after it.

In development, the plugin `haylen.lua.determinism-check` checks the steps that the app marks. It wraps `os.time`, `os.clock`, `os.date`, `math.random`, `math.randomseed` and `pairs`, and it warns once for each file and line of a step that calls one of them, or that runs `pairs` over a table whose keys follow memory addresses, or over string keys while `lua.hashSeed` sets no seed. A built app runs no check. An app that calls them on purpose, such as a game whose steps never meet another machine, removes the check by its id in the `remove` of the [`engine` section](../reference/haylen-json.md) of `haylen.json`.

```lua
local m = require('haylen.math')
local snapshots = require('haylen.snapshots')

local Game = {}
Game.__index = Game

function Game.new(seed)
    local self = setmetatable({random = m.random(seed), state = {units = {}}}, Game)
    snapshots.add('random', self.random)
    snapshots.addTable('game', self.state)
    return self
end

function Game:step(inputs)
    snapshots.setSimulating(true)
    for _, unit in ipairs(self.state.units) do
        unit.angle = unit.angle + inputs[unit.player].turn
        unit.x = unit.x + m.cos(unit.angle)
        unit.y = unit.y + m.sin(unit.angle)
        unit.hit = self.random:chance(0.25)
    end
    snapshots.setSimulating(false)
end

return Game
```

## Sessions of plugins

A plugin of any language opens the sessions of this guide itself, such as a closed voice chat, the matchmaking of a service or a language runtime. The service `haylen.net.Sessions` of the [plugin contract](../reference/contract.md) opens each one with a struct of its options, whose fields are those of the C++ and Lua options. A field that is `0` or empty takes the default of the engine.

| Function | Session | Roles |
| --- | --- | --- |
| `openDirect` | [Direct connections](#direct-sessions) over UDP | `server`, `client` and `member` |
| `openUdp` | [UDP](#udp-sessions) | `server` and `client` |
| `openWebRtc` | [WebRTC](#webrtc) | `server`, `client` and `member` |
| `openWebSocket` | [WebSockets](#websocket-sessions) | `server` and `client` |
| `openWebTransport` | [WebTransport](#webtransport) | `server` and `client` |

Every function answers a `haylen.net.Session`. Its `addPeer` starts the session and answers the [peer](#the-peer) that sends and receives the messages, which the plugin releases. The session itself tells what a peer does not:

- `getPort` answers the port of a server, such as the one that the system picked for the port `0`. A UDP server binds in the background, so ask for its port in each frame until it is above `0`.
- `receive` hands over the news of the session: `failed` with a code and a sentence, `closed`, `signal` and `fallback`.
- `connect` and `signal` connect the players of WebRTC and of direct sessions. The plugin carries each `signal` to the session of the other player, such as through its server.
- `getTokenData` answers the data of the [connect token](#connect-tokens) of a client, whose keys and tokens `haylen.net.ConnectTokens` makes, and `getCertificateHash` the hash of the certificate of a WebTransport server.

The function `makeKeyPair` of the service makes the static keys of a UDP server, as `net.sessionKeys` does in Lua: the server keeps the `secretKey`, and its clients take the public key as their `serverKey`.

The engine reads and writes the sessions of plugins in every frame, and its tools [measure and record](#tools-and-recordings) their peers as those of the app. A session that the platform cannot run fails with `unsupported` and a sentence that says why, such as a UDP session or a server on a page of a browser. [What each platform carries](#what-each-platform-carries) lists every case.

This plugin of C hosts a session over WebSockets and greets every player who joins. Its definition requires `HAYLEN_NET_SESSIONS_SERVICE` into `sessions`, and `voiceListen` runs in every frame:

```c
#include <string.h>

#include "haylen/contract/c/HaylenNet.h"

typedef struct Voice {
    HaylenObject sessions;
    HaylenObject session;
    HaylenObject peer;
} Voice;

static HaylenResult voiceHost(Voice* voice, HaylenError* error) {
    const HaylenNetSessionsTable* sessions = voice->sessions.table;
    HaylenNetSessionsWebSocketOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_NET_SESSIONS_WEB_SOCKET_OPTIONS_TYPE;
    options.role = HAYLEN_NET_PEER_ROLE_SERVER;
    options.port = 7400;

    HaylenResult result = sessions->openWebSocket(voice->sessions.self, &options, &voice->session, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    const HaylenNetSessionTable* session = voice->session.table;
    return session->addPeer(voice->session.self, &voice->peer, error);
}

static void voiceHear(void* user, const void* item) {
    const Voice* voice = user;
    const HaylenNetPeerTable* peer = voice->peer.table;
    const HaylenNetPeerEvent* event = item;
    const HaylenBytes welcome = {"Welcome.", 8};
    if (event->kind == HAYLEN_NET_PEER_EVENT_KIND_JOINED) {
        (void)peer->send(voice->peer.self, event->player, HAYLEN_NET_PEER_CHANNEL_RELIABLE_ORDERED, welcome, NULL);
    }
}

static void voiceListen(Voice* voice) {
    const HaylenNetPeerTable* peer = voice->peer.table;
    const HaylenSink sink = {voiceHear, voice};
    peer->receive(voice->peer.self, sink);
}

static void voiceLeave(Voice* voice) {
    ((const HaylenNetPeerTable*)voice->peer.table)->release(voice->peer.self);
    ((const HaylenNetSessionTable*)voice->session.table)->release(voice->session.self);
}
```

The tests `SessionsServiceTest` play a party of a plugin of C, whose server and client pass a message each way over UDP and over WebSockets on one machine.

## Shared peers

The app and its plugins share a peer by a name, such as `my-game.Match`, through the service `haylen.net.Peers`. So the app opens the session and a plugin plays over it, such as one that rolls a match back. It works in the other direction too: a plugin shares the peer of its store, and the app plays over it. The name starts with the id of the plugin or a word of the app, followed by a dot.

```lua
local net = require('haylen.net')

-- The app shares the peer of its session with a plugin.
local socket = net.connectWebSocket('wss://play.example.com')
local peer = socket:addPeer()
net.addSharedPeer('my-game.Match', peer)

-- The app plays over a peer that a plugin shares, once there is one.
local match = net.findSharedPeer('store-network.Match')
```

<!-- example
#include "haylen/net/WebSocketServer.hpp"
void example(haylen::core::Engine& engine, const std::shared_ptr<haylen::net::WebSocketServer>& session, std::span<const std::byte> message)
-->
```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/PeerWatch.hpp"

haylen::net::NetPlugin& net = engine.getService<haylen::net::NetPlugin>();
haylen::net::Peer peer = net.getPeerWatch().watch(session->addPeer());
net.addSharedPeer("my-game.Match", peer);

if (const std::optional<haylen::net::Peer> match = net.findSharedPeer("store-network.Match")) {
    match->send(1, haylen::net::Peer::Channel::ReliableOrdered, message);
}
```

Three rules hold for a shared peer:

- **Whoever shares it keeps it.** The peer leaves the service when it closes, when its owner ends or when the connection that `addSharedPeer` returned disconnects. A plugin removes its peer with the handle of `add` before it releases the peer.
- **One side alone reads it.** The app and the plugin both may send, but a message is read once, so only one of them calls `receive`. The documentation of the plugin says which one. The other one would take messages away from the reader.
- **Whoever finds it lets it go freely.** The app keeps what `findSharedPeer` answers. Closing it leaves the shared peer open, and once the peer is shared no more, every player leaves it and a `send` fails with the code `notOpen`. A plugin of the contract finds the peer again in each frame that uses it, and never releases it.

A join is an event too, so a reader that takes over late does not hear of the players who joined before. Share a peer before anyone reads it.

## Transports of plugins

A transport is the interface `haylen.net.Transport` of the [plugin contract](../reference/contract.md), which opens the peers of one way to carry a match, such as the network of a store or the relay of a cloud service. A plugin adds it to the service `haylen.net.Transports` under a name that starts with the id of the plugin and a dot, such as `store-network.Relay`, and an owner whose end removes it, and the game opens its peer by that name. So the code of a match names a transport in one place and runs on whichever one the app picks. A peer ends with its transport, as a lobby ends with its matchmaker. When the plugin removes the transport, or stops with the app, every peer that the transport opened hears what the transport still held and then every player leave, and from then on `send` fails with the code `notOpen`. The plugin gets the `release` of each peer while the transport leaves, once, and no call after it, so a plugin never waits for a script to let go of a peer.

```lua
local net = require('haylen.net')

local server = net.newPeer('store-network.Relay', 'server', {region = 'south'})
local client = net.newPeer('store-network.Relay', 'client')
client:send(server.localPlayer, 'ready')
```

`open` answers the peer at once, and the peer then reports the players it reaches through `receive`, such as a client that hears its server join once it connected. It fails with `unsupported` for a role that the transport does not serve, with `invalid` for options that it does not take and with `failed` for anything else, and the call raises that sentence. A C++ plugin derives from `net::TransportProvider`, whose `open` answers a `PeerClient` of a `net::PeerProvider` of its own, and C++ code opens a peer through `NetPlugin::openPeer`.

<!-- example
class RelayTransport;
void example(haylen::core::Engine& engine, RelayTransport& relay)
-->
```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/TransportProvider.hpp"
#include "haylen/net/TransportsClient.hpp"

class RelayTransport final : public haylen::net::TransportProvider {
  public:
    haylen::net::PeerClient open(haylen::net::PeerClient::Role role, const haylen::core::Variant& options) override;
};

const HaylenHandle owner = engine.getClient<haylen::core::LifetimesClient>().create({});
const HaylenHandle added = engine.getClient<haylen::net::TransportsClient>().add("store-network.Relay", relay.getClient(), owner);
haylen::net::NetPlugin& net = engine.getService<haylen::net::NetPlugin>();
const haylen::net::Peer peer = net.openPeer("store-network.Relay", haylen::net::Peer::Role::Client, {});
```

## Matchmakers of plugins

A matchmaker is the interface `haylen.net.Matchmaker`, a service where players meet before a match, which a plugin adds to `haylen.net.Matchmakers` by name, such as the lobbies of a store. A player hosts a lobby, finds lobbies by their data or joins one by its ID or its invite code, and the members of a lobby then reach each other through a transport. The place of one player in one lobby is a `net::Lobby`, `haylen.Lobby` in Lua, which keeps the state of the lobby and the events that the matchmaker reported since the last `receive`.

| State | Meaning |
| --- | --- |
| `entering` | The matchmaker is making or joining the lobby. |
| `entered` | The player is in the lobby, with its ID, its invite code, its owner, its members and its data. |
| `failed` | The matchmaker could not make or join the lobby, and `message` says why. |
| `closed` | The player left with `close`, the matchmaker closed the lobby, or the matchmaker left the app. |

A lobby that entered reports `entered` first, then its owner with `ownerChanged` and each of its members with `joined`, the player of the lobby too. Afterwards it reports `joined` and `left` as members come and go, `connectionChanged` when a member lost its connection to the matchmaker or came back, `ownerChanged` when the owner left and another member owns the lobby, and `dataChanged` when the owner replaced the data, a map of texts, numbers and booleans that searches filter by. A lobby that failed or closed reports nothing more, and closing it leaves the lobby without reporting anything to its own player.

```lua
local net = require('haylen.net')

local lobby = net.hostLobby('store-network.Lobbies', {maxMembers = 4, visibility = 'friends', data = {mode = 'race'}})
local found = net.findLobbiesAsync('store-network.Lobbies', {filter = {mode = 'race'}, owner = self}):await()
local guest = net.joinLobby('store-network.Lobbies', found[1].id)

for _, event in ipairs(lobby:receive()) do
    if event.kind == 'joined' then
        print(event.name .. ' joined the lobby.')
    end
end
```

A C++ plugin derives from `net::MatchmakerProvider`, whose `hostLobby` and `joinLobby` answer a `LobbyClient` of a `net::LobbyProvider` of its own at once and report through the callback they took, which the provider owns from the call on and releases with the lobby. Its `findLobbies` calls its callback once with what it found. C++ code hosts and joins through `NetPlugin::hostLobby` and `NetPlugin::joinLobby`, which answer a `std::shared_ptr<net::Lobby>`, and searches through `NetPlugin::findLobbies`, whose function runs only while its owner lasts.

The lobbies of a matchmaker close as it leaves the app, once the plugin removes it or the owner that it was added with ends, and they release their places while that runs. So the plugin of a matchmaker ends that owner in its `stop`, before it lets go of the matchmaker and of the service behind it, and no lobby that a script still holds reaches it afterwards.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/Lobby.hpp"
#include "haylen/net/NetPlugin.hpp"

haylen::net::NetPlugin& net = engine.getService<haylen::net::NetPlugin>();
const std::shared_ptr<haylen::net::Lobby> lobby = net.hostLobby("store-network.Lobbies", {.maxMembers = 4});
lobby->receive([](const haylen::net::Lobby::Event& event) {
    // The members of the lobby join, leave and change its data.
});
```

### The lobby server

A game without a store has lobbies too. A `net::LobbyServer`, `net.newLobbyServer` in Lua, is a meeting place that the game serves itself, usually as a [dedicated server](dedicated-server.md#a-lobby-server). It takes server peers of any transport, such as a WebSocket server for pages and a UDP session for native apps, so players of every platform meet in the same lobbies. A player connects with a `net::LobbyConnection`, `net.connectLobbies` in Lua, over a client peer. While the connection lasts, it is a matchmaker and a transport of the name that the app gives it, so the code of a match reads the same with the lobbies of a store and with those of its own server.

```lua
local net = require('haylen.net')

-- Every member reaches every other one, wherever they play.
net.connectLobbies('my-game.Lobbies', {peer = net.connectWebSocket('wss://play.example.com', {reconnect = true}):addPeer(), playerName = 'Ana', owner = self})
local lobby = net.joinLobby('my-game.Lobbies', 'K7QX4M')

-- Once the lobby entered:
local peer = net.newPeer('my-game.Lobbies', 'member', {lobby = lobby.id})
```

- The server makes the ID of a lobby at random, so nobody guesses the one of a private lobby, and an invite code of six letters and digits that a person reads aloud. A code works in small letters and with spaces or dashes.
- The server keeps the version of the app of the players that made a lobby and lets nobody with another one in. A lobby that its owner locked takes nobody either.
- The function `joinOrHostLobby` is one request, which the server answers in one step with a place in the fullest lobby that fits or in a new one, so players who ask together never miss each other.
- A lobby whose members are all away ends before its time once the server is full and a player hosts another one, the lobby that waits longest first. So players who lost the line keep nobody out. This is no protection against a flood: somebody who opens many connections from one address and stays connected still fills the server. Against that, set `maxLobbies` and the `maxConnections` of the sessions to what the machine carries, and put a proxy in front that limits the connections of each address.
- The server refuses the joins of a player that named too many lobbies that do not exist, and those of its address, so nobody finds a private lobby by trying codes. `maxFailedJoinsPerMinute` and `maxAddressFailedJoinsPerMinute` set how many.
- A connection that says nothing ends after `greetingTimeout` seconds, so nobody fills the server with silent connections and keeps the players out.
- When the owner leaves, the connected member that entered first among the others owns the lobby, and one that is away only when nobody else is left. The owner may also name the next one itself. A lobby that its last member left ends.
- A lobby never has two owners. Only the server names the owner, once for each change, and every member hears the changes in the same order. The server ends the peer of the old owner before it names the next one, so the members drop whatever the old one still sends, over a direct connection too, even while it has not heard yet that it left.
- A peer of a lobby reaches every player through the server at once, so a match starts without waiting. Each two players then look for a direct connection, whose signals the server carries, and move their messages to it once it opens. Two native apps connect as [direct sessions](#direct-sessions) do, through the STUN servers in `iceServers`, and a player in a page connects to every other one over [WebRTC](#webrtc). Players whose networks open no way stay on the server. `relayed` of `peer:stats` tells which way a player takes.
- A direct connection that ends moves its two players back to the server. Every reliable message carries a number, both ways share the count, and the sender keeps what went directly until the other side confirmed it, so nothing is lost, doubled or put out of order. What waits for a confirmation is bounded: past 64 MB the connection of the two players ends, and the log says why.
- The server carries a bounded number of bytes for each player in a second, which it tells the player as it enters. The peers send at that rate: what a lost direct connection leaves behind and the messages of the app wait for their turn, and `send` fails with the code `busy` once more than 4 MB wait.
- The server takes a bounded number of lobbies, members, requests and bytes from every player, and a player that breaks the protocol loses its connection alone. It keeps no account of anyone, so a game that needs to know who a player is checks a [connect token](#connect-tokens) or its own backend first.
- A player that loses its connection to the lobby server keeps its place for `resumeWindow` seconds, `60` by default. The other members see that it is away: its `connected` turns `false`, and the lobby reports `connectionChanged`. An owner stays the owner meanwhile. After the window the player leaves, the server names the next owner, and everybody ends the connection to the old one.
- A match goes on without the server between all players with a direct connection. A player that the server alone reaches leaves at once, since what was on its way is lost, and joins again once both are back. The peer hears that leave with `mayReturn` and that join with `returned`, as the peer of every session does.
- The connection comes back by itself over a transport that does: a WebSocket with `reconnect` and a UDP session, whose player joins again. Until then its state is `reconnecting`. The player shows the secret that the server gave it at the start, so nobody else takes its place, and a second connection with the secret ends the first one.
- A server that is gone for good, such as one that started again, closes the lobby, while the peers keep their direct players until the app closes them.

<!-- example
void example(haylen::core::Engine& engine, const std::shared_ptr<haylen::net::WebSocketServer>& sockets, const std::shared_ptr<haylen::net::WebSocket>& socket, haylen::core::Lifetime lifetime)
-->
```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "haylen/net/LobbyServer.hpp"
#include "haylen/net/NetPlugin.hpp"

using haylen::net::Peer;

haylen::net::NetPlugin& net = engine.getService<haylen::net::NetPlugin>();

// On the server, which keeps the lobbies while it holds the object.
const std::shared_ptr<haylen::net::LobbyServer> lobbies = net.createLobbyServer({.maxMembers = 8});
lobbies->addPeer(sockets->addPeer());

// On a player, whose connection lasts until the owner ends.
const std::shared_ptr<haylen::net::LobbyConnection> connection = net.connectLobbies("my-game.Lobbies", socket->addPeer(), {.playerName = "Ana"}, lifetime);
const std::shared_ptr<haylen::net::Lobby> lobby = net.hostLobby("my-game.Lobbies", {.maxMembers = 4});
```

A plugin of any language does both through the service `haylen.net.Lobbies` of the [plugin contract](../reference/contract.md#haylennetlobbies). Its `connect` takes a name, the peer of a client and how the player meets the others, and its `openServer` answers a server, whose `addPeer` takes the peers of a server. The lobbies then go by their name in `haylen.net.Matchmakers` and `haylen.net.Transports`, as those of a store do. Both functions take the peer over, also when they fail, and the plugin releases the connection and the server that it opened:

```cpp
const auto sessions = engine.getClient<haylen::net::SessionsClient>();
const auto lobbies = engine.getClient<haylen::net::LobbiesClient>();
const haylen::net::SessionClient session = sessions.openWebSocket({.role = haylen::net::PeerClient::Role::Client, .url = "wss://play.example.com"});
const haylen::net::LobbyConnectionClient connection = lobbies.connect("my-game.Lobbies", session.addPeer(), {.playerName = "Ana"});
const haylen::net::MatchmakerClient matchmaker = engine.getClient<haylen::net::MatchmakersClient>().find("my-game.Lobbies");
```

The tests `LobbiesServiceTest` host a lobby this way. The tests `LobbyConnectionTest` run the suites `PeerContractTest` and `PeerMembersContractTest` on the peers of a lobby, through the server and with direct connections, cut the direct connections in the middle of a stream and send the server broken messages, and the fuzzer `haylen-lobby-message-fuzzer` hands the server and a player hostile bytes.

## Authenticators of plugins

An authenticator is the interface `haylen.net.Authenticator`, which signs the player in to a service, such as the account of a store, and which a plugin adds to `haylen.net.Authenticators` by name. A sign-in answers the ID of the account, the name that the service shows and a ticket of bytes that a server of the game checks with the service, or a code and a sentence when it failed. `net.signInAsync` resolves with `{id, name, ticket}` and rejects with that code, and `net.signOut` ends the session of the account.

| Code | What happened | What the app does |
| --- | --- | --- |
| `cancelled` | The player turned the sign-in down. | It lets the player go on as a guest and asks again only when the player wants it. |
| `refused` | The service does not let the account in, such as a banned account or one that does not own the game. | It shows the sentence. The same account fails again. |
| `offline` | The device has no network, or the service cannot be reached. | It tries again later, such as once `networkOnline` arrives. |
| `sessionExpired` | The saved sign-in ran out. | It signs in again with the screens of the service. |
| `unsupported` | The device or the platform lacks the service. | It hides the sign-in. |
| `failed` | Anything else. | It shows the sentence. |

A plugin gives each failure of its service the code that fits, and adds codes of its own, which start with its ID, only for what an app must tell apart from these.

```lua
local net = require('haylen.net')

local account, message, failure = net.signInAsync('store-network.Account', {owner = self}):await()
if account then
    print('Signed in as ' .. account.name .. '.')
elseif failure.code == 'cancelled' then
    print('The player stays a guest.')
elseif failure.code == 'offline' then
    print('The game signs in once the network is back.')
else
    print(message)
end
```

A C++ plugin derives from `net::AuthenticatorProvider`, and C++ code signs in through `NetPlugin::signIn`, whose function runs only while its owner lasts. The engine part of the plugin `native-demo` of the test project adds a transport and a matchmaker with the C tables of the contract alone, and the test `PLG-031` plays a match and a lobby on them.

## Tools and recordings

Every peer that a script opens, and every peer that `NetPlugin` opens on a transport or a lobby of its registries, passes through `net::PeerWatch`, which is a peer around the peer of the transport. It measures the connection to each player, simulates a worse network and records the match, so these tools work the same on a WebSocket, on UDP and on the network of a store. The [developer tools guide](../tools/developer-tools.md#the-network-of-a-match) shows how to use them.

A peer that only carries another session, such as the connection to a [lobby server](#the-lobby-server), is marked as a carrier, so the peers of the match over it are measured and delayed once. The file of a recording starts with its format and the role, the ID and the largest messages of its peer, and then holds each event with the time since the one before it. A replay checks the whole file before it plays the first event, so a damaged file fails at once.

The suites `PeerContractTest` and `PeerMembersContractTest` run on watched peers too, with and without the profile `poor`, the tests `PeerWatchTest` and `MatchReplayTest` check the figures and the recordings, and the fuzzer `haylen-match-replay-fuzzer` plays broken ones.

## Performance goals

The peers keep these goals, which the tests and the benchmark of the network check:

- A send, a step of the network and a receive allocate nothing once the buffers have grown to the size of a step. The test `LocalNetworkTest.SendsCarriesAndReceivesWithoutAllocatingOnceWarm` fails on an allocation.
- A step reads the events of a peer in one call, so a model of a match crosses the plugin contract once for each peer in a step, never once for each message or object.
- A step of a `net::StateReplicator` allocates nothing once its histories are full, and an object that moves takes few bytes in a step. The tests `StateReplicatorTest.AStepAllocatesNothingOnceWarm` and `StateReplicatorTest.AMovingObjectTakesFewBytes` fail otherwise.
- The events of a step reach Lua as one list for each peer, so a script never pays a call across the Lua boundary for each message.

The command `haylen engine bench --suite net` builds `haylen-net-benchmark` and prints the average microseconds and the allocations of each measurement: the step of a server with 64 clients that send their input unreliably and receive their state reliably, the step of 8 members that send their input to each other, 10 thousand messages of one step between two peers, the step of the state of a thousand moving objects that a `net::StateReplicator` shares with 16 players, with the bytes that one object and one player take in a step, and the time that Lua takes to decode 100 states of a match of 64 players with `string.unpack`, with a byte reader and from MessagePack.

```bash
./haylen engine bench --suite net
```
