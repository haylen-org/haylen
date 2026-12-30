# 📖 `haylen.net`

The module `haylen.net` opens WebSocket connections to `ws://` and `wss://` servers and WebTransport sessions of any protocol with `https://` servers, encodes and decodes MessagePack, and runs sessions of players on a local network inside the app, over a WebSocket server, over UDP between native apps and dedicated servers, directly between the native apps of two players, over the WebRTC connections of a browser, over WebTransport or over the transports of plugins, and meets players in the lobbies of the matchmakers of plugins and signs them in with their authenticators. It also holds the pieces that a match builds on, the clock of its steps, the history of its commands and the replication of its state. Use it for live connections where the server sends at any time, such as a chat, live events or a multiplayer match. For HTTP requests and raw TCP and UDP, use the `http` and `socket` modules of Varn. The [networking guide](../network/networking.md) explains when to use which, how a socket lives and what each platform allows, the [multiplayer guide](../network/multiplayer.md) builds whole matches with this module, and the [network architecture guide](../network/architecture.md) explains the peers of a session.

```lua
local net = require('haylen.net')
```

## Functions

### net.connectWebSocket(url, options)

Starts connecting to `url` in the background and returns a [`WebSocket`](#websocket) in the `'connecting'` state. The address must start with `ws://` or `wss://`. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `protocols` | list of strings | none | The subprotocols, names of message formats that the app and the server agree on, which the socket offers in the header `Sec-WebSocket-Protocol`. Each one is a token of HTTP, one or more visible ASCII characters other than `( ) < > @ , ; : \ " / [ ] ? = { }`, and appears once. The property [`socket.protocol`](#socketprotocol) tells which one the server picked. |
| `maxMessageSize` | integer | `16777216` | The largest message in bytes that the socket accepts from the server, from `1` to `2147483647`, which is 16 MiB by default. On native builds a larger message reports `error` with `The server sent a WebSocket message larger than the maximum of <size> bytes.` and ends the connection with code `1009`. In the browser the limits of the browser apply instead. |
| `connectTimeout` | number | `10` | The seconds an attempt may take to open, above `0` and at most `3600`. An attempt that has not opened in time fails with code `1006` on every platform. A socket that reconnects gives every attempt this time. |
| `keepAlive` | number | `10` | The seconds without a word of the server after which the socket pings it, from `0` to `3600`. A server that leaves the ping without an answer for as long again, `5` seconds at most, counts as lost, so the connection ends with code `1006` and a socket with `reconnect` connects again. So a phone that changes from Wi-Fi to the mobile network finds out within 15 seconds. An app that is quiet for hours, such as a chat, saves the battery of a phone with a larger number. The value `0` waits until the system gives the connection up. In the browser, which sends no pings for a page, the option does nothing. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the socket with code `1000`, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |
| `reconnect` | boolean or table | `false` | The value `true` turns [reconnection](#reconnection) on with its defaults, and a table turns it on with the settings it changes. |

An unknown option raises `Unknown option "<key>".`. A wrong address or a value out of its range raises one of the messages that [errors](#errors) lists.

```lua
local net = require('haylen.net')

local chat = net.connectWebSocket('ws://127.0.0.1:8080/chat', {protocols = {'chat', 'json'}})
print(chat.state) -- connecting

local lobby = net.connectWebSocket('wss://game.example.com/lobby', {reconnect = true})
local scores = net.connectWebSocket('wss://game.example.com/scores', {maxMessageSize = 64 * 1024, connectTimeout = 5})

-- The match socket belongs to the scene, so it closes when the scene unloads.
local match = {}
function match:load()
    self.socket = net.connectWebSocket('wss://game.example.com/match', {owner = self})
end
```

### net.connectWebTransport(url, options)

Starts opening a WebTransport session with the server at `url` in the background and returns a [`WebTransport`](#webtransport) in the `'connecting'` state. WebTransport is a protocol of HTTP/3 whose session carries any number of streams, which deliver their bytes in order without waiting for each other, and datagrams, which may get lost. Use it to speak the protocol of a server of your own or of a service, with every stream and datagram in the hands of the app. For the players of a match, [`net.newWebTransportSession`](#netnewwebtransportsessionoptions) carries their messages over the same connections. The address must start with `https://`. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `headers` | table | none | The headers that the request of the session carries, each value by its name, such as `{authorization = 'Bearer ' .. token}`. The page of a browser sends none, so there the function raises an error for a table with headers. |
| `serverCertificateHashes` | list of strings | none | The SHA-256 hashes of certificates in hexadecimal that the session trusts without a certificate authority, such as the [`server.certificateHash`](#servercertificatehash) of a server for development. |
| `keepAlive` | number | `10` | The seconds of silence after which the session asks the server for a sign of life, so a session in which nobody has anything to say lasts, since either side ends a connection after 30 seconds of silence. It is below `30`, and `0` never asks. A browser offers no such setting, so the page of one leaves it to the server. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the session with the code `0`, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

An unknown option raises `Unknown option "<key>".`. A wrong address, hash or header, or a platform without a WebTransport client, raises one of the messages that [errors](#errors) lists.

```lua
local net = require('haylen.net')

local transport = net.connectWebTransport('https://play.example.com/room', {headers = {authorization = 'Bearer 7f3a'}})
transport:on('connected', function()
    local stream = transport:openStream()
    stream:on('data', function(bytes)
        print('The server answered ' .. #bytes .. ' bytes.')
    end)
    stream:write(net.encodeMessagePack({join = 'lobby'}))
end)
transport:on('error', function(failure) print(failure.code, failure.message) end)
```

### net.encodeMessagePack(value)

Encodes a Lua value as MessagePack, a compact binary form of JSON values, and returns its bytes as a string. The engine writes the bytes straight from the Lua value, each number and length in its shortest form. A table with consecutive integer keys from `1`, or with the array marker of `json.array` or of a decoded array, becomes an array. Any other table becomes a map whose keys keep their types, so the key `5` stays an integer. Integers keep all their 64 bits and other numbers become 64-bit floats. A `haylen.Bytes` value becomes a MessagePack binary value, and a [`MessagePackTimestamp`](#messagepacktimestamp) becomes the timestamp of MessagePack. The function writes no other extension, which a [codec](#netnewmessagepackoptions) with extensions of its own writes.

Functions, threads, other userdata, tables that contain themselves and tables nested deeper than 128 levels raise an error that starts with `The value cannot be encoded as MessagePack:`, such as `The value cannot be encoded as MessagePack: it holds a function, which MessagePack cannot hold.`.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/state')
socket:on('connected', function()
    socket:sendBinary(net.encodeMessagePack({tick = 812, players = {{id = 1, x = 40.5}}}))
end)
```

### net.decodeMessagePack(bytes, options)

Decodes one MessagePack value from a string of bytes on the frame thread and returns it as a Lua value, which the engine builds straight from the bytes. Maps become tables whose keys keep their types, and arrays become sequences with the array marker of `json.array`, so they encode back to arrays even when they are empty. A `nil` becomes a missing value, texts and binary values become strings, and the timestamp of MessagePack, the extension of type `-1`, becomes a [`MessagePackTimestamp`](#messagepacktimestamp) in all three of its forms. Any other extension needs a [codec](#netnewmessagepackoptions) whose extensions decode its type. The bytes must hold exactly one value. The decoder checks the whole message before it builds a value, so hostile bytes never make it reserve more memory than the message holds.

A Lua integer holds 64 signed bits, so an unsigned integer above `math.maxinteger` has no Lua form. The decode refuses it with an error that names it, unless the option `largeIntegers` asks for the signed integer of the same 64 bits, as an ID of a server that the app only compares and sends back needs.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `largeIntegers` | string | `'refuse'` | What an unsigned integer above `math.maxinteger` becomes: `'refuse'` raises `The bytes hold the integer <value>, above 9223372036854775807, the largest Lua integer. ...`, and `'signed'` reads the negative integer of the same 64 bits, so `18446744073709551615` reads as `-1`. |

Bytes that end early, hold more bytes after their value, claim more items than they hold or nest deeper than 128 levels raise an error. Its message starts with `The bytes are not valid MessagePack:` and says what is wrong, such as `The bytes are not valid MessagePack: bytes follow its value.`. A map with a `nil` key or a key that is not a number raises `The bytes hold a map with a nil key, which a Lua table cannot hold.` or its sibling, and an extension that no extension of the codec decodes raises `The bytes hold an extension of type <type>, which no extension of the codec decodes. Decode them with a codec of "net.newMessagePack" whose "extensions" decode the type.`. A timestamp of another size than its forms of 4, 8 and 12 bytes, or with more than `999999999` nanoseconds, raises a sentence that starts with `The bytes are not valid MessagePack:`.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/state')
socket:on('message', function(data, binary)
    if binary then
        print(net.decodeMessagePack(data).tick)
    end
end)
```

### net.decodeMessagePackAsync(bytes, options)

Decodes like [`net.decodeMessagePack`](#netdecodemessagepackbytes-options) and checks the whole message on the task pool, so a large message that is broken never holds up a frame. Lua values live on the frame thread, so the engine then builds the value there once, where the decoders of the extensions of a codec run, and the promise resolves with it, or rejects with the same message. The engine copies the bytes before the call returns, so the app may change or drop them at once. The web build runs the task when the frame polls its event loop, since the browser build has one thread.

The optional table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `largeIntegers` | string | `'refuse'` | What an unsigned integer above `math.maxinteger` becomes, as in [`net.decodeMessagePack`](#netdecodemessagepackbytes-options). |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local net = require('haylen.net')

local replay = net.encodeMessagePack({frames = {{tick = 1}, {tick = 2}}})

async.spawn(function()
    local decoded, failure = net.decodeMessagePackAsync(replay):await()
    print(decoded and #decoded.frames or failure) -- 2
end)
```

### net.newMessagePack(options)

Makes a [`MessagePack`](#messagepack) codec with extensions of its own, each a type from `-128` to `127` that a server or a format gives values of its own, and returns it. Its methods encode and decode like the functions of the module and run its extensions on the frame thread. The extensions belong to the codec alone, so each plugin and the app keep their own codec, and two codecs with the same type never meet. An extension of type `-1` decodes the timestamps of its codec instead of the [`MessagePackTimestamp`](#messagepacktimestamp) of the engine, such as into an instant of the `datetime` module of Varn.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `extensions` | list of tables | none | The extensions of the codec. |

Each extension is a table with these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | integer | none | The type of the extension, from `-128` to `127`. |
| `decode` | function | none | `decode(bytes, type)` returns the value of the bytes of an extension of the type, which takes its place in the decoded value. |
| `encode` | function | none | `encode(value)` returns the string of bytes of a value whose metatable is `metatable`. |
| `metatable` | table | none | The metatable of the values that `encode` encodes. It comes with `encode`. |

An extension takes `decode`, `encode` with `metatable`, or all three. One extension of a codec decodes a type, and one encodes the values of a metatable, so a second one raises `Two MessagePack extensions of one codec decode the type <type>. Give each type one decoder.` or `Two MessagePack extensions of one codec encode the values of one metatable. Give each metatable one encoder.`. An `encode` that returns no string raises `The encoder of the MessagePack extension of type <type> returned no string of bytes.`.

```lua
local net = require('haylen.net')

local Point = {}

local codec = net.newMessagePack({extensions = {{
    type = 7,
    metatable = Point,
    encode = function(point)
        return string.pack('>i2i2', point.x, point.y)
    end,
    decode = function(bytes)
        local x, y = string.unpack('>i2i2', bytes)
        return setmetatable({x = x, y = y}, Point)
    end,
}}})

local packed = codec:encode({at = setmetatable({x = 3, y = -4}, Point)})
print(codec:decode(packed).at.y) -- -4
```

### net.messagePackTimestamp(seconds, nanoseconds)

Makes a [`MessagePackTimestamp`](#messagepacktimestamp), the instant of the timestamp of MessagePack, from the integer `seconds` since the start of 1970 in UTC, which may be negative, and the integer `nanoseconds` within the second, from `0` to `999999999`, which defaults to `0`. Nanoseconds outside that range raise `A MessagePack timestamp holds from 0 to 999999999 nanoseconds, and <value> is outside that range.`.

```lua
local net = require('haylen.net')

local sent = net.messagePackTimestamp(os.time(), 250000000)
local packed = net.encodeMessagePack({sent = sent})
print(net.decodeMessagePack(packed).sent == sent) -- true
```

### net.newLocalNetwork(options)

Makes a network inside the app that carries the messages of its peers with the latency, the jitter and the loss that the options simulate, so several players run in one app, such as in the tests of a match. Its clock moves only with [`network:advance`](#networkadvanceseconds), so the same seed and the same steps deliver the same events. The [network architecture guide](../network/architecture.md#the-local-network) explains it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `latency` | number | `0` | The seconds that a message takes from one peer to another. |
| `jitter` | number | `0` | The most seconds that each message takes on top of the latency, drawn at random. |
| `loss` | number | `0` | The share of the packets that the network loses, from `0` up to below `1`. A lost message of the channel `'unreliable'` never arrives, and a lost message of a reliable channel arrives one round trip later for each loss. |
| `bandwidth` | integer | `0` | The bytes of messages that one peer sends to another in a second, or `0` for no limit. Messages wait for the ones before them, and a message of the channel `'unreliable'` that would wait too long is lost. |
| `maxReliableSize` | integer | `262144` | The largest message in bytes of the reliable channels. |
| `maxUnreliableSize` | integer | `1200` | The largest message in bytes of the channel `'unreliable'`. |
| `seed` | integer | `1` | The seed of the jitter and the loss. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the peers of the network, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

```lua
local net = require('haylen.net')

local network = net.newLocalNetwork({latency = 0.05, jitter = 0.01, loss = 0.02})
local server = network:addPeer('server')
local client = network:addPeer('client')
```

### net.newDirectSession(options)

Makes a session of direct connections over UDP between the player of this native app and other players, and returns a [`DirectSession`](#directsession). The players find a way through the routers of their homes with their signals, which the app carries, such as through its server. In the browser it raises an error with the code `unsupported`, since browsers open no UDP socket. The [network architecture guide](../network/architecture.md#direct-sessions) explains which networks let two players connect. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `iceServers` | table | `{}` | The STUN servers that tell the player its address outside its network, each a table with `urls`, a list of addresses such as `'stun:play.example.com:7401'`, as in [`net.newWebRtcSession`](#netnewwebrtcsessionoptions). The session asks at most `4` addresses and leaves the TURN servers of the list out, so one list serves both sessions. The port is `3478` when the address names none. The server of a [`net.newUdpSession`](#netnewudpsessionoptions) is one. |
| `localAddresses` | boolean | `false` | Whether the signals also name the addresses of the player inside its own network, so two players of one house reach each other. Whoever receives the signals learns them. |
| `maxMessageSize` | integer | `262144` | The largest message in bytes of the reliable channels, from `1` to `563200`. The largest unreliable message is this size or `4400` bytes, whichever is smaller. Every player of a session needs the same one. |
| `timeout` | number | `5` | The seconds without a packet of the other player after which a connection ends, above `0`. |
| `signalTimeout` | number | `15` | The seconds that a connection waits for the signal of the other player, above `0`, before it [fails](#sessionreceive) with the code `timeout`. |
| `maxPacketsPerSecond` | number | `2000` | The packets that a connection takes from the other player in a second, above `0`, with a burst of one second. It drops the rest. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the peers of the session, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

The two waits cover the two halves of a connection. `signalTimeout` counts before the players reach each other, and a friend who never opened the game ends it with `failed`. `timeout` counts once they play, and a friend who closed the laptop leaves the [peer](#peer) after it, with the event `left`.

```lua
local net = require('haylen.net')

local session = net.newDirectSession({iceServers = {{urls = {'stun:play.example.com:7401'}}}})
local peer = session:addPeer('member', 1)
```

### net.setConditions(conditions)

Simulates a worse network for every peer of the app, for what it sends and for what it receives, on top of what the real network does. Give it the name of a profile, or a table with values of your own, where a value left out is `0`. What is on its way keeps its time. The guide [the network of a match](../tools/developer-tools.md#the-network-of-a-match) explains the simulation, which the console command `network` and the key `n` of a run change too.

| Profile | Latency | Jitter | Loss | Bandwidth |
| --- | --- | --- | --- | --- |
| `'none'` | `0` | `0` | `0` | No limit |
| `'wifi'` | `0.01` | `0.015` | `0.005` | `2500000` |
| `'mobile'` | `0.04` | `0.03` | `0.01` | `500000` |
| `'poor'` | `0.12` | `0.08` | `0.05` | `64000` |

| Field | Type | Meaning |
| --- | --- | --- |
| `latency` | number | The seconds that each message takes on top of what the real network takes. |
| `jitter` | number | The most seconds that each message takes on top of the latency, drawn at random. |
| `loss` | number | The share of the packets that the network loses, from `0` up to below `1`, as in [`net.newLocalNetwork`](#netnewlocalnetworkoptions). |
| `bandwidth` | integer | The bytes of messages in a second in each direction to each player, or `0` for no limit. |

```lua
local net = require('haylen.net')

net.setConditions('mobile')
net.setConditions({latency = 0.08, loss = 0.02})
net.setConditions('none')
```

### net.conditions()

Returns the simulated network as a table with `latency`, `jitter`, `loss` and `bandwidth`, and with the name of its `profile` while it is one of them.

```lua
local conditions = net.conditions()
print(conditions.profile or 'Custom', conditions.latency)
```

### net.connections()

Returns the list of the connections of every peer of the app to every player it reaches, for a screen that shows how the match runs. The engine measures them four times in a second.

| Field | Type | Meaning |
| --- | --- | --- |
| `localPlayer` | integer | The player of the peer of this app. |
| `role` | string | The role of that peer, `'server'`, `'client'` or `'member'`. |
| `player` | integer | The player at the other end. |
| `roundTrip` | number | The seconds that a message and its answer take, with the simulated ones. |
| `jitter` | number | The seconds that the round trip varies by, smoothed. |
| `loss` | number | The share of the packets lost, from `0` to `1`. |
| `sentRate` | number | The bytes of messages sent in each second, smoothed. |
| `receivedRate` | number | The bytes of messages received in each second, smoothed. |
| `relayed` | boolean | Whether a server between the two players carries the messages. |

```lua
for _, connection in ipairs(net.connections()) do
    print(string.format('Player %d, %.0f ms.', connection.player, connection.roundTrip * 1000))
end
```

### net.newReplay(recording)

Makes a [`MatchReplay`](#matchreplay) from the bytes that [`peer:stopRecording`](#peerstoprecording) returned or that the console command `network record` wrote to the storage of the app. It raises a failure with the code `badData` for bytes that are no recording, and with the code `versionMismatch` for a recording that another version of Haylen made.

```lua
local net = require('haylen.net')
local storage = require('haylen.storage')

local replay = net.newReplay(storage.readText('final.match'))
```

### net.newWebRtcSession(options)

Makes a session of WebRTC connections between the player of this app and other players, so a page of a browser and a native app play straight with each other, and returns a [`WebRtcSession`](#webrtcsession). The app carries the signals that find the way between two players, such as through its server or a WebSocket. The browser build connects through the WebRTC of the browser, and the other builds through the plugin `haylen.net.webrtc` of the engine. An app that removes that plugin raises `This platform has no WebRTC connections, so the WebRTC sessions of the engine cannot connect.`. The [network architecture guide](../network/architecture.md#webrtc) explains it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `iceServers` | table | `{}` | The STUN and TURN servers that find the way between the networks of the players, each a table with `urls`, a list of addresses, and for a TURN server `username` and `credential`. A native app reaches a TURN server over UDP alone. |
| `localAddresses` | boolean | `false` | Whether the signals also name the addresses of the player inside its own network, and whether the session connects to such addresses of another player, so two players of one network reach each other. Whoever receives the signals learns them. The page of a browser hides its own behind random names. |
| `signalTimeout` | number | `15` | The seconds that a connection waits for the signal of the other player, above `0`, before it [fails](#sessionreceive) with the code `timeout`. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the peers of the session, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

The option `signalTimeout` counts only before the players reach each other, and a friend who never opened the game ends it with `failed`. WebRTC itself watches an open connection and has no option for its wait. A friend who closed the laptop in the middle of a match leaves the [peer](#peer) with the event `left`, after at most about 30 seconds of silence.

```lua
local net = require('haylen.net')

local session = net.newWebRtcSession({
    iceServers = {
        {urls = {'stun:stun.example.com'}},
        {urls = {'turn:turn.example.com'}, username = 'player', credential = 'secret'},
    },
})
```

### net.newWebSocketServer(options)

Makes a WebSocket server for a session of players and returns a [`WebSocketServer`](#websocketserver), which a dedicated server or an app on a desktop opens for clients of every platform, the page of a browser included. It listens once its peer is added with [`server:addPeer`](#serveraddpeer), and each client joins through [`socket:addPeer`](#socketaddpeer). A page of a browser accepts no connections, so in the browser build `server:addPeer` raises `This platform accepts no connections, as the page of a browser does not, so it opens no WebSocket server.`. The [network architecture guide](../network/architecture.md#websocket-sessions) explains it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `host` | string | `'0.0.0.0'` | The address to listen on. `'0.0.0.0'` takes every network of the machine, and `'127.0.0.1'` takes only this machine. |
| `port` | integer | `0` | The port to listen on, from `0` to `65535`. With `0` the system picks a free port, which [`server.port`](#serverport) reads. |
| `maxMessageSize` | integer | `262144` | The largest message in bytes of every channel, from `1` to `2147483646`, which the server sends its clients so both sides take the same. |
| `maxConnections` | integer | `1024` | The most clients connected at once, at least `1`. The server refuses new clients beyond them with the status `503`. |
| `certificateFile` | string | none | The path of the certificate in a PEM file, so clients connect with `wss://` addresses. It goes with `keyFile`. |
| `keyFile` | string | none | The path of the private key of the certificate in a PEM file. |
| `keepAlive` | number | `10` | The seconds after which the server asks each client for a sign of life, over and over. A client that gave none by the next time leaves, such as a player whose laptop closed, and one that has nothing to say stays. It is below `30`, and `0` never asks. |
| `resumeWindow` | number | `60` | The seconds after a lost connection in which its client joins again as the same player, `0` or more, where `0` lets no player come back. A client whose app closed the connection, and a player that the server disconnected, are gone at once. The server holds as many places as `maxConnections` beside its connections, and beyond that the one that waits longest goes. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the peer of the server, which stops it, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

```lua
local net = require('haylen.net')

local server = net.newWebSocketServer({port = 7400})
local host = server:addPeer()
print('Players connect to port ' .. server.port .. ' of this machine.')
```

### net.newWebTransportSession(options)

Makes the session of a connection from the player of this app to the server of a session over WebTransport, and returns a [`WebTransportSession`](#webtransportsession). Its datagrams bring messages that may be lost to the browser. The browser build connects through the WebTransport of the browser, in a browser that has it, and the other builds through the QUIC of the engine. On a platform without a WebTransport client, such as a browser without WebTransport, a session with `fallbackUrl` reaches that WebSocket server instead, and a session without it raises `This platform has no WebTransport client, so the WebTransport connections of the engine cannot connect.`. The [network architecture guide](../network/architecture.md#webtransport) explains it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `url` | string | none | The `https://` address of the server. |
| `serverCertificateHashes` | table | `{}` | The SHA-256 hashes in hexadecimal of the certificates that the session trusts without a certificate authority, such as the one of a server for development. |
| `fallbackUrl` | string | none | The `ws://` or `wss://` address of the WebSocket server of the same session, which the session reaches where the platform has no WebTransport client. |
| `keepAlive` | number | `10` | The seconds of silence after which the session asks the server for a sign of life, so a session in which nobody has anything to say lasts, since either side ends a connection after 30 seconds of silence. It is below `30`, and `0` never asks. A browser offers no such setting, so the page of one leaves it to the server. |
| `reconnect` | boolean or table | `false` | Whether the session connects again when the connection drops or an attempt fails, `true` for the default waits or a table with the keys of [reconnection](#reconnection). The player then comes back as the same one within the `resumeWindow` of its server. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the peers of the session, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

```lua
local net = require('haylen.net')

local session = net.newWebTransportSession({url = 'https://play.example.com/match', reconnect = true, fallbackUrl = 'wss://play.example.com/socket'})
```

### net.newWebTransportServer(options)

Makes a WebTransport server for a session of players and returns a [`WebTransportServer`](#webtransportserver), which a dedicated server or an app on a desktop or a device opens for the WebTransport sessions of every platform, the page of a browser included. It listens on a UDP port once its peer is added with [`server:addPeer`](#serveraddpeer-1), and each client joins through [`session:addPeer`](#sessionaddpeerplayer). It shows the certificate of `certificateFile` and `keyFile`, or, only with `certificate = 'development'`, a certificate for development that it makes itself and that lasts ten days, whose hash [`server.certificateHash`](#servercertificatehash) gives for the option `serverCertificateHashes` of its clients. Without either it raises an error, so no server ships with a certificate for development by mistake. A build without QUIC, such as the browser build, opens no WebTransport server, so there `server:addPeer` raises `This platform has no QUIC, as the page of a browser has not, so it opens no WebTransport server.`. The [network architecture guide](../network/architecture.md#the-webtransport-server) explains it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `host` | string | `'0.0.0.0'` | The address to listen on. `'0.0.0.0'` takes every network of the machine, and `'127.0.0.1'` takes only this machine. |
| `port` | integer | `0` | The UDP port to listen on, from `0` to `65535`. With `0` the system picks a free port, which [`server.port`](#serverport-1) reads. |
| `maxMessageSize` | integer | `262144` | The largest message in bytes of the reliable channels, from `1` to `262144`, the largest message of a WebTransport session. |
| `maxConnections` | integer | `1024` | The most clients connected at once, at least `1`. The server lets the first packets of new clients go beyond them, so a flood of them takes a bounded memory. |
| `certificate` | string | `'files'` | Where the certificate comes from: `'files'` reads `certificateFile` and `keyFile`, and `'development'` makes a certificate for development of `localhost`, `127.0.0.1` and `::1` that clients trust through its hash. |
| `certificateFile` | string | none | The path of the certificate chain in a PEM file. It goes with `keyFile`. |
| `keyFile` | string | none | The path of the private key of the certificate in a PEM file. |
| `keepAlive` | number | `10` | The seconds of silence after which the server asks a client for a sign of life, so a session in which nobody has anything to say lasts, since either side ends a connection after 30 seconds of silence. It is below `30`, and `0` never asks. It also keeps the sessions of browsers, which offer no such setting. |
| `resumeWindow` | number | `60` | The seconds after a lost connection in which its client joins again as the same player, `0` or more, where `0` lets no player come back. A client whose app closed the connection, and a player that the server disconnected, are gone at once. The server holds as many places as `maxConnections` beside its connections, and beyond that the one that waits longest goes. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the peer of the server, which stops it, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

```lua
local net = require('haylen.net')

local server = net.newWebTransportServer({port = 4433, certificate = 'development'})
local host = server:addPeer()
print('Clients trust ' .. server.certificateHash .. '.')
```

### net.newUdpSession(options)

Makes a session of players over UDP for native apps and dedicated servers, and returns a [`UdpSession`](#udpsession). The reliable channels send again what the network lost, the channel `'unreliable'` sends nothing again and holds up nothing, and a client keeps its connection when its address changes. Browsers open no UDP socket, so in the browser build the session reports `failed` with a sentence that says so. A session with a device on the same Wi-Fi [needs a permission](../network/networking.md#permission-to-reach-the-local-network) on Android and Apple platforms, for the server and the clients alike. The [network architecture guide](../network/architecture.md#udp-sessions) explains it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `role` | string | `'client'` | `'server'` or `'client'`. |
| `host` | string | none | The address of the server for a client, which a client needs. A server binds it, every network of the machine when it is missing, and `'127.0.0.1'` takes only this machine. |
| `port` | integer | `0` | The port of the server for a client, from `1` to `65535`. A server binds it, from `0` to `65535`, where `0` lets the system pick a free port that [`session.port`](#sessionport) reads. |
| `maxMessageSize` | integer | `262144` | The largest message in bytes of the reliable channels, from `1` to `563200`, which the server tells its clients. The largest unreliable message is this size or `4400` bytes, whichever is smaller. |
| `maxConnections` | integer | `64` | The most clients connected at once, at least `1`. The server refuses new clients beyond them with the code `serverFull`. |
| `timeout` | number | `10` | The seconds without a packet of the other side after which a connection ends, above `0`. Both sides send a sign of life four times in a second by themselves, so a player who has nothing to say stays, and the session needs no `keepAlive`. |
| `resumeWindow` | number | `60` | The seconds after a connection ended in which its client joins again as the same player, `0` or more, where `0` lets no player resume. The server holds as many places as `maxConnections` beside its connections, and beyond that the one that waits longest goes. |
| `secretKey` | string | none | The secret static key of a server, 32 bytes from [`net.sessionKeys`](#netsessionkeys), which lets its clients check that they reach this server. Only a server takes it. |
| `serverKey` | string | none | The public static key of the server, 32 bytes, with which a client reaches that server alone. Only a client takes it. |
| `tokenKey` | string | none | The public key of the backend of the game, 32 bytes from [`net.tokenKeys`](#nettokenkeys), with which a server takes only the clients that bring a connect token that the backend signed. Only a server takes it, and it needs `serverName`. |
| `serverName` | string | none | The name of this server that the connect tokens for it name, of 1 to 255 bytes. Only a server takes it. |
| `token` | string | none | The connect token that the backend gave this player, at most 1024 bytes. Only a client takes it. |
| `maxHandshakesPerSecond` | number | `10` | The handshakes that a server takes from each address in a second, above `0`, with a burst of one second. It drops the rest. |
| `maxPacketsPerSecond` | number | `2000` | The packets that a connection takes from the other side in a second, above `0`, with a burst of one second. It drops the rest before it decrypts them. |
| `stun` | boolean | `true` | Whether a server also tells whoever asks over STUN the address that it sees, so the players of a [`net.newDirectSession`](#netnewdirectsessionoptions) and of [lobbies](#netconnectlobbiesname-options) name it as their STUN server. It takes `maxHandshakesPerSecond` of these questions from each address. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the peers of the session, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

Every connection is encrypted and authenticated, as the [network architecture guide](../network/architecture.md#security-of-udp-sessions) explains.

```lua
local net = require('haylen.net')

local server = net.newUdpSession({role = 'server', port = 7400, maxConnections = 16})
local host = server:addPeer()

local session = net.newUdpSession({host = '192.168.1.20', port = 7400})
local client = session:addPeer()
```

### net.newMatchClock(options)

Makes a [`MatchClock`](#matchclock), the clock that numbers the fixed steps of a match apart from the frames of the app. Every player of a match keeps one. The authority of the match, such as its server or the host of a match between peers, only advances its clock, and every other player also adds the answers of the authority to its pings, so its clock agrees on the step. The [network architecture guide](../network/architecture.md#the-clock-of-a-match) explains it. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `stepRate` | number | `60` | The steps that the simulation runs in one second, above `0` and at most `1000`. |
| `maxSteps` | integer | `8` | The steps that one [`clock:advance`](#clockadvanceseconds) runs at most, from `1` to `240`. A long frame drops the time beyond them. |
| `maxSpeedChange` | number | `0.05` | The share by which a clock that follows the authority runs faster or slower to close a small gap, which nobody sees, from `0` up to below `1`. A gap that it would not close within two seconds, such as after a server that stood still, takes a larger share, up to `0.5`, and closes in about two seconds. The value `0` keeps the speed whatever the gap is. |
| `settleTime` | number | `1` | The seconds in which a clock that follows the authority closes a gap to its step, above `0`. |
| `maxDrift` | number | `1` | The seconds that a clock that follows the authority may be off before it moves to the step of the authority at once, above `0`. |
| `lead` | number | `0` | The steps that a clock that follows the authority runs ahead of it, such as the steps that a client predicts before its server confirms them. |
| `minInputDelay` | integer | `0` | The fewest steps by which the input of the player waits before the simulation applies it. |
| `maxInputDelay` | integer | `8` | The most steps by which the input of the player waits. Set it equal to `minInputDelay` for a fixed delay. |
| `maxInputRise` | integer | `4` | The steps that one late command adds to the delay at most, once the player hands [`clock:addArrival`](#clockaddarrivalmargin) how early its commands arrive. The value `0` keeps the delay to what the answers tell. |
| `calmTime` | number | `5` | The seconds without a late command after which the delay starts to give those steps back, above `0`. |
| `viewMargin` | number | `3` | The steps by which [`clock.viewStep`](#clockviewstep) lies behind what the network takes, which covers the next state to interpolate to, the steps between two packets and the frame in which one arrives. An authority that sends every third step needs two more. |
| `minViewDelay` | number | `0` | The fewest steps by which the shown state lies behind the authority. |
| `maxViewDelay` | number | `30` | The most steps by which the shown state lies behind the authority. Set it equal to `minViewDelay` for a fixed delay. |
| `samples` | integer | `16` | The latest answers of the authority that the clock reads, from `1` to `256`. It follows the one of the shortest round trip, until none of the latest eighth agrees with it. |

```lua
local net = require('haylen.net')

local clock = net.newMatchClock({stepRate = 30, minInputDelay = 1, maxInputDelay = 6})
```

### net.newCommandHistory(options)

Makes a [`CommandHistory`](#commandhistory), the commands of the players of a match by the number of their steps, which a network model keeps to play steps again after a command arrives late. A command is a string of bytes that the game encodes for one player in one step, such as the buttons that are down. The [network architecture guide](../network/architecture.md#the-pieces-of-a-network-model) shows how a model uses it. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `players` | integer | `2` | The players of the match, from `1` to `64`. |
| `steps` | integer | `128` | The steps that the history keeps at once from the first step that some player has not confirmed, from `1` to `1024`, which bounds how far the model runs ahead of the slowest player. |
| `commandSize` | integer | `64` | The largest command in bytes, from `1` to `4096`. |

```lua
local net = require('haylen.net')

local commands = net.newCommandHistory({players = 2, steps = 120, commandSize = 2})
```

### net.newStateReplicator(options)

Makes a [`StateReplicator`](#statereplicator), which shares the state of the objects of a match from its authority, such as the server or the host, to every other player over unreliable messages. Every player describes the same types of objects in `types`, in the same order, and each field of a type says how many bits it takes, who receives it and who writes it. The [network architecture guide](../network/architecture.md#replicated-state) explains how it works.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `types` | list | Required | The types of the objects, one table for each, as the table of types below describes. |
| `authority` | boolean | `false` | Whether this player decides the state: it adds the objects, removes them and picks their owners. |
| `localPlayer` | integer | None | The ID of this player, as its peer numbers it. Only an authority without a player of its own, such as a dedicated server, leaves it out. |
| `packetSize` | integer | `1000` | The most bytes of a packet, at most `65535`, which must fit in one unreliable message of the peer. The default fits every peer of the engine with a few bytes of the app in front, also the one of a lobby, whose unreliable messages hold 1024 bytes. A larger one travels in pieces over UDP, so a lost piece loses it whole. |
| `history` | integer | `64` | The states of each object that the replicator keeps, from `64` to `1024`, which bounds how far back [`state:valueAt`](#statevalueatobject-field-step) reaches. |
| `extrapolation` | number | `6` | The most steps that a moving value goes on past the newest state that arrived, before it waits for the next one. |
| `maxObjects` | integer | `16384` | The most objects at once, up to `65536`, which every player sets alike. |

Each table of `types` describes one type of objects:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | Required | The name of the type, which no other type has. |
| `fields` | list | Required | The fields of the type, from 1 to 64 tables, as the table of fields below describes. |
| `position` | string | None | The name of the field that holds the place of the object, a `vec2` or a `vec3`, from which the distance to the viewpoint of a player counts. |
| `priority` | number | `1` | How soon the changes of an object travel when they do not all fit, compared with the other objects. |
| `radius` | number | `0` | The distance from the viewpoint of a player within which it receives the object, or `0` for any distance. It needs a `position`. |

Each table of `fields` describes one field:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | Required | The name of the field, which no other field of the type has. |
| `kind` | string | `'number'` | What the field holds: `'boolean'`, `'integer'`, `'number'`, `'vec2'`, `'vec3'`, `'quat'`, `'color'` or `'string'`. |
| `min`, `max` | number | None | The smallest and the largest value of an integer, a number or each component of a vector or a color. An integer without a range takes 32 bits with a sign, and a color without one goes from `0` to `1`. |
| `precision` | number | None | The step between two values of a number or a component, and the largest error in radians of a rotation. A number with a range and no precision takes 16 bits, and one with neither travels as a float of 32 bits. |
| `maxSize` | integer | `64` | The most bytes of a string, up to `255`. |
| `audience` | string | `'everyone'` | Who receives the field: `'everyone'`, only the `'owner'` of the object, such as its ammunition, or the `'others'`, which is everyone but the owner. |
| `writer` | string | `'authority'` | Who writes the field: the `'authority'`, or the `'owner'` of the object while a player owns it, such as the direction that a player looks in. |
| `interpolate` | boolean | `false` | Whether a player shows the values between two received steps, for a number, a vector, a rotation or a color. |
| `snapDistance` | number | `0` | The change between two received steps from which the value jumps instead of moving, such as a teleport, in the unit of the field, or `0` for a value that never jumps. |
| `notify` | boolean | `false` | Whether [`state:update`](#stateupdatestep) returns an event when the value that this player shows changes. |
| `initial` | any | See the meaning | The value of a new object that nobody wrote yet. Without it, the value is `false`, `0` or the end of the range closest to it, a rotation without a turn, white or an empty string. |

```lua
local net = require('haylen.net')

local types = {
    {
        name = 'soldier',
        position = 'position',
        radius = 80,
        fields = {
            {name = 'position', kind = 'vec3', min = -500, max = 500, precision = 0.01, interpolate = true, snapDistance = 5},
            {name = 'heading', kind = 'quat', precision = 0.002, interpolate = true},
            {name = 'health', kind = 'integer', min = 0, max = 100, initial = 100, notify = true},
            {name = 'ammunition', kind = 'integer', min = 0, max = 999, audience = 'owner'},
            {name = 'aim', min = -1.6, max = 1.6, precision = 0.01, writer = 'owner', interpolate = true},
        },
    },
}

local server = net.newStateReplicator({types = types, authority = true})
local client = net.newStateReplicator({types = types, localPlayer = 2})
```

### net.newPeer(transport, role, options)

Opens a [`Peer`](#peer) of the transport that a plugin added under the name `transport`, such as `'store-network.Relay'`, with the `role` `'server'`, `'client'` or `'member'`. The table `options` goes to the transport, and each transport documents its keys, such as the address of a server, besides `owner`, which stays with the engine: an object, such as a scene, whose end closes the peer, or the [default owner](events.md#owners) without one. The peer returns at once and reports the players it reaches through [`peer:receive`](#peerreceive). The [network architecture guide](../network/architecture.md#transports-of-plugins) explains the transports of plugins. The peer ends when the plugin removes the transport: `peer:receive` tells of every player that leaves, and `peer:send` then fails with the code `notOpen`.

```lua
local net = require('haylen.net')

local server = net.newPeer('store-network.Relay', 'server', {region = 'south'})
local client = net.newPeer('store-network.Relay', 'client')
```

A name that no plugin added raises an error that names it, and a transport that refuses the role or the options raises the sentence of its plugin.

### net.addSharedPeer(name, peer, options)

Shares the open [`Peer`](#peer) `peer` with the plugins of the app under the string `name`, such as `'my-game.Match'`, and returns a [`Connection`](signal.md#connection). The name holds a word of the app, a dot and a word. The peer is shared until it closes, the connection disconnects or its owner ends. The app keeps the peer. A message is read once, so either the app or the plugin calls [`peer:receive`](#peerreceive), as [shared peers](../network/architecture.md#shared-peers) explains.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end stops the sharing, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. |

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('ws://127.0.0.1:7400')
local peer = socket:addPeer()
local shared = net.addSharedPeer('my-game.Match', peer)

-- The plugin finds the peer no more, and the app goes on with it.
shared:disconnect()
```

### net.findSharedPeer(name)

Returns the [`Peer`](#peer) that a plugin or the app shares under the string `name`, or `nil` while nobody shares one. Find it once and keep it. Closing it leaves the shared peer open. Once nobody shares the peer anymore, [`peer:receive`](#peerreceive) tells of every player that leaves, and [`peer:send`](#peersendplayer-data-options) fails with the code `notOpen`.

```lua
local net = require('haylen.net')

local match = net.findSharedPeer('store-network.Match')
if match then
    match:send(1, 'ready')
end
```

### net.hostLobby(matchmaker, options)

Hosts a new lobby on the matchmaker that a plugin added under the name `matchmaker`, such as `'store-network.Lobbies'`, and returns the [`Lobby`](#lobby) of the player, who owns it. The lobby starts in the state `'entering'` and turns `'entered'` once the matchmaker made it, or `'failed'`. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maxMembers` | integer | `4` | The members that the lobby holds at most, the host among them. |
| `visibility` | string | `'public'` | Who finds the lobby in a search: `'public'` for everyone, `'friends'` for the friends of the host on the service and `'private'` for nobody, so only its ID or its invite code lets a player join. |
| `data` | table | none | The data of the lobby, a map of strings, numbers and booleans that searches filter by. |
| `memberData` | table | none | What the player shows the other members, a map of strings, numbers and booleans, such as its team. [`lobby:replaceMemberData`](#lobbyreplacememberdatadata) changes it. |
| `appVersion` | string | the `version` of `haylen.json` | The version of the app that the players of the lobby share. A player with another one never enters the lobby, as [versions of the app](../network/multiplayer.md#versions-of-the-app) explains. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, with whose end the player leaves the lobby. |

```lua
local net = require('haylen.net')

local lobby = net.hostLobby('store-network.Lobbies', {maxMembers = 2, visibility = 'friends', data = {mode = 'duel'}})
print(lobby.state, lobby.inviteCode)
```

### net.joinLobby(matchmaker, lobby, options)

Joins the lobby with the ID or the invite code `lobby` on the matchmaker of the name `matchmaker` and returns the [`Lobby`](#lobby) of the player. It starts in the state `'entering'` and turns `'entered'` once the player is in, or `'failed'`, such as for a lobby that is full, locked, gone or of another version, with the reason in [`lobby.failure`](#lobbyfailure). The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `memberData` | table | none | What the player shows the other members, a map of strings, numbers and booleans, such as its team. [`lobby:replaceMemberData`](#lobbyreplacememberdatadata) changes it. |
| `appVersion` | string | the `version` of `haylen.json` | The version of the app of this player. A lobby of another version fails with the code `versionMismatch`, as [versions of the app](../network/multiplayer.md#versions-of-the-app) explains. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, with whose end the player leaves the lobby. |

```lua
local net = require('haylen.net')

local lobby = net.joinLobby('store-network.Lobbies', 'K7QX')
if lobby.state == 'failed' then
    print(lobby.failure.message)
end
```

### net.joinOrHostLobby(matchmaker, options)

Joins a public lobby that holds the values of `filter`, or hosts a new one when none has room, and returns the [`Lobby`](#lobby) of the player. This is the call behind a button that says "Play". The matchmaker decides it in one step, so many players may ask at once and none fails because another one took the last place. A lobby server picks the lobby with the most members, so lobbies fill up one after the other. The table `options` is optional and takes those of [`net.hostLobby`](#nethostlobbymatchmaker-options), which describe the new lobby, and one more:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `filter` | table | none | A map of the values that the data of the lobby holds under the same keys. The `data` of a new lobby takes them too, so the next player with the same filter finds it. Without it, every public lobby with room fits. |

A `lobby:close()` gives the search up at any moment, and a lobby that was just made for the player ends with it. After it entered, `lobby.owner == lobby.localMember` tells whether the player hosts the lobby.

```lua
local net = require('haylen.net')

local lobby = net.joinOrHostLobby('store-network.Lobbies', {filter = {mode = 'duel'}, maxMembers = 2, memberData = {level = 7}})
```

### net.findLobbiesAsync(matchmaker, options)

Searches the lobbies of the matchmaker of the name `matchmaker` that the player may join and returns a promise of their list. Each item is a table with `id`, the ID that [`net.joinLobby`](#netjoinlobbymatchmaker-lobby-options) takes, `memberCount`, the number of its members, `maxMembers` and `data`. The search leaves out a lobby that is locked or full. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `filter` | table | none | A map of the values that the data of every lobby found holds under the same keys. Without it, the search finds every lobby. |
| `appVersion` | string | the `version` of `haylen.json` | The version of the app of this player. The search leaves out the lobbies of another version. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end gives the search up. |
| `cancel` | `haylen.Cancellation` | none | A cancellation whose `cancel` gives the search up. |

A search that is given up rejects with the code `cancelled`, and a search that the matchmaker could not run rejects with its sentence and the code that the matchmaker gave, or `failed`. A matchmaker that leaves the app or lets the search go without an answer fails it with the code `failed` too.

```lua
local async = require('async')
local net = require('haylen.net')

async.spawn(function()
    local found, message = net.findLobbiesAsync('store-network.Lobbies', {filter = {mode = 'duel'}}):await()
    if not found then
        print(message)
        return
    end
    for _, info in ipairs(found) do
        print(info.id .. ' holds ' .. info.memberCount .. ' of ' .. info.maxMembers .. ' players.')
    end
end)
```

### net.newLobbyServer(options)

Makes a [`LobbyServer`](#lobbyserver), the meeting place of the players of a game, which an app serves itself, usually as a [dedicated server](../network/dedicated-server.md#a-lobby-server). The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maxLobbies` | integer | `1000` | The lobbies that the server holds at once. |
| `maxMembers` | integer | `64` | The members that one lobby may ask for. |
| `maxLobbiesPerPlayer` | integer | `4` | The lobbies that one player is in at once. |
| `maxRequestsPerSecond` | number | `100` | The requests that one player makes in a second, `10` or more, where a search counts as ten. A player that asks for more loses its connection. |
| `maxBytesPerSecond` | number | `1048576` | The bytes that the server carries for one player in a second, `262144` or more. A message and a signal of a direct connection count their bytes, and new data of a lobby counts its bytes once for each member. The peers of the players keep to them by themselves: a reliable message waits for its turn and an unreliable one is lost, and once more than 4 MB wait, `peer:send` fails with the code `busy`. New data has no such brake, so an owner that changes it for seconds on end beyond them leaves its lobby. |
| `maxFailedJoinsPerMinute` | number | `10` | The joins of one player that name no lobby, `1` or more, at once and then in each minute. Beyond them the server refuses every join of the player until time makes room. |
| `maxAddressFailedJoinsPerMinute` | number | `60` | The same limit for all the players of one address together, so nobody tries invite codes over many connections. The addresses of one IPv6 network count as one, and players behind one router or one proxy share an address. |
| `greetingTimeout` | number | `5` | The seconds that a new connection has to greet the server as a player, above `0`. `net.connectLobbies` greets by itself as soon as its peer joined, so only connections that never become a player end, and they cannot fill the `maxConnections` of the server. |
| `resumeWindow` | number | `60` | The seconds in which a player whose connection ended comes back to its lobbies, `0` or more, where `0` lets no player come back. Meanwhile the other members see it with [`connected`](#lobbymembers) `false`, and it keeps its place, its member number and the lobby that it owns. After them it leaves. A lobby whose members are all away ends earlier once the server holds `maxLobbies` and a player hosts another one. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the server. |

```lua
local net = require('haylen.net')

local sockets = net.newWebSocketServer({port = 7400})
local lobbies = net.newLobbyServer({maxMembers = 8})
lobbies:addPeer(sockets:addPeer())
```

### net.connectLobbies(name, options)

Connects the player to a lobby server and returns a [`LobbyConnection`](#lobbyconnection). While it lasts, the lobbies of the server are a matchmaker of the name `name`, which [`net.hostLobby`](#nethostlobbymatchmaker-options), [`net.joinLobby`](#netjoinlobbymatchmaker-lobby-options) and [`net.findLobbiesAsync`](#netfindlobbiesasyncmatchmaker-options) take, and a transport of the same name, whose peers join the members of a lobby through [`net.newPeer`](#netnewpeertransport-role-options). The name is the id of the app or of a plugin, a dot and a word, such as `'my-game.Lobbies'`. The functions work at once, and what they ask waits for the connection.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `peer` | `haylen.Peer` | Required | The peer of a client that reaches the server, of any transport. The connection takes it, so the app no longer uses it. The peer of a WebSocket with [`reconnect`](#reconnection) and the one of a UDP session come back by themselves after a lost connection, and the lobbies with them. |
| `playerName` | string | `''` | The name of the player that the other members of a lobby see, up to 128 bytes. |
| `direct` | boolean | `true` | Whether the peers of a lobby look for a direct connection to each player, over UDP between two native apps and over WebRTC when one of them runs in a page. With `false` the server carries every message, and no player learns the address of another one. |
| `iceServers` | table | none | The STUN and TURN servers that help direct connections open, as in [`net.newWebRtcSession`](#netnewwebrtcsessionoptions). Native apps ask those that start with `stun:`, such as the UDP session of the lobby server itself, and without one they connect directly only through `localAddresses`. |
| `localAddresses` | boolean | `false` | Whether the members of a lobby learn the addresses of this player inside its own network, so two players of one house reach each other directly. |
| `connectTimeout` | number | `10` | The seconds within which `peer` has to reach the server, above `0`, over any transport. A WebSocket with `reconnect` tries again until then. After them, or as soon as the connection of `peer` fails for good, the connection closes with the message `The lobby server did not answer.`. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end closes the connection. |

The transport takes the option `lobby` with the ID of a lobby that the player entered. Any member opens a peer with the role `'member'`, which reaches every other one, or the owner opens the `'server'` and the others the `'client'`. The ID of each player is the number of its member, so `peer.localPlayer` is `tonumber(lobby.localMember)`. A message goes through the server until a direct connection to its player opens, and again if that connection ends, without being lost or reordered.

```lua
local net = require('haylen.net')

local Scene = {}

function Scene:enter()
    local socket = net.connectWebSocket('wss://play.example.com', {reconnect = true})
    net.connectLobbies('my-game.Lobbies', {peer = socket:addPeer(), playerName = 'Ana', owner = self})
    self.lobby = net.hostLobby('my-game.Lobbies', {maxMembers = 4, data = {mode = 'race'}})
end

function Scene:update(dt)
    if not self.peer and self.lobby.state == 'entered' then
        self.peer = net.newPeer('my-game.Lobbies', 'member', {lobby = self.lobby.id})
    end
end

return Scene
```

### net.signInAsync(authenticator, options)

Signs the player in with the authenticator that a plugin added under the name `authenticator`, such as `'store-network.Account'`, and returns a promise of the account, a table with `id`, `name`, the name that the service shows, and `ticket`, a string of bytes that a server of the game checks with the service. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `parameters` | table | none | A map that goes to the authenticator as it is, whose keys it documents, such as whether it signs in without showing anything. |
| `owner` | table or userdata | the [default owner](events.md#owners) | An object, such as a scene, whose end gives the sign-in up. |
| `cancel` | `haylen.Cancellation` | none | A cancellation whose `cancel` gives the sign-in up. |

A sign-in that fails rejects with the sentence of the authenticator and its code: `cancelled` when the player turned the sign-in down, `refused` when the service does not let the account in, `offline` when the service cannot be reached, `sessionExpired` when the saved sign-in ran out, `unsupported` when the device lacks the service, `failed` for anything else or a code of the plugin. The [guide](../network/architecture.md#authenticators-of-plugins) says what to do for each one. A sign-in that is given up rejects with the code `cancelled` too, which never reaches the error screen. An authenticator that leaves the app or lets the sign-in go without an answer fails it with the code `failed` too.

```lua
local async = require('async')
local net = require('haylen.net')

async.spawn(function()
    local account, message, failure = net.signInAsync('store-network.Account', {parameters = {silent = true}}):await()
    if account then
        print('Welcome, ' .. account.name .. '.')
    elseif failure.code == 'cancelled' then
        print('Playing as a guest.')
    elseif failure.code == 'offline' then
        print('Signing in once the network is back.')
    else
        print(message)
    end
end)
```

### net.signOut(authenticator)

Ends the session of the account with the authenticator of the name `authenticator`.

```lua
local net = require('haylen.net')

net.signOut('store-network.Account')
```

### net.sessionKeys()

Makes a static key pair of a server from random bytes of the system and returns the table `{secretKey = bytes, publicKey = bytes}`, each a string of 32 bytes. The server keeps the secret key in its option `secretKey`, and its clients take the public key in their option `serverKey`. The module `crypto` of Varn turns the keys into text to keep them in a file, with `crypto.hexEncode` and `crypto.hexDecode`.

```lua
local net = require('haylen.net')
local crypto = require('crypto')

local keys = net.sessionKeys()
print(crypto.hexEncode(keys.publicKey))
```

### net.tokenKeys()

Makes the Ed25519 key pair of a backend that signs connect tokens and returns the table `{secretKey = bytes, publicKey = bytes}`, each a string of 32 bytes. The secret key stays on the backend, and the servers take the public key in their option `tokenKey`.

```lua
local net = require('haylen.net')

local backend = net.tokenKeys()
local server = net.newUdpSession({role = 'server', port = 7400, tokenKey = backend.publicKey, serverName = 'eu-1'})
```

### net.connectToken(secretKey, options)

Signs a connect token with the secret key of a backend and returns it as a string of bytes, which the backend hands the player, such as in the answer of a request of matchmaking. A token lets one player join the server that it names once, until it expires. The [network architecture guide](../network/architecture.md#connect-tokens) describes its bytes, so a backend in any language writes it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `server` | string | none | The `serverName` of the server that the token lets the player join, of 1 to 255 bytes. |
| `expiresIn` | number | none | The seconds after the time of the system in which the token expires, above `0` and at most 100 years. A short time, such as 30 seconds, keeps a token that leaked from being of use for long. |
| `data` | string | `''` | Bytes of the backend that the server reads with [`session:tokenData`](#sessiontokendataplayer), such as the account of the player, at most 677 bytes. |

```lua
local net = require('haylen.net')

local backend = net.tokenKeys()
local token = net.connectToken(backend.secretKey, {server = 'eu-1', expiresIn = 30, data = 'account-7'})
local session = net.newUdpSession({host = 'eu-1.example.com', port = 7400, token = token})
```

### net.verifyConnectToken(token, publicKey)

Returns the claims `{server, expiresAt, data}` of a token whose signature the public key verifies, where `expiresAt` is the Unix time in seconds, and `nil` for a token that breaks the form or that another key signed. A server checks its tokens on its own, so this function serves tools and backends that read a token.

```lua
local net = require('haylen.net')

local backend = net.tokenKeys()
local token = net.connectToken(backend.secretKey, {server = 'eu-1', expiresIn = 30})
local claims = net.verifyConnectToken(token, backend.publicKey)
if claims then
    print(claims.server .. ' until ' .. claims.expiresAt)
end
```

### Reconnection

A socket opened with the option `reconnect` connects again on its own when the connection drops or an attempt fails, until the app closes it. It waits before every attempt. The first attempt waits `initialDelay`, and every further attempt waits `multiplier` times longer, up to `maxDelay`. Then `jitter` shortens each wait at random by up to that fraction, so many players who lost the same server do not all retry at the same moment. A connection that opens starts the count over. After `maxAttempts` failed attempts in a row the socket gives up and reports `closed` with the code of the last failure, and `0` never gives up. Reconnection works the same way on native builds and in the browser.

| Reconnect key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `initialDelay` | number | `0.5` | Seconds before the first attempt, from `0` up. |
| `maxDelay` | number | `30` | The longest wait in seconds, at least `initialDelay`. |
| `multiplier` | number | `2` | How much longer each wait is than the one before, at least `1`. |
| `jitter` | number | `0.5` | A fraction from `0` to `1` that shortens each wait at random. |
| `maxAttempts` | integer | `0` | Failed attempts in a row before the socket closes, where `0` never gives up. |

While it reconnects, the socket keeps its listeners. Each lost connection reports `disconnected`, each planned attempt reports `reconnecting` with the attempt number and the wait, and each connection that opens reports `connected` again. Sending while the socket is not open raises an error, so an app keeps what it wants to send until the next `connected`.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/lobby', {reconnect = {initialDelay = 1, maxDelay = 20, maxAttempts = 10}})

socket:on('connected', function()
    socket:send('{"type": "hello"}')
end)

socket:on('disconnected', function(code, reason)
    print('Connection lost with code ' .. code .. '.')
end)

socket:on('reconnecting', function(attempt, delay)
    print(string.format('Attempt %d in %.1f seconds.', attempt, delay))
end)

socket:on('closed', function(code)
    print('Gave up with code ' .. code .. '.')
end)
```

## WebSocket

A `WebSocket`, named `haylen.WebSocket` in messages, is the socket that [`net.connectWebSocket`](#netconnectwebsocketurl-options) returns. It reports what happens through the [events](#events) that `socket:on` listens to. The engine keeps it alive until it closes, so an app may keep only its listeners. After its `closed` event it drops its listeners and reports nothing more. The [networking guide](../network/networking.md#how-a-socket-lives) explains its threads and what happens when the app restarts. Reading a member that it does not have raises `The type "haylen.WebSocket" has no member "<name>".`.

### socket:on(event, listener, options)

Calls `listener` every time the socket reports `event`, and returns a [`Connection`](signal.md#connection) of `haylen.signal`. Its method `disconnect()` stops the listener, and its property `connected` is `true` until then. The [events](#events) section lists each event with the arguments of its listener.

The table `options` may hold an `owner`, a table or a userdata such as a scene, and the listener ends with it, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. Without an `owner`, a listener that a module adds at its top level in development belongs to that module, so a [reload](hot-reload.md) of the module ends it. An unknown option raises `Unknown option "<name>".`, and an unknown event raises `The WebSocket has no event "<event>". Its events are "connected", "message", "pong", "disconnected", "reconnecting", "closed" and "error".`. An error raised inside a listener stops the app and shows the error screen with the message and its stack trace.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match')
local messages = socket:on('message', function(data, binary)
    print((binary and 'Binary, ' or 'Text, ') .. #data .. ' bytes.')
end)

local function stopListening()
    messages:disconnect()
end

-- A listener owned by a scene ends when the scene unloads.
local lobby = {}
function lobby:load()
    socket:on('message', function(data) print('The lobby heard ' .. data) end, {owner = self})
end
```

### socket:send(text)

Sends `text` as a text message. The text should be valid UTF-8, which browsers require. Sending while the socket is not open raises `The WebSocket to "<url>" is not open.`, so send from the `connected` event on.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match')
socket:on('connected', function()
    socket:send('{"type": "ready"}')
end)
```

### socket:sendBinary(bytes)

Sends the Lua string `bytes` as a binary message, byte for byte. Sending while the socket is not open raises `The WebSocket to "<url>" is not open.`.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/state')
socket:on('connected', function()
    socket:sendBinary(string.pack('<I2ff', 7, 120.5, 48.25))
end)
```

### socket:ping(payload)

Sends a ping frame with the string `payload`, an empty string by default. The server answers with a pong frame that carries the same payload to the `pong` event. A ping without an answer tells a dead connection apart from a quiet one, which the option `keepAlive` of [`net.connectWebSocket`](#netconnectwebsocketurl-options) does by itself. Native builds send the ping themselves.

Browsers answer the pings of a server on their own, but they give pages no way to send one. So in the browser build `ping` raises `The WebSockets of this platform cannot send ping frames.`, and an app that needs a heartbeat there sends an ordinary message that its server answers. Pinging while the socket is not open raises `The WebSocket to "<url>" is not open.`, and a payload longer than 125 bytes raises `A WebSocket ping carries at most 125 bytes.`.

```lua
local net = require('haylen.net')
local timer = require('haylen.timer')

-- Pings every 5 seconds and gives up on a connection that left three pings in a row unanswered.
local socket = net.connectWebSocket('wss://game.example.com/match')
local unanswered = 0
local heartbeat
socket:on('connected', function()
    heartbeat = timer.every(5, function()
        if unanswered == 3 then
            socket:close(4000, 'No answer.')
            return
        end
        unanswered = unanswered + 1
        socket:ping('heartbeat')
    end)
end)
socket:on('disconnected', function()
    heartbeat:cancel()
end)
socket:on('pong', function(payload)
    unanswered = 0
end)
```

### socket:close(code, reason)

Starts the closing handshake with `code`, `1000` by default, and `reason`, an empty string by default. The state becomes `'closing'` at once, and the `closed` event reports the end. Calling it on a socket that is already closing or closed does nothing. A call during the wait of a reconnecting socket ends the socket at once with the code it gives.

The code must be `1000` or between `3000` and `4999`, or it raises `A WebSocket closes with code 1000 or a code between 3000 and 4999.`. A code beyond the 32-bit integers raises `bad argument #1 to 'close' (integer out of range)`, and a reason longer than 123 bytes raises `A WebSocket close reason fits in 123 bytes.`.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match')
socket:on('message', function(data, binary)
    if data == 'match over' then
        socket:close(4000, 'Finished.')
    end
end)
socket:on('closed', function(code, reason)
    print('Left the match with code ' .. code .. '.')
end)
```

### socket:addPeer()

Makes the [peer](#peer) of a client of a session over the socket and returns it. The peer joins the server of [`net.newWebSocketServer`](#netnewwebsocketserveroptions), or a server of another language that speaks its form, once the welcome of the server arrives, and its `localPlayer` is the ID that the welcome gives, `0` before. Every message of the socket then reaches the peer, and the `message` event hears none. A socket with the option `reconnect` brings the peer back after a lost connection: the peer hears its server leave, and once the socket connected again it hears the server join. Within the `resumeWindow` of the server it is the same player with the same `localPlayer`, and after it, or on a server that started again, it is a new one. The field `returned` of the event [`joined`](#peerreceive) tells which. The client speaks first, so add the peer at any time before the app sends or expects something else on the socket. A server that breaks the form of the messages reaches the `error` event with a sentence that says why, and the socket closes. The peer hears the server leave when the connection ends, and closing the peer closes the socket.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('ws://192.168.1.20:7400')
local client = socket:addPeer()
local Scene = {}

function Scene:update(dt)
    for _, event in ipairs(client:receive()) do
        if event.kind == 'joined' then
            print('Joined as player ' .. client.localPlayer .. '.')
        end
    end
end

return Scene
```

### Properties

#### socket.state

Read-only string with the [state](#states) of the socket.

```lua
local net = require('haylen.net')
local scene = require('haylen.scene')

local socket = net.connectWebSocket('wss://game.example.com/match')

scene.push({
    update = function(self, dt)
        if socket.state ~= self.lastState then
            self.lastState = socket.state
            print('The socket is ' .. socket.state .. '.')
        end
    end,
})
```

#### socket.url

Read-only string with the address that the socket was opened with.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match')
socket:on('error', function(failure)
    print('Could not reach ' .. socket.url .. '. ' .. failure.message)
end)
```

#### socket.attempt

Read-only integer with the attempts made since the connection was last open. It is `0` while the connection is open and before the first reconnection.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match', {reconnect = {maxAttempts = 5}})
socket:on('reconnecting', function()
    print('Attempt ' .. socket.attempt .. ' of 5.')
end)
```

#### socket.bufferedAmount

Read-only integer with the bytes of the messages sent on the current connection that still wait to go out to the network. Each `send` and `sendBinary` adds the size of its message at once, and the bytes that went out leave the count only at the start of a frame, when the socket delivers its events. So the value never changes on its own while the code of a frame runs, as in browsers. An app that sends a lot, such as a stream of positions or a large upload in pieces, sends the next piece only while this stays low. So it never sends faster than the connection carries and never piles up memory. It is `0` without a connection, and in the browser it is the `bufferedAmount` of the WebSocket of the page.

```lua
local net = require('haylen.net')
local scene = require('haylen.scene')

-- Sends a recording in pieces of 64 KiB, at most 1 MiB ahead of the network.
local socket = net.connectWebSocket('wss://game.example.com/replays')
local recording = string.rep('frame', 400000)
local offset = 1
scene.push({
    update = function(self, dt)
        while socket.state == 'open' and offset <= #recording and socket.bufferedAmount < 1024 * 1024 do
            socket:sendBinary(recording:sub(offset, offset + 65535))
            offset = offset + 65536
        end
    end,
})
```

#### socket.roundTrip

Read-only number with the seconds between the last [`socket:ping`](#socketpingpayload) and the pong that answered its payload, or `nil` before a pong answered a ping. A pong that the server sends on its own changes nothing, and the browser build, which cannot ping, always reads `nil`.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match')
socket:on('pong', function()
    print(string.format('Ping %.0f ms.', socket.roundTrip * 1000))
end)
socket:on('connected', function()
    socket:ping()
end)
```

#### socket.protocol

Read-only string with the subprotocol that the server picked from `protocols`. It is empty until the socket opens, and when the server picked none.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match', {protocols = {'match.v2', 'match.v1'}})
socket:on('connected', function()
    if socket.protocol == 'match.v1' then
        print('The server is an older one.')
    end
end)
```

### States

The property `socket.state` is one of these names.

| State | Meaning |
| --- | --- |
| `'connecting'` | The socket is connecting. It starts in this state, and a reconnecting socket returns to it for every attempt. |
| `'open'` | The connection is up, and `send` works. |
| `'reconnecting'` | The connection dropped or an attempt failed, and the socket waits for its next attempt. |
| `'closing'` | The method `close` was called, and the closing handshake runs. A socket closed while it connects stays in this state until its `closed` event and never reports `connected`, as in browsers. |
| `'closed'` | The connection is over. The `closed` event reports it, and the `disconnected` listeners of a socket that does not reconnect already see this state. |

### Close codes

The `closed` and `disconnected` events report the code of the closing handshake.

| Code | Meaning |
| --- | --- |
| `1000` | Normal closure. The method `close()` sends it by default, and a server that answers a close usually echoes the code it received or sends `1000`. |
| `1001` | Going away. A native socket that is dropped while open sends it to the server. |
| `1005` | The close frame of the server carried no code, on native builds. |
| `1006` | Abnormal closure. The connection failed, dropped without a close frame, or the server did not finish the closing handshake within 5 seconds on native builds. An `error` event comes first when the connection failed. |
| `1009` | Message too big. On native builds the socket ends the connection with it when the server sends a message larger than `maxMessageSize`, after an `error` event. |
| `3000` to `4999` | Codes that the app and its server define. The method `close()` accepts them. |

Other codes that a server sends, such as `1008` or `1011`, reach the events as they are.

## MessagePack

A `MessagePack`, named `haylen.MessagePack` in messages, is the codec that [`net.newMessagePack`](#netnewmessagepackoptions) makes, with extensions of its own. Its methods take the same values and options as the functions of the module, and write and read the extensions of the codec besides.

### codec:encode(value)

Encodes a Lua value as [`net.encodeMessagePack`](#netencodemessagepackvalue) does, and writes a table or userdata whose metatable an extension of the codec encodes as that extension.

```lua
local packed = codec:encode({at = setmetatable({x = 3, y = -4}, Point)})
```

### codec:decode(bytes, options)

Decodes one value as [`net.decodeMessagePack`](#netdecodemessagepackbytes-options) does, with the same options, and turns an extension whose type an extension of the codec decodes into the value of its `decode`.

```lua
local value = codec:decode(packed, {largeIntegers = 'signed'})
```

### codec:decodeAsync(bytes, options)

Decodes as [`net.decodeMessagePackAsync`](#netdecodemessagepackasyncbytes-options) does, with the same options, and runs the decoders of the extensions of the codec on the frame thread. The promise holds the codec until it settles.

```lua
local async = require('async')

async.spawn(function()
    local value = codec:decodeAsync(packed):await()
    print(value.at.x) -- 3
end)
```

## MessagePackTimestamp

A `MessagePackTimestamp`, named `haylen.MessagePackTimestamp` in messages, is the instant of the timestamp of MessagePack, the extension of type `-1` of its specification, which [`net.messagePackTimestamp`](#netmessagepacktimestampseconds-nanoseconds) makes and every decode of a timestamp returns. Every encode writes it in the shortest of its three forms that holds it: 4 bytes for whole seconds from `0` to `4294967295`, 8 bytes for seconds from `0` to `17179869183` with nanoseconds, and 12 bytes for every other instant. Two timestamps compare with `==`, `<` and `<=` by their seconds and then their nanoseconds, and `tostring` writes `MessagePackTimestamp(<seconds>, <nanoseconds>)`.

### Properties

#### timestamp.seconds

Read-only integer with the seconds since the start of 1970 in UTC, which are negative before it.

```lua
local datetime = require('datetime')

print(datetime.fromUnix(timestamp.seconds):iso())
```

#### timestamp.nanoseconds

Read-only integer with the nanoseconds within the second, from `0` to `999999999`.

```lua
local millis = timestamp.seconds * 1000 + timestamp.nanoseconds // 1000000
```

## LocalNetwork

A `LocalNetwork`, named `haylen.LocalNetwork` in messages, is the network that [`net.newLocalNetwork`](#netnewlocalnetworkoptions) makes. Its peers keep it alive.

### network:addPeer(role)

Adds a peer with the next player ID, from `1` up, and returns it. The `role` is `'server'`, `'client'` or `'member'`. A network holds one server with its clients, where the server comes first, or members that all reach each other. Every peer that the new one reaches hears it join one latency later, and it hears each of them.

```lua
local net = require('haylen.net')

local network = net.newLocalNetwork({latency = 0.03})
local members = {network:addPeer('member'), network:addPeer('member')}
```

### network:advance(seconds)

Moves the clock of the network by `seconds` and hands each peer what arrived meanwhile, which [`peer:receive`](#peerreceive) then returns. Call it once for each step of the match, such as from `update` with the time of the frame.

```lua
local net = require('haylen.net')

local network = net.newLocalNetwork({latency = 0.05})
local Scene = {}

function Scene:update(dt)
    network:advance(dt)
end

return Scene
```

### Properties

#### network.time

Read-only number with the seconds that the network advanced since it was made.

```lua
local net = require('haylen.net')

local network = net.newLocalNetwork()
network:advance(0.25)
print(network.time) -- 0.25
```

## Peer

A `Peer`, named `haylen.Peer` in messages, is the connection of one player to a session of players. The peers of every transport have the same methods, so code that plays a match runs on the local network and on the network alike. Messages are strings of bytes, such as the bytes of [`net.encodeMessagePack`](#netencodemessagepackvalue). The [network architecture guide](../network/architecture.md#the-peer) explains roles, channels and events. Once closed, a peer raises `The peer is closed.` for every call.

### peer:send(player, data, options)

Sends the string `data` to the player with the ID `player`, which the peer reaches: a client reaches the server, the server reaches each client, and a member reaches every other member. The option `channel` picks how the message travels, `'reliableOrdered'` by default.

| Channel | Meaning |
| --- | --- |
| `'reliableOrdered'` | Every message arrives once, in the order it was sent. |
| `'reliableUnordered'` | Every message arrives once, in any order. |
| `'unreliable'` | A message arrives at most once, in any order, or never, which suits a state that the next message replaces. |

A server keeps up to 16 MiB of reliable messages for a client that is slow to take them, and a client with more leaves, as [the guide](../network/architecture.md#a-client-that-does-not-keep-up) explains.

```lua
local net = require('haylen.net')

local network = net.newLocalNetwork()
local server = network:addPeer('server')
local client = network:addPeer('client')
client:send(server.localPlayer, net.encodeMessagePack({x = 4, y = 2}), {channel = 'unreliable'})
```

### peer:receive()

Returns the list of the events that arrived since the last call, in the order they arrived. Each event is a table with `kind` and `player`, and a message adds `channel` and `data`.

| Kind | Meaning |
| --- | --- |
| `'joined'` | The player `player` became reachable. The field `returned` is `true` for a player that lost its connection before and came back to its place, and `false` for a new one. The server of WebSockets, of WebTransport or of a UDP session also names the numeric `address` that it sees the player at, such as `'203.0.113.7'`, for a limit or a ban of its own. Behind a proxy it is the address of the proxy. |
| `'left'` | The player `player` is no longer reachable. The field `mayReturn` is `true` when only its connection was lost and its place waits for it, for the `resumeWindow` of the server, and `false` when it is gone for good. A player that may return and does not leaves a second time, without `mayReturn`, as soon as nobody waits for it any more: its time ran out, its server started again or the connection gave up. A message to it is lost until the next call of `peer:receive`, so the code that answers the messages of this list needs no check, and raises an error from then on. A client whose connection ended for good before it reached its server hears this once too, with the `player` `0` where it never learned the ID of the server, as over a WebSocket or in a lobby. |
| `'received'` | A message of the player `player` arrived on `channel` with the bytes `data`. |

```lua
for _, event in ipairs(server:receive()) do
    if event.kind == 'received' then
        print('Player ' .. event.player .. ' sent ' .. #event.data .. ' bytes.')
    end
end
```

### peer:maxMessageSize(channel)

Returns the largest message in bytes that one send carries on the channel. The client of a WebSocket learns it from the server as it connects, and so does the client of a WebTransport session for the channel `'unreliable'`, so it is `0` before.

```lua
print(client:maxMessageSize('unreliable')) -- 1200
```

### peer:stats(player)

Returns how the connection to a player performs, as a table with `roundTrip`, the seconds that a message and its answer take, `loss`, the share of the packets lost from `0` to `1`, and `sentBytes` and `receivedBytes`, and `relayed`, whether a server between the two players carries the messages, as a [lobby server](#netconnectlobbiesname-options) does while no direct connection is open. A peer of WebRTC reports the round trip that the browser or the engine measures, and a loss of `0`, since its reliable channels send again what was lost. A peer of a WebSocket loses nothing, and its round trip is the one of the last ping of the socket of a client, and `0` on the server.

```lua
local stats = client:stats(server.localPlayer)
print(string.format('Ping %.0f ms.', stats.roundTrip * 1000))
```

### peer:disconnect(player)

Ends the connection to a player that the peer reaches. Both sides then hear that the other left: a server drops a client this way, and a client leaves its session by naming the server.

```lua
server:disconnect(2)
```

### peer:startRecording(options)

Starts recording what the peer hears and sends, with the time of each event. The players that it reaches already join at the start of the recording. The option `maxBytes`, 64 MiB by default, bounds the bytes of the recording, past which it takes nothing more and the log warns. A peer that closes drops the recording that it still makes, so stop the recording first.

```lua
server:startRecording({maxBytes = 8 * 1024 * 1024})
```

### peer:stopRecording()

Ends the recording of the peer and returns it as a string of bytes, which [`net.newReplay`](#netnewreplayrecording) plays.

```lua
local storage = require('haylen.storage')

storage.writeText('final.match', server:stopRecording())
```

### peer:close()

Leaves the session, and every peer that this one reached hears it leave. Closing a closed peer does nothing, and a peer that the app no longer holds closes when Lua collects it.

```lua
client:close()
```

### Properties

#### peer.localPlayer

Read-only integer with the ID of the player of this peer, which is above `0` and unique in its session.

```lua
print(client.localPlayer) -- 2
```

#### peer.role

Read-only string with the place of the peer in its session: `'server'`, `'client'` or `'member'`.

```lua
print(server.role) -- server
```

## MatchReplay

A `MatchReplay`, named `haylen.MatchReplay` in messages, is the recording of a match that [`net.newReplay`](#netnewreplayrecording) reads. It plays without a network: its peer hears what the recorded peer heard, at the same times, so the code of the match runs again from the same input. The guide [recording a match](../tools/developer-tools.md#recording-a-match) shows a whole replay.

### replay:addPeer()

Returns the [`Peer`](#peer) that takes the place of the recorded one, with its ID and its role, and starts the replay from its beginning. What the app sends through it goes nowhere. A replay has one peer at a time, so close it to play the recording again.

```lua
local actor = replay:addPeer()
print(actor.role, actor.localPlayer)
```

### replay:advance(seconds)

Moves the clock of the replay by a step of `0` seconds or more, up to the end of the recording, so the peer hears what the recorded one heard meanwhile. Give it the time of the frame to play at the speed of the match, half of it for slow motion or one step for each press of a key.

```lua
replay:advance(dt * 0.5)
```

### replay:receiveSent()

Returns the list of the messages that the recorded peer sent since the last call, up to the time of the clock. Each one is a table with `player`, `channel` and `data`. A match with rollback needs them, since they hold the input of the player who recorded it.

```lua
for _, message in ipairs(replay:receiveSent()) do
    print('The recorded player sent ' .. #message.data .. ' bytes.')
end
```

### Properties

#### replay.time

Read-only number with the seconds that the clock of the replay reached.

```lua
print(replay.time)
```

#### replay.duration

Read-only number with the seconds that the recording took.

```lua
replay:advance(replay.duration)
```

#### replay.finished

Read-only boolean that tells whether the clock reached the end of the recording.

```lua
if replay.finished then
    print('The match ended.')
end
```

## WebSocketServer

A `WebSocketServer`, named `haylen.WebSocketServer` in messages, is the server that [`net.newWebSocketServer`](#netnewwebsocketserveroptions) makes. Its peer is the server of the session, the player `1`, and every client that greets it joins as the next ID from `2` up. A client that says nothing for 10 seconds leaves. A WebSocket delivers every message once and in order, so the channel `'unreliable'` arrives as the reliable ones do. The peer keeps the server alive, and the engine ends its connections when the app stops.

### server:addPeer()

Starts listening and returns the peer of the server. Closing the peer ends every connection, so every client hears the server leave, and stops listening, so a later call starts a new session. A server holds one peer at a time. A port that another program holds raises a sentence that names the address.

```lua
local net = require('haylen.net')

local server = net.newWebSocketServer({port = 7400})
local host = server:addPeer()
local Scene = {}

function Scene:update(dt)
    for _, event in ipairs(host:receive()) do
        if event.kind == 'joined' then
            host:send(event.player, net.encodeMessagePack({welcome = true}))
        end
    end
end

return Scene
```

### Properties

#### server.port

Read-only integer with the port that the server listens on while it holds its peer, which the system picks when the option `port` is `0`, and `0` otherwise.

```lua
print(server.port) -- 7400
```

## DirectSession

A `DirectSession`, named `haylen.DirectSession` in messages, is the session that [`net.newDirectSession`](#netnewdirectsessionoptions) makes. It holds the [peer](#peer) of the player of this app, whose players are the IDs that the app gives them, such as the numbers that its server picked. Its peer keeps it alive, and the engine ends its connections when the app stops. Its methods are those of a [`WebRtcSession`](#webrtcsession): [`session:addPeer`](#sessionaddpeerrole-player), [`session:connect`](#sessionconnectplayer), [`session:signal`](#sessionsignalplayer-text) and [`session:receive`](#sessionreceive).

A connection that fails arrives from `session:receive` as `failed` with one of these codes:

| Code | When |
| --- | --- |
| `failed` | The networks of the two players let no packet through, or the app cannot open a UDP socket. A server that both reach can carry their messages. |
| `timeout` | The other player answered no signal within `signalTimeout` seconds. |
| `badData` | A signal of the other player is broken. |

```lua
for _, item in ipairs(session:receive()) do
    if item.kind == 'signal' then
        socket:send(json.encode({to = item.player, signal = item.text}))
    else
        print(item.code, item.message)
    end
end
```

## WebRtcSession

A `WebRtcSession`, named `haylen.WebRtcSession` in messages, is the session that [`net.newWebRtcSession`](#netnewwebrtcsessionoptions) makes. It holds the [peer](#peer) of the player of this app, whose players are the IDs that the app gives them, such as the numbers that its server picked. Its peer keeps it alive.

### session:addPeer(role, player)

Adds the peer of the player of this app with its ID `player` above `0` and returns it. The `role` is `'server'`, `'client'` or `'member'`. A session holds one peer. A client connects to its server alone, while a server and members connect to any number of players.

```lua
local peer = session:addPeer('member', 1)
```

### session:connect(player)

Starts the connection to the player with the ID `player`, whose signals then reach [`session:receive`](#sessionreceive). One of the two players connects, and the other answers the first signal it gets. The peer hears the player join once every channel of the connection opened. A player that the session connects to already raises `The player 1 connects to the player 2 already.`, until that connection ended.

```lua
-- Of two players, the one with the smaller ID connects.
for _, player in ipairs({1, 2, 3}) do
    if player > peer.localPlayer then
        session:connect(player)
    end
end
```

### session:signal(player, text)

Hands the session a signal that the player with the ID `player` sent, as the app received it. The first signal of a player that the peer does not connect to yet starts a connection that answers it. Hand over every signal of a player once and in order. A signal of an attempt that ended and one that arrives after the peer closed change nothing, so the app never sorts them out.

```lua
socket:on('message', function(text)
    local message = json.decode(text)
    session:signal(message.from, message.signal)
end)
```

### session:receive()

Returns the list of what the session asks of the app since the last call, in order. Each item is a table with `kind` and `player`, a signal adds `text`, and a failure adds `code` and `message`.

| Kind | Meaning |
| --- | --- |
| `'signal'` | A signal for the player `player`, which the app carries to that player as it is and hands to its session with `session:signal`. |
| `'failed'` | The connection to the player `player` failed with the sentence `message` that says why, such as an address of `iceServers` that names no server, and the `code` of the failure, as below. The app may connect again. |

| Code | When |
| --- | --- |
| `failed` | The networks of the two players let no way open, or the platform refused the connection. A TURN server in `iceServers` carries the messages where no direct way opens. |
| `timeout` | The other player answered no signal within `signalTimeout` seconds. |
| `badData` | A signal of the other player is broken. |

Each connection that does not open tells one failure. The end of a connection that opened is no failure here: the peer hears that the player [left](#peer), and the log says why. The [network architecture guide](../network/architecture.md#a-connection-that-does-not-open) shows how an app tries again or gives up.

```lua
for _, item in ipairs(session:receive()) do
    if item.kind == 'signal' then
        socket:send(json.encode({to = item.player, signal = item.text}))
    else
        print('Player ' .. item.player .. ' did not connect: ' .. item.message)
    end
end
```

## WebTransport

A `WebTransport`, named `haylen.WebTransport` in messages, is the session that [`net.connectWebTransport`](#netconnectwebtransporturl-options) returns. It reports what happens through the [events](#events) that `transport:on` listens to. The engine keeps it alive until it closes, so an app may keep only its listeners. After its `closed` event it drops its listeners and those of its streams and reports nothing more.

### transport:on(event, listener, options)

Calls `listener` every time the session reports `event`, and returns a [`Connection`](signal.md#connection) of `haylen.signal`. The [events](#events) section lists each event with the arguments of its listener. The table `options` may hold an `owner`, whose end ends the listener, as [`socket:on`](#socketonevent-listener-options) describes.

```lua
transport:on('stream', function(stream)
    print('The server opened the stream ' .. stream.id .. '.')
end)
```

### transport:openStream(options)

Opens a stream and returns a [`WebTransportStream`](#webtransportstream), which takes bytes at once. The option `bidirectional`, `true` by default, says whether the server writes on the stream too, or only reads it. The streams of a session do not wait for each other, so give each message its own stream when a lost packet of one may not hold back the others, and keep one stream for messages that need their order. A server allows a number of streams at once, and past it the call raises an error on native builds, while in the browser the stream and its bytes wait for the server.

```lua
local upload = transport:openStream({bidirectional = false})
upload:write(replay)
upload:finish()
```

### transport:sendDatagram(bytes)

Sends a string as one datagram, which arrives whole at most once, in any order, or never. It holds at most [`transport.maxDatagramSize`](#transportmaxdatagramsize) bytes, and a longer one raises an error.

```lua
transport:sendDatagram(string.pack('<ff', player.x, player.y))
```

### transport:close(code, reason)

Closes the session with the application error code `code`, `0` by default, and `reason`, an empty string by default and at most 1024 bytes. The state becomes `'closing'` at once, and the `closed` event reports the end on the next frame. What still waits on the streams may not leave, so finish the streams and wait for the answer of the server before you close. Calling it on a session that is already closing or closed does nothing.

```lua
transport:close(0, 'Left the room.')
```

### Properties

#### transport.state

Read-only string with the state of the session: `'connecting'`, `'open'`, `'closing'` or `'closed'`.

#### transport.url

Read-only string with the address that the session was opened with.

#### transport.maxDatagramSize

Read-only integer with the most bytes of one datagram, or `0` before the session opened.

#### transport.roundTrip

Read-only number with the seconds of a round trip to the server, which the session measures once per second, or `nil` before the first measure and in a browser that does not measure it.

#### transport.bufferedAmount

Read-only integer with the bytes written on the streams that still waited to go out to the network at the start of the frame. An app that sends a lot sends the next piece only while this stays low, so it never sends faster than the connection carries.

```lua
if transport.state == 'open' and transport.bufferedAmount < 1024 * 1024 then
    upload:write(nextPiece())
end
```

## WebTransportStream

A `WebTransportStream`, named `haylen.WebTransportStream` in messages, is one stream of a [`WebTransport`](#webtransport), which [`transport:openStream`](#transportopenstreamoptions) or the server opens. Its bytes arrive once and in order, in pieces of any size, whatever the pieces that the other side wrote, so the app finds its messages in them, such as through a length in front of each one. The session keeps the stream alive until both of its directions end.

### stream:on(event, listener, options)

Calls `listener` every time the stream reports `event`, and returns a [`Connection`](signal.md#connection) of `haylen.signal`. The [events](#events) section lists each event with the arguments of its listener. The table `options` may hold an `owner`, whose end ends the listener, as [`socket:on`](#socketonevent-listener-options) describes. The first bytes of a stream that the server opened come after the event `stream`, so a listener added there misses none.

```lua
transport:on('stream', function(stream)
    local received = {}
    stream:on('data', function(bytes)
        received[#received + 1] = bytes
    end)
    stream:on('finished', function()
        print(table.concat(received))
    end)
end)
```

### stream:write(bytes)

Writes a string of bytes after those before them. It raises an error on a stream that the server alone writes on, that the app finished or reset, or whose session is not open. The bytes for a stream that the server stopped are dropped.

```lua
stream:write(string.pack('>s4', net.encodeMessagePack({ready = true})))
```

### stream:finish()

Ends the writing of this side once the bytes before it left, so the server reads the end of the stream. The server may go on writing on a bidirectional stream. A stream whose writing already ended, or whose session closed, stays as it is.

```lua
stream:write('GET lobby')
stream:finish()
```

### stream:reset(code)

Gives up both directions of the stream at once with the application error code `code`, `0` by default, which the server hears. The bytes that wait are dropped, and the stream reports nothing more.

```lua
download:reset(1)
```

### Properties

#### stream.id

Read-only integer with the ID of the stream, which no other stream of its session has.

#### stream.bidirectional

Read-only boolean that is `true` for a stream that both sides write on.

#### stream.readable

Read-only boolean that is `true` while the server may still write on the stream.

#### stream.writable

Read-only boolean that is `true` while the app may still write on the stream.

## WebTransportSession

A `WebTransportSession`, named `haylen.WebTransportSession` in messages, is the session that [`net.newWebTransportSession`](#netnewwebtransportsessionoptions) makes. It holds the client [peer](#peer) of the player of this app, which the server joins once the session is ready. Its peer keeps it alive. Over the fallback of `fallbackUrl`, the peer is the client peer of a WebSocket, as [`socket:addPeer`](#socketaddpeer) describes.

### session:addPeer()

Adds the client peer of the player of this app, opens the session and returns the peer. A session holds one peer, which joins once the server welcomes it, and its `localPlayer` is the ID that the server gives, `0` before. A session with `reconnect` brings the peer back after a lost connection, as [`socket:addPeer`](#socketaddpeer) describes. Messages of the channel `'unreliable'` travel in datagrams, and the largest one is the room of a datagram less one byte. Over the fallback, the channel `'unreliable'` delivers every message once and in order.

```lua
local peer = session:addPeer()
```

### session:receive()

Returns the list of what the session tells the app since the last call, in order. Each item is a table with `kind` and `message`, and a failure adds `code`.

| Kind | Meaning |
| --- | --- |
| `'failed'` | The session failed with the sentence `message`, such as for an address that the browser refuses, and with a `code` of [errors](#errors), such as `'badData'` for bytes of the server that are damaged. |
| `'closed'` | The session ended, with the reason `message` of the server, which may be empty. |
| `'reconnecting'` | The connection ended or an attempt failed, with the reason `message`, which may be empty, and a session with `reconnect` connects again after a wait. |
| `'fallback'` | The platform has no WebTransport client, so the session reaches `fallbackUrl` over a WebSocket, with the sentence `message` that says so. It comes first, before the session connects. |

```lua
for _, item in ipairs(session:receive()) do
    print(item.kind .. ': ' .. item.message)
end
```

## WebTransportServer

A `WebTransportServer`, named `haylen.WebTransportServer` in messages, is the server that [`net.newWebTransportServer`](#netnewwebtransportserveroptions) makes. Its peer is the server of the session, the player `1`, and every client that greets it joins as the next ID from `2` up. A client that says nothing for 10 seconds leaves. The messages of the channel `'unreliable'` travel in datagrams, and the largest one is the room of the smallest datagram of its clients less one byte. The engine reads its socket at the start of every frame and sends what the frame wrote at its end. The peer keeps the server alive, and the engine ends its sessions when the app stops.

### server:addPeer()

Starts listening and returns the peer of the server. Closing the peer closes every session, so every client hears the server leave, and stops listening, so a later call starts a new session, with a new certificate for development when `certificate` is `'development'`. A server holds one peer at a time.

```lua
local net = require('haylen.net')

local server = net.newWebTransportServer({port = 4433, certificate = 'development'})
local host = server:addPeer()
local Scene = {}

function Scene:update(dt)
    for _, event in ipairs(host:receive()) do
        if event.kind == 'received' then
            host:send(event.player, event.data, {channel = event.channel})
        end
    end
end

return Scene
```

### server:receive()

Returns the list of what the server tells the app since the last call, in order. Each item is a table with `kind` and `message`, and a failure adds `code`.

| Kind | Meaning |
| --- | --- |
| `'failed'` | The socket of the server failed with the sentence `message`, such as on a port that another program holds, and with the `code` `'failed'`. |

```lua
for _, item in ipairs(server:receive()) do
    print(item.kind .. ': ' .. item.message)
end
```

### Properties

#### server.port

Read-only integer with the UDP port that the server listens on while it holds its peer, which the system picks when the option `port` is `0`, and `0` otherwise.

```lua
print(server.port)
```

#### server.certificateHash

Read-only string with the SHA-256 hash in hexadecimal of the certificate that the server shows while it holds its peer, and an empty string otherwise. The clients of a server for development trust it through their option `serverCertificateHashes`.

```lua
local session = net.newWebTransportSession({url = 'https://127.0.0.1:' .. server.port .. '/match', serverCertificateHashes = {server.certificateHash}})
```

## UdpSession

A `UdpSession`, named `haylen.UdpSession` in messages, is the session that [`net.newUdpSession`](#netnewudpsessionoptions) makes. The peer of a server is the player `1`, and every client that joins takes the next ID from `2` up. The engine reads the packets at the start of every frame of an app in the foreground and sends what the app sent at the end of the frame, while an app in the background reads nothing. It keeps its place for as long as the system still runs its frames, which go on sending signs of life. Once the system stops the app, such as an iPhone a few seconds later, its connection falls silent, and the client joins again as the same player once the app comes back within `resumeWindow`. Its peer keeps it alive, and the engine ends its connections when the app stops.

### session:addPeer()

Binds the socket and returns the peer of the session. The peer of a server serves at once, and the peer of a client joins once its server accepts it, when it hears the server join and `peer.localPlayer` reads its ID. Closing the peer tells every other side that it left. A session holds one peer at a time, and a later call after the peer closed starts a new session.

```lua
local session = net.newUdpSession({host = '192.168.1.20', port = 7400})
local peer = session:addPeer()
local Scene = {}

function Scene:update(dt)
    for _, event in ipairs(peer:receive()) do
        if event.kind == 'joined' then
            print('Playing as player ' .. peer.localPlayer .. '.')
        end
    end
end

return Scene
```

### session:receive()

Returns the list of what the session tells the app since the last call, in order. Each item is a table with `kind` and `message`, and a failure adds `code`.

| Kind | Meaning |
| --- | --- |
| `'failed'` | The socket or the handshake failed with the sentence `message`, such as on a port that another program holds, and with a `code` of [errors](#errors), such as `'serverFull'`, `'timeout'` or `'tokenExpired'`. A datagram that the system refused to send comes with the `code` `'failed'`, and the session goes on. |
| `'closed'` | The server ended the session of this client, with the sentence `message`. |

```lua
for _, item in ipairs(session:receive()) do
    print(item.kind .. ': ' .. item.message)
end
```

A client hears these sentences of its handshake, where `<server>` is its `host` and `port`.

| Sentence | Cause |
| --- | --- |
| `The server at "<server>" holds as many players as it takes.` | The server holds `maxConnections` clients. |
| `The server at "<server>" speaks another version of the protocol of sessions, so the app and the server need the same version of Haylen.` | The app and the server run different versions of Haylen. |
| `The server at "<server>" no longer knows the player <player>, whose time to join again ran out.` | The client asked for its player back after `resumeWindow`. |
| `The server at "<server>" takes only players with a connect token of its backend. Hand the session the token in "token".` | The server has a `tokenKey`, and the client has no `token`. |
| `The server at "<server>" refused the connect token, which does not carry the signature of its backend.` | Another key signed the token, or its bytes changed. |
| `The server at "<server>" refused the connect token, which expired. Ask the backend for a new one.` | The token expired by the clock of the server. |
| `The server at "<server>" refused the connect token, which the backend issued for another server.` | The token names another `serverName`. |
| `The server at "<server>" refused the connect token, which a player joined with before. Ask the backend for a new one.` | A player joined this server with the token already. |
| `The server at "<server>" has no static key, so the session cannot check it with the key in "serverKey".` | The client has a `serverKey`, and the server has no `secretKey`. |
| `The server at "<server>" answered with keys that do not open under the key in "serverKey", so it is not the server that the key names.` | The server answered within `timeout`, but its static key is not the one of `serverKey`. |
| `No server of a session answered at "<server>" within <seconds> seconds.` | Nothing answered within `timeout`, such as while the app may not [reach the local network](../network/networking.md#permission-to-reach-the-local-network). |
| `The server at "<server>" did not take the player <player> back within <seconds> seconds.` | The client could not join again within `resumeWindow`. |
| `The server at "<server>" stopped answering for <seconds> seconds.` | The server fell silent and `resumeWindow` is `0`. |

### session:tokenData(player)

Returns the data of the connect token that the client `player` joined with, as a string of bytes, which is empty when the server checks no tokens. The player keeps its data when it joins again within `resumeWindow`.

```lua
for _, event in ipairs(host:receive()) do
    if event.kind == 'joined' then
        print('Player ' .. event.player .. ' is ' .. server:tokenData(event.player) .. '.')
    end
end
```

### Properties

#### session.port

Read-only integer with the port that the socket bound once it opened, which the system picks for a client and for a server whose option `port` is `0`, and `0` before.

```lua
print(server.port) -- 7400
```

## MatchClock

A `MatchClock`, named `haylen.MatchClock` in messages, is the clock of the fixed steps of a match that [`net.newMatchClock`](#netnewmatchclockoptions) makes. It needs no network itself: the app carries the pings and their answers in its own messages, on any peer.

### clock:advance(seconds)

Moves the clock by the seconds of a frame and returns the count of the steps that the simulation runs now, which is `0` in the frame where a clock moved to the step of the authority at once. Call it once in each frame with the time of the frame, such as from `update`.

```lua
function match:update(dt)
    local steps = self.clock:advance(dt)
    local first = self.clock.step - steps
    for index = 1, steps do
        self:step(first + index)
    end
end
```

### clock:addSample(sentTime, authorityStep)

Adds the answer of the authority to a ping. The player sends [`clock.time`](#clocktime) in the ping, the authority answers it together with its [`clock.preciseStep`](#clockprecisestep), and the player hands both here. The first answer moves the clock to the step of the authority. A ping sent before `0` or after the time of the clock, or a step that is negative, not finite or above `9007199254740991`, raises an error.

```lua
local net = require('haylen.net')

-- On the player, every few frames.
peer:send(server, net.encodeMessagePack({ping = clock.time}), {channel = 'unreliable'})

-- On the authority, for each ping.
peer:send(event.player, net.encodeMessagePack({pong = ping, step = clock.preciseStep}), {channel = 'unreliable'})

-- On the player, for each answer.
clock:addSample(answer.pong, answer.step)
```

### clock:addArrival(margin)

Adds how early a command of this player reached the authority, as the authority tells it. The integer `margin` is the count of the steps that the authority still had to run before the step of the command: `0` for a command that came just in time, and below `0` for a late one, whose step ran without it. The round trip does not show how long the frames of a slow machine hold its commands back, so only these margins do.

A late command raises [`clock.inputDelay`](#clockinputdelay) at once by the steps it was late, at most `maxInputRise`, and further late ones count again only once a command with the raised delay can have arrived. After `calmTime` without a late command the delay gives one step back, and then one more in each half second while every margin is `2` or more. A clock that never hears a margin keeps the delay that its answers tell, and one without an answer of the authority ignores the margins.

```lua
-- On the authority, for each packet with new commands: the first new one tells how early the player is.
local margin = firstNewStep - 1 - clock.step
peer:send(event.player, net.encodeMessagePack({margin = margin}), {channel = 'unreliable'})

-- On the player, for each margin.
clock:addArrival(message.margin)
```

### Properties

#### clock.step

Read-only integer with the steps that the simulation ran.

```lua
print(clock.step)
```

#### clock.alpha

Read-only number from `0` up to below `1` with how far the clock is between the last step and the next one, which a view interpolates by.

```lua
local x = previous.x + (current.x - previous.x) * clock.alpha
```

#### clock.preciseStep

Read-only number with the step and the share of the next one, which the authority answers pings with.

```lua
print(string.format('%.2f', clock.preciseStep))
```

#### clock.time

Read-only number with the seconds that the clock advanced, which the player sends in its pings.

```lua
print(clock.time)
```

#### clock.speed

Read-only number with how fast the clock runs against real time: `1` for the authority, and within `1 - maxSpeedChange` and `1 + maxSpeedChange` for a clock that follows it.

```lua
print(string.format('Speed %.3f', clock.speed))
```

#### clock.synced

Read-only boolean that tells whether an answer of the authority arrived, so the clock follows it.

```lua
if not clock.synced then
    print('Waiting for the server.')
end
```

#### clock.roundTrip

Read-only number with the mean of the round trips of the answers, in seconds, without those that took far longer than the middle one, such as the answers of a server that stood still.

```lua
print(string.format('Ping %.0f ms', clock.roundTrip * 1000))
```

#### clock.jitter

Read-only number with the mean distance of those round trips from their mean, in seconds.

```lua
print(clock.jitter)
```

#### clock.inputDelay

Read-only integer with the steps by which the input of the player waits: half the round trip and twice the jitter in steps, with [`clock.inputRise`](#clockinputrise) on top, all within `minInputDelay` and `maxInputDelay`, or `minInputDelay` before the first answer.

```lua
print(clock.inputDelay)
```

#### clock.inputRise

Read-only integer with the steps of [`clock.inputDelay`](#clockinputdelay) that late commands added, which is `0` on a machine whose commands arrive in time.

```lua
print(clock.inputRise)
```

#### clock.inputStep

Read-only integer with the step that the input gathered now belongs to: the step where the authority is now, or [`clock.step`](#clockstep) on a clock that follows nobody, plus [`clock.inputDelay`](#clockinputdelay). After a long frame the authority is ahead of `clock.step`, which closes that gap by its speed, while `clock.inputStep` already names a step that the authority has not run.

One frame may move it by several steps, and a better answer may take it a step back, so give the input to every step after the last one that has it.

```lua
while sentStep < clock.inputStep do
    sentStep = sentStep + 1
    peer:send(server, net.encodeMessagePack({step = sentStep, input = buttons}))
end
```

#### clock.viewStep

Read-only number with the step of the state that the player shows now, for [`replicator:update`](#replicatorupdatestep). It lies so far behind the authority that the state of the step and the one after it arrived already, whatever the network is: half the round trip, twice the jitter and `viewMargin`. It moves on evenly and never goes back until [`clock.resyncCount`](#clockresynccount) counts one more.

```lua
for _, event in ipairs(replicator:update(clock.viewStep)) do
    print(event.kind, event.object)
end
```

#### clock.viewDelay

Read-only number with the steps by which that state lies behind the authority now. It follows the network by a tenth of real time, so nobody sees the time run faster or slower.

```lua
print(string.format('%.0f ms behind', clock.viewDelay / clock.stepRate * 1000))
```

#### clock.resyncCount

Read-only integer with the times that the clock moved to the step of the authority at once, the first answer among them. A new count tells the app to take the state of the authority again.

```lua
print(clock.resyncCount)
```

#### clock.stepRate

Read-only number with the steps of one second.

```lua
print(1 / clock.stepRate)
```

## CommandHistory

A `CommandHistory`, named `haylen.CommandHistory` in messages, holds the commands of the players of a match that [`net.newCommandHistory`](#netnewcommandhistoryoptions) makes. Players count from `1`. A step whose command has not arrived yet takes a prediction, the newest command of the player before it, and a command that arrives later and differs from that prediction marks its step as the mismatch from which the model plays again. The history reserves its window of steps once, so it allocates nothing while a match runs.

### commands:add(player, step, command)

Keeps the command that a player sent for a step. A player may send the same command for a step again, such as a command that a lossy channel repeats, while a different second command raises an error. A command that contradicts the prediction of its step makes that step the mismatch that [`commands:takeMismatch`](#commandstakemismatch) returns.

```lua
commands:add(1, clock.inputStep, string.char(buttons))
```

### commands:get(player, step)

Returns the command of a player in a step and whether the player sent it. A step without a command returns the prediction and `false`, and a player that sent no command yet predicts an empty string. A step before [`commands.firstStep`](#commandsfirststep) or beyond the window raises an error.

```lua
local command, confirmed = commands:get(2, step)
```

### commands:takeMismatch()

Returns the earliest step whose prediction a late command contradicted since the last call, or `nil`. The model restores its snapshot of that step and plays the steps from there again. The history keeps that step until the call returns it, so take the mismatch in every frame, before the next step.

```lua
local mismatch = commands:takeMismatch()
if mismatch then
    snapshots.restore(mismatch)
end
```

### Properties

#### commands.unconfirmedStep

Read-only integer with the first step that some player has not confirmed. Every step before it is final, so the model discards its snapshots.

```lua
snapshots.discard(commands.unconfirmedStep)
```

#### commands.firstStep

Read-only integer with the first step that the history keeps.

```lua
print(commands.firstStep)
```

#### commands.players

Read-only integer with the players of the match.

```lua
print(commands.players)
```

## StateReplicator

A `StateReplicator`, named `haylen.StateReplicator` in messages, shares the state of the objects of a match that [`net.newStateReplicator`](#netnewstatereplicatoroptions) describes. It needs no network itself: the app carries its packets as strings of bytes on the `unreliable` channel of any peer. An object is an integer that names it on every player and never comes back. The steps are those of the [clock of the match](#matchclock).

The authority runs this loop in every step, where `peer` is its [`Peer`](#peer) and `game` the simulation of the app:

```lua
function Match:stepServer(step)
    for _, event in ipairs(peer:receive()) do
        if event.kind == 'joined' then
            state:addPlayer(event.player, {bytesPerStep = 400})
            self.players[event.player] = true
        elseif event.kind == 'left' then
            state:removePlayer(event.player)
            self.players[event.player] = nil
        else
            state:read(event.player, event.data)
        end
    end

    state:update(step)
    game:step(step)
    state:capture(step)
    for player in pairs(self.players) do
        local packet = state:write(player)
        while packet do
            peer:send(player, packet, {channel = 'unreliable'})
            packet = state:write(player)
        end
    end
end
```

Every other player adds the authority alone, reads what arrives and shows the state some steps behind the newest one, so the next state is there before it is needed. It captures and writes in every step too, since its packets confirm what arrived and carry the fields that it writes.

```lua
function Match:stepClient(step)
    for _, event in ipairs(peer:receive()) do
        if event.kind == 'received' then
            state:read(event.player, event.data)
        end
    end

    state:capture(step)
    local packet = state:write(server)
    while packet do
        peer:send(server, packet, {channel = 'unreliable'})
        packet = state:write(server)
    end
end

function Match:show(clock)
    for _, event in ipairs(state:update(clock.preciseStep - 6)) do
        self:hear(event)
    end
end
```

### state:addPlayer(player, options)

Adds a player that packets travel to and from. The authority adds every other player as it joins, one that joins in the middle of a match included, which then receives every object as it is now. Any other player adds the authority alone.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `groups` | integer | `0` | The groups that the player is in, one for each bit, such as `1 << 2` for the third one. |
| `bytesPerStep` | number | `0` | The bytes that the packets to the player take in a step on average, or `0` for no bound. |
| `objects` | list of integers | none | The objects that the player shows already, which it had from an earlier authority as [`state:objects`](#stateobjects) lists them there. The player hears which of them it no longer has. |

```lua
state:addPlayer(event.player, {groups = team, bytesPerStep = 400})
```

### state:removePlayer(player)

Removes a player that left. The objects that it owned stay without an owner until the authority gives them to another player or removes them.

```lua
state:removePlayer(event.player)
```

### state:hasPlayer(player)

Returns whether packets travel to and from the player.

```lua
if not state:hasPlayer(2) then
    state:addPlayer(2)
end
```

### state:changeAuthority(player)

Goes on with another authority after the one of this player left the match, such as the player that hosted it, and returns a list of events like [`state:update`](#stateupdatestep). Every player that stays calls it with the same `player`. When that is the `localPlayer` of this replicator, it becomes the authority: it decides the newest state that arrived, with the same objects, owners and subjects, and adds the others with the `objects` that they show. The objects of the authority that left have no owner, and groups, priorities and radii are those of a new object. Every other player follows the new authority, which this call adds, and keeps showing what it has until the new state arrives. The [network architecture guide](../network/architecture.md#replicated-state) explains the whole change.

```lua
local events = state:changeAuthority(host)
if state.authority then
    for player, objects in pairs(shown) do
        state:addPlayer(player, {objects = objects})
    end
end
```

### state:setViewpoint(player, place)

Moves the place from which the distances of a player to the objects count, a `vec2` or a `vec3`. The objects beyond their `radius` leave the player, and near objects travel sooner when not everything fits. The place `nil` lets the player receive the objects at any distance.

```lua
state:setViewpoint(player, soldier.position)
```

### state:setPlayerGroups(player, groups)

Moves the player to other groups, one for each bit, so it receives the objects of those groups and the ones without groups.

```lua
state:setPlayerGroups(player, 1 << room)
```

### state:setBytesPerStep(player, bytes)

Changes the bytes that the packets to a player take in a step on average, or takes the bound away with `0`. A server lowers it for a player whose connection got slower, and raises it again as the connection recovers.

```lua
local slow = peer:stats(player).loss > 0.1
state:setBytesPerStep(player, slow and 150 or 400)
```

### state:stats(player)

Returns a table of what travelled between this player and another one: `sentBytes`, `receivedBytes`, `sentPackets` and `receivedPackets`, the `rejectedPackets` that arrived but build on a state that this player no longer has, which their sender repeats, the states of objects in `sentObjects` and `receivedObjects`, the `waitingObjects` whose change waits for the next step and the `roundTripSteps` between a packet and its confirmation.

```lua
local stats = state:stats(player)
print(string.format('%.1f bytes for each object', stats.sentBytes / math.max(1, stats.sentObjects)))
```

### state:addObject(type, options)

Adds an object of a type, which only the authority does, and returns the integer that names it on every player. Its fields start with their `initial` values.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | integer | None | The player that owns the object and writes its fields whose `writer` is `'owner'`. |
| `groups` | integer | `0` | The groups of players that receive the object, one for each bit, or `0` for every player. |
| `priority` | number | That of the type | The priority of this object. |
| `radius` | number | That of the type | The radius of this object. |

```lua
local soldier = state:addObject('soldier', {owner = player})
state:setValue(soldier, 'position', m.vec3(0, 0, 4))
```

### state:removeObject(object)

Removes an object for every player, which only the authority does.

```lua
state:removeObject(soldier)
```

### state:setOwner(object, player)

Gives the object to another player, or takes it back when `player` is `nil`, which only the authority does. The new owner goes on from the values that it shows.

```lua
state:setOwner(vehicle, driver)
```

### state:setGroups(object, groups)

Moves the object to other groups of players, one for each bit, or to every player with `0`, which only the authority does.

```lua
state:setGroups(soldier, 1 << room)
```

### state:hasObject(object)

Returns whether the authority holds the object, or whether another player shows it.

```lua
if not state:hasObject(target) then
    aim:clear()
end
```

### state:isRelevant(object, player)

Returns whether the object travels to the player as of the last step that `state:write` wrote for it. The groups, the viewpoint and the owner of that step decide it, so a message about an object goes only to the players that have the object or are about to receive it. A new object is relevant to nobody until the next step is written.

```lua
for _, player in ipairs(clients) do
    if state:isRelevant(door, player) then
        peer:send(player, opened)
    end
end
```

### state:isConfirmed(object, player)

Returns whether the player confirmed the state of the object as of the last step that `state:write` wrote for it, so what the player holds is what the object is now. An object that rests sends nothing more once it is confirmed, so a player that predicts it learns from the authority that its newest state still counts, and corrects itself when it moved the object on alone.

```lua
if state:isConfirmed(ball, player) then
    resting[#resting + 1] = ball
end
```

### state:objects()

Returns the list of the objects that the authority holds, or that another player shows.

```lua
for _, object in ipairs(state:objects()) do
    print(object, state:type(object))
end
```

### state:type(object)

Returns the name of the type of the object.

```lua
print(state:type(soldier))
```

### state:owner(object)

Returns the player that owns the object, or `nil`.

```lua
local mine = state:owner(soldier) == peer.localPlayer
```

### state:isWritable(object, field)

Returns whether this player writes the field. The authority writes its fields and every field of an object without another owner, and an owner writes the fields whose `writer` is `'owner'`.

```lua
if state:isWritable(soldier, 'aim') then
    state:setValue(soldier, 'aim', pitch)
end
```

### state:setValue(object, field, value)

Writes a field that this player writes. The value takes the precision of the field at once, so this player reads what every other one reads.

```lua
state:setValue(soldier, 'health', 70)
```

### state:value(object, field)

Returns the value that this player writes, or the one that the last [`state:update`](#stateupdatestep) shows.

```lua
print(state:value(soldier, 'health'))
```

### state:newestValue(object, field)

Returns the newest value that arrived, ahead of the one that the updates show, from which a client that predicts starts.

```lua
local place = state:newestValue(soldier, 'position')
```

### state:newestStep(object)

Returns the step of the newest state of the object that arrived, or `nil` before the first one.

```lua
print(state:newestStep(soldier))
```

### state:valueAt(object, field, step)

Returns the value at a time in the past, which may fall between two steps, such as the place of a target when another player saw it and fired. A time before the history returns the oldest value that it holds.

```lua
local place = state:valueAt(target, 'position', shot.step)
```

### state:bind(object, target, fields)

Lets a target hold the fields of the object, so [`state:capture`](#statecapturestep) reads the fields that this player writes from it and [`state:update`](#stateupdatestep) writes the others into it, without a call for each object. The target is a table, whose keys are the names of the fields, or an object of a registered type, such as a `Node2D`, a `Node3D` or a `Body3D`, whose properties have the names and the kinds of the fields. The list `fields` names the fields that the target holds. Without it, a table holds every field and an object the ones that it has a property for. A field leaves the target that held it before, so two targets can share the fields of one object. On a player other than the authority, the target takes the values that the object shows at once, so an object that `created` names draws in its place in the same frame.

```lua
state:bind(soldier, node, {'position'})
state:bind(soldier, record, {'health', 'ammunition'})
```

### state:unbind(object)

Lets go of every target of the object.

```lua
state:unbind(soldier)
```

### state:capture(step)

Captures the state of a step, which every player does once for each step before it writes the packets. The steps only grow.

```lua
state:capture(clock.step)
```

### state:write(player)

Returns the next packet of the captured step for a player, a string of bytes, or `nil` once nothing more is to send in this step. Send every packet that it returns.

```lua
local packet = state:write(player)
while packet do
    peer:send(player, packet, {channel = 'unreliable'})
    packet = state:write(player)
end
```

### state:read(player, packet)

Takes a packet of a player. Hand over every packet that arrives, in any order. A packet that no replicator of the same types wrote raises an error with the code `badData`, after which nothing changed, so a server may disconnect the player that sent it.

```lua
state:read(event.player, event.data)
```

### state:update(step)

Shows the state of a time in steps, which may fall between two of them, and returns the list of what changed since the last update. A time some steps behind the newest state, about the jitter of the network and three steps more, lets the values move without a pause. An event is a table with these keys:

| Key | Type | Meaning |
| --- | --- | --- |
| `kind` | string | `'created'` for an object that appeared, `'removed'` for one that left, `'ownerChanged'` for a new owner and `'changed'` for a field with `notify` that shows another value. |
| `object` | integer | The object. The fields of an object that left keep their last values until the next update. |
| `type` | string | The name of the type of the object. |
| `field` | string | The name of the field that changed, in an event `'changed'`. |
| `destroyed` | boolean | In an event `'removed'`, whether the authority removed the object, rather than the object leaving the radius or the groups of this player. |

```lua
for _, event in ipairs(state:update(clock.preciseStep - 6)) do
    if event.kind == 'created' then
        nodes[event.object] = tree:add({name = event.type})
        state:bind(event.object, nodes[event.object])
    elseif event.kind == 'removed' then
        nodes[event.object]:destroy()
        nodes[event.object] = nil
    end
end
```

### Properties

#### state.authority

Read-only boolean with whether this player decides the state.

```lua
print(state.authority)
```

#### state.hash

Read-only integer that tells two descriptions of `types` apart. Two players compare it as they meet, since players whose types differ cannot read each other's packets.

```lua
peer:send(server, net.encodeMessagePack({hash = state.hash}))
```

## Lobby

A `Lobby`, named `haylen.Lobby` in messages, is the place of the player in a lobby of a matchmaker, which [`net.hostLobby`](#nethostlobbymatchmaker-options), [`net.joinLobby`](#netjoinlobbymatchmaker-lobby-options) and [`net.joinOrHostLobby`](#netjoinorhostlobbymatchmaker-options) return. It keeps the state of the lobby, which the matchmaker updates, and the events that arrived since the last [`lobby:receive`](#lobbyreceive). A lobby that the app no longer holds closes when Lua collects it.

### lobby:receive()

Returns the list of the events that arrived since the last call, in the order they arrived. Each event is a table with `kind`, and with `member`, `name`, `connected`, `code` and `message` where the kind carries them. Once it entered, a lobby reports `ownerChanged` and then `joined` for every member, its own player among them, before anything else.

| Kind | Meaning |
| --- | --- |
| `'entered'` | The player is in the lobby, and `member` is the ID of its member. |
| `'failed'` | The matchmaker could not make or join the lobby. The fields `code` and `message` say why. |
| `'joined'` | The member `member` with the name `name` came in. |
| `'left'` | The member `member` left. |
| `'dataChanged'` | The owner replaced the data, which [`lobby.data`](#lobbydata) holds. |
| `'memberDataChanged'` | The member `member` changed its data, which its entry in [`lobby.members`](#lobbymembers) holds. |
| `'ownerChanged'` | The member `member` owns the lobby. |
| `'lockChanged'` | The owner locked the lobby or unlocked it, and [`lobby.locked`](#lobbylocked) tells which. |
| `'connectionChanged'` | The member `member` lost its connection to the matchmaker, with `connected` set to `false`, or came back, with `connected` set to `true`. |
| `'closed'` | The player is in the lobby no more, since the owner removed it, the matchmaker closed the lobby or the matchmaker left the app, and `code` and `message` say why. |

```lua
for _, event in ipairs(lobby:receive()) do
    if event.kind == 'joined' then
        print(event.name .. ' came in.')
    end
end
```

The lobbies of a [lobby server](#lobbyserver) fail or close with these codes and sentences.

| Code | Sentence | Cause |
| --- | --- | --- |
| `notFound` | `No lobby has this ID or invite code.` | The lobby ended, or the text was typed wrong. |
| `lobbyFull` | `The lobby is full.` | The lobby holds its `maxMembers`. |
| `lobbyLocked` | `The lobby is locked, so nobody joins it.` | The owner called [`lobby:lock`](#lobbylock). |
| `versionMismatch` | `The players of the lobby have the version "<version>" of the app, and this player has "<version>". Update the older app.` | The `appVersion` of the lobby and of the player differ. |
| `removed` | `The owner of the lobby removed the player.` | The owner called [`lobby:removeMember`](#lobbyremovemembermember). |
| `failed` | `The player is in this lobby already.` | The player joined the lobby twice. |
| `failed` | `The lobby asks for more members than its server takes.` | The `maxMembers` of the lobby is above the one of the server. |
| `failed` | `The player is in as many lobbies as the server lets one player join.` | The player is in `maxLobbiesPerPlayer` lobbies. |
| `serverFull` | `The server holds as many lobbies as it takes.` | The server holds `maxLobbies` lobbies. |
| `failed` | `The player sent more bytes than the lobby server carries for one player, so it is in the lobby no more.` | What the player sent passed `maxBytesPerSecond`. |
| `busy` | `Too many joins named no lobby. Wait a moment, check the invite code and join again.` | The failed joins of the player or of its address passed `maxFailedJoinsPerMinute` or `maxAddressFailedJoinsPerMinute`. |
| `failed` | `The connection to the lobby server ended.` | The server or the network went away and did not come back in time, or the player broke the limits of the server. |
| `sessionExpired` | `The lobby server no longer knows the player, so its lobbies ended.` | The player came back after the `resumeWindow` of the server, or the server started again. |
| `notOpen` | `The app closed the connection to the lobby server.` | The connection closed or its owner ended. |

### lobby:replaceData(data)

Replaces the data of the lobby with the map `data` of strings, numbers and booleans. Only the owner changes it, and every member hears `dataChanged` once the matchmaker took it. A lobby that has not entered, failed or closed raises `The player is not in the lobby, which has not entered yet, failed or closed.`, and a matchmaker that refuses the change raises its sentence.

```lua
lobby:replaceData({mode = 'duel', started = true})
```

### lobby:replaceMemberData(data)

Replaces what the player shows the other members with the map `data` of strings, numbers and booleans, such as that it is ready. Each player changes its own data alone, and every member hears `memberDataChanged` once the matchmaker took it. It raises the same messages as [`lobby:replaceData`](#lobbyreplacedatadata).

```lua
lobby:replaceMemberData({team = 'red', ready = true})
```

### lobby:removeMember(member)

Takes the member with the ID `member` out of the lobby, which only the owner does. The removed player hears `closed` with the code `removed`, and the others hear `left`. It may come back by the invite code, and only a [lock](#lobbylock) keeps it out. An ID that no other member has raises `No other member of the lobby has the ID "<member>".` with the code `notFound`.

```lua
for _, member in ipairs(lobby.members) do
    if member.id ~= lobby.localMember and not member.data.ready then
        lobby:removeMember(member.id)
    end
end
```

### lobby:transferOwnership(member)

Makes the member with the ID `member` the owner of the lobby, which only the owner does. Every member hears `ownerChanged` once the matchmaker took it. The peer with the role `'server'` that the earlier owner opened ends with it, so the new owner opens the next one. It raises the same messages as [`lobby:removeMember`](#lobbyremovemembermember).

```lua
lobby:transferOwnership(lobby.members[2].id)
```

### lobby:lock()

Closes the door, which only the owner does, such as when the match starts. No search finds a locked lobby, and nobody joins it, by its invite code either. The members stay, and one that lost its connection still comes back. Every member hears `lockChanged` once the matchmaker took it.

```lua
lobby:lock()
```

### lobby:unlock()

Opens the door again, so searches find the lobby and players join it.

```lua
lobby:unlock()
```

### lobby:close()

Leaves the lobby without reporting anything more to this player, and every other member hears it leave. Closing a closed lobby does nothing.

```lua
lobby:close()
```

### Properties

#### lobby.state

Read-only string: `'entering'` while the matchmaker makes or joins the lobby, `'entered'` while the player is in it, `'failed'` when it could not enter and `'closed'` once it closed.

```lua
print(lobby.state) -- entered
```

#### lobby.id

Read-only string with the ID of the lobby, which searches report, or an empty string before it entered.

```lua
print(lobby.id)
```

#### lobby.inviteCode

Read-only string with the invite code of the lobby that other players join by, or an empty string where the matchmaker has none.

```lua
print('Join with ' .. lobby.inviteCode .. '.')
```

#### lobby.owner

Read-only string with the ID of the member who owns the lobby.

```lua
local owns = lobby.owner == lobby.localMember
```

#### lobby.localMember

Read-only string with the ID of the member of this player.

```lua
print(lobby.localMember)
```

#### lobby.maxMembers

Read-only integer with the members that the lobby holds at most.

```lua
print(#lobby.members .. ' of ' .. lobby.maxMembers)
```

#### lobby.locked

Read-only boolean, which is `true` while the owner lets nobody else join.

```lua
if not lobby.locked then
    print('Join with ' .. lobby.inviteCode .. '.')
end
```

#### lobby.data

Read-only table with the data of the lobby, a map of strings, numbers and booleans.

```lua
print(lobby.data.mode)
```

#### lobby.members

Read-only list of the members of the lobby in the order they came in, each a table with `id`, `name`, `data`, the map that the member shows the others, which is empty for one that shows none, and `connected`, which is `false` while the member lost its connection to the matchmaker and may still come back.

```lua
for _, member in ipairs(lobby.members) do
    print(member.name .. (member.data.ready and ' is ready' or ' is not ready') .. (member.connected and '' or ' (away)'))
end
```

#### lobby.failure

Read-only table `{code, message}` that says why the lobby failed or closed by itself, or `nil`. The table of [`lobby:receive`](#lobbyreceive) lists the codes and the sentences of a lobby server.

```lua
if lobby.state == 'failed' then
    print(lobby.failure.message)
end
```

## LobbyServer

A `LobbyServer`, named `haylen.LobbyServer` in messages, is the server that [`net.newLobbyServer`](#netnewlobbyserveroptions) makes. It holds its lobbies in memory alone and works at the start of every frame. It lasts until it closes, its owner ends or the app stops, whether or not the app holds it.

### server:addPeer(peer)

Serves the lobbies to the clients of `peer` too, the peer of a server of any transport, such as the one of [`net.newWebSocketServer`](#netnewwebsocketserveroptions) for pages and the one of [`net.newUdpSession`](#netnewudpsessionoptions) for native apps, whose players then share the lobbies. The server takes the peer, so the app no longer uses it. The peers of one server need the same `maxMessageSize`, of `109407` or more, so every message of a player reaches the players of the other peers, and a peer with another one is an error.

```lua
lobbies:addPeer(net.newUdpSession({role = 'server', port = 7401, maxConnections = 500}):addPeer())
```

### server:stats()

Returns a table with the `players` that are connected, the `lobbies`, the `members` of all of them, those who are away too, and the `relayedBytes` that the server carried between players since it started.

```lua
local stats = lobbies:stats()
print(stats.players .. ' players in ' .. stats.lobbies .. ' lobbies.')
```

### server:close()

Ends every lobby and the connections of the players. Closing a closed server does nothing.

```lua
lobbies:close()
```

## LobbyConnection

A `LobbyConnection`, named `haylen.LobbyConnection` in messages, is the connection of the player to a lobby server, which [`net.connectLobbies`](#netconnectlobbiesname-options) makes. It lasts until it closes, its owner ends or the app stops, whether or not the app holds it. When it ends, the lobbies of the player turn `'closed'` and the name is free again. The players of the peers leave too, the direct ones included when the app closed the connection. After a server that stayed away, the direct ones stay until the app closes the peer.

When the connection to the server is lost, the state turns `'reconnecting'` and the lobbies stay `'entered'`. The players that a peer reaches directly play on, and the ones that the server alone reaches leave. Once the connection is back, the lobbies report what changed meanwhile, and those players join again. A server that stays away longer than its `resumeWindow` ends the connection.

### connection:close()

Leaves every lobby, which the other members hear at once, and ends the connection. Closing a closed connection does nothing.

```lua
connection:close()
```

### Properties

#### connection.state

Read-only string: `'connecting'` until the server answers, `'open'`, `'reconnecting'` while the server is away and `'closed'`.

```lua
print(connection.state) -- open
```

#### connection.failure

Read-only table `{code, message}` that says why the connection closed by itself, or `nil` while it lasts and once the app closed it. Besides `The connection to the lobby server ended.`, it is one of these. A connection that the network refused at once has the code `failed`.

| Code | Sentence | Cause |
| --- | --- | --- |
| `timeout` | `The lobby server did not answer.` | The connection of the peer failed, or it reached no server within `connectTimeout`. |
| `versionMismatch` | `The lobby server runs another version of Haylen. Build the server and the app with the same one.` | The two speak different versions of the protocol of lobbies. |
| `badData` | `The lobby server sent a message that this version of Haylen does not understand.` | The server of the address is no lobby server. |

```lua
if connection.state == 'closed' then
    print(connection.failure and connection.failure.message or 'The app left.')
end
```

## Events

The method [`socket:on`](#socketonevent-listener-options) listens to these events. The engine delivers them at the start of each frame, in the order they arrived, before the app updates.

| Event | Listener arguments | Meaning |
| --- | --- | --- |
| `'connected'` | none | The connection is up, the first time or after reconnecting. The property `socket.protocol` holds the subprotocol that the server picked. |
| `'message'` | `data` (string), `binary` (boolean) | A whole message arrived. A text message arrives as a UTF-8 string with `binary` set to `false`, and a binary message arrives as a string of raw bytes with `binary` set to `true`. |
| `'pong'` | `payload` (string) | A pong frame arrived: the answer of the server to [`socket:ping`](#socketpingpayload), or one that it sent to keep the connection alive. Browsers never report pongs to the page, so the browser build never fires it. |
| `'error'` | `failure` (table) | The connection failed. The table holds the `code` and the `message` of the failure, which [errors](#errors) lists. A `closed` event follows, with code `1006` on native builds, unless the socket reconnects. |
| `'disconnected'` | `code` (integer), `reason` (string) | An open connection ended, before the socket reconnects or closes. The property `socket.state` already reads `'reconnecting'` or `'closed'`, so sending from the listener raises an error, and `close()` there ends a reconnecting socket instead of its next attempt. |
| `'reconnecting'` | `attempt` (integer), `delay` (number) | The socket planned its next attempt, counted from `1`, after a wait of `delay` seconds. |
| `'closed'` | `code` (integer), `reason` (string) | The socket is done: the app closed it, reconnection is off or it gave up. It is the last event of the socket. |

The method [`transport:on`](#transportonevent-listener-options) listens to the events of a session that [`net.connectWebTransport`](#netconnectwebtransporturl-options) opened, which come at the start of each frame in the order they arrived.

| Event | Listener arguments | Meaning |
| --- | --- | --- |
| `'connected'` | none | The session is open, so it opens streams and sends datagrams. |
| `'stream'` | `stream` ([`WebTransportStream`](#webtransportstream)) | The server opened a stream, whose bytes come after this event. |
| `'datagram'` | `bytes` (string) | A datagram of the server arrived whole. |
| `'error'` | `failure` (table) | The session failed. The table holds the `code` and the `message` of the failure, as [errors](#errors) describes. The event `closed` follows. |
| `'closed'` | `code` (integer), `reason` (string) | The session ended, with the application error code and the reason of the side that closed it. It is the last event of the session. |

The method [`stream:on`](#streamonevent-listener-options) listens to the events of one stream.

| Event | Listener arguments | Meaning |
| --- | --- | --- |
| `'data'` | `bytes` (string) | Bytes of the server arrived, in order. |
| `'finished'` | none | The server ended its writing, and all of its bytes arrived. |
| `'reset'` | `code` (integer) | The server gave up its writing with an application error code, so the bytes that did not arrive yet never do. |
| `'stopped'` | `code` (integer) | The server reads the stream no longer, with an application error code, so what the app writes on it from then on is dropped. |

The event bus of [`haylen.events`](events.md#engine-events) hears the same moments of every socket as `webSocketConnected`, `webSocketDisconnected` and `webSocketReconnecting`.

```lua
local events = require('haylen.events')

events.on('webSocketDisconnected', function(socket)
    print('Lost ' .. socket.url .. ' with code ' .. socket.code .. '.')
end)
```

## Errors

Every failure of the module takes one shape, a table with its `code` and its `message`. A function or method that fails raises the table, a promise that rejects gives it as the third result of `:await()`, the event `error` hands it to its listener, and the item `failed` of a `receive` carries the `code` next to its sentence. Compare the `code`, which stays the same, and show the `message` to people. The function `tostring` reads the table as its message.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://play.example.com/room')
local sent, failure = pcall(socket.send, socket, 'Hello.')
if not sent and failure.code == 'notOpen' then
    print('The message waits for the connection.')
end
```

| Code | Cause |
| --- | --- |
| `badData` | The other side sent bytes that break the form of its protocol, or that no session of players or state replicator of the same types sends, or the bytes of `net.newReplay` are no recording. |
| `busy` | The other side takes nothing more until it caught up, such as a server that allows no more streams at once or a UDP server that acknowledged nothing of a client for a while. The same call works later. The peer of a lobby fails with it while more than 4 MB wait for the lobby server. Any other peer of a server never fails with it, since [a client that does not keep up leaves](../network/architecture.md#a-client-that-does-not-keep-up). |
| `cancelled` | The owner or the cancellation of a call ended first, or the player turned the sign-in down. |
| `failed` | Any other failure, such as a refused connection, a host that does not resolve or a port that another program holds. |
| `invalid` | The call got a value that it does not take, such as an unknown option, an address of another scheme or broken bytes of MessagePack, or it does not fit the state of its object, such as a second peer of a session that holds one. |
| `lobbyFull` | The lobby holds as many members as it takes. |
| `lobbyLocked` | The owner of the lobby locked it, so nobody joins it. |
| `notFound` | The peer does not reach the player, no lobby has the ID or the invite code, or no plugin added a transport, a matchmaker or an authenticator of the name. |
| `notOpen` | The socket, the session, the stream, the peer or the lobby is not open, since it still connects or since it ended. |
| `offline` | The device has no network, or the service of a sign-in cannot be reached. |
| `refused` | The service of a sign-in does not let the account in, such as a banned one. |
| `removed` | The owner of the lobby removed the player. |
| `serverFull` | The server of a UDP session holds as many players as it takes, or a lobby server as many lobbies. |
| `serverMismatch` | The server of a UDP session is not the one that the key in `serverKey` names, or has no static key. |
| `sessionExpired` | The server of a UDP session or of a lobby no longer knows the player, since the time to come back ran out, or the saved sign-in of the player ran out. |
| `timeout` | The other side did not answer in time. |
| `tokenExpired` | The connect token of a UDP session expired. |
| `tokenInvalid` | The connect token carries another signature or names another server. |
| `tokenRequired` | The server takes only players with a connect token. |
| `tokenUsed` | A player joined with the connect token before. |
| `tooLarge` | The bytes are more than one message, one datagram, one ping or one close reason carries, or a message of the server passed `maxMessageSize`. |
| `unsupported` | The platform lacks what the call needs, such as a WebTransport client, WebRTC connections, ping frames or the service of a sign-in. |
| `versionMismatch` | The server of a UDP session or of lobbies speaks another version of its protocol, the players of a lobby have another version of the app, or another version of Haylen made the recording of `net.newReplay`. |

A plugin that provides a transport, a matchmaker or an authenticator may add codes of its own, which start with its id, such as `store-network.banned`. An argument of another type, such as a number where a table goes, is a mistake in the code and raises the plain error of Lua, `bad argument #<n> to '<function>'`.

These messages are raised by the functions and methods. Each one has the code `invalid` unless its cause is one that the table above names for another code.

| Message | Cause |
| --- | --- |
| `The WebSocket address "<url>" must start with "ws://" or "wss://".` | The address of `net.connectWebSocket` has another scheme. |
| `The WebSocket address holds a space, a line break or another control character. Write it percent-encoded, such as "%20" for a space.` | The address of `net.connectWebSocket` holds text that was not encoded. |
| `The WebSocket address "<url>" names no host.` | The address of `net.connectWebSocket` has nothing between its scheme and its path. |
| `The WebSocket address "<url>" has the port "<port>", and a port is a number from 1 to 65535.` | The port of the address is something else. |
| `The WebSocket address "<url>" has a fragment, which a WebSocket cannot carry.` | The address holds a `#`. |
| `The WebSocket address "<url>" names a user, which a WebSocket cannot carry.` | The address holds a user or a password before an `@`. |
| `The WebSocket address "<url>" opens a bracket around its host and never closes it.` | The IPv6 address of the host has no `]`. |
| `The WebSocket address "<url>" has text after the bracket of its host.` | Something else than a port follows the `]` of the host. |
| `The WebSocket subprotocol "<name>" is not a token, which is one or more visible ASCII characters other than ( ) < > @ , ; : \ " / [ ] ? = { }.` | A name of the option `protocols` is empty or holds a space, a line break, a separator or a character outside ASCII. |
| `The WebSocket subprotocol "<name>" is listed twice.` | The option `protocols` names a subprotocol twice. |
| `A WebSocket needs a maximum message size between 1 and 2147483647 bytes.` | The option `maxMessageSize` is `0` or above `2147483647`. |
| `A WebSocket needs a connect timeout above 0 and at most 3600 seconds.` | The option `connectTimeout` is not above `0` and at most `3600`. |
| `A WebSocket needs a keep-alive from 0 to 3600 seconds.` | The option `keepAlive` is not from `0` to `3600`. |
| `WebSocket reconnection needs finite delays from zero up with the maximum at least the initial one, a finite multiplier of at least 1, a jitter between 0 and 1 and a maximum of attempts of at least 0.` | A key of `reconnect` is out of its range or is not a finite number. |
| `An owner must be a table or a userdata, not <type>.` | The option `owner` of a function or a method is another type. |
| `Unknown option "<key>".` | An options table has a key that the function does not take. |
| `The WebSocket has no event "<event>". Its events are "connected", "message", "pong", "disconnected", "reconnecting", "closed" and "error".` | The method `socket:on` names another event. |
| `The WebSocket to "<url>" is not open.` | The methods `send`, `sendBinary` or `ping` ran while the socket was not open. |
| `A WebSocket ping carries at most 125 bytes.` | The payload of `socket:ping` is longer. |
| `The WebSockets of this platform cannot send ping frames.` | The method `socket:ping` ran in the browser build, or on a port whose WebSockets the platform carries. |
| `A WebSocket closes with code 1000 or a code between 3000 and 4999.` | The method `socket:close` got another code. |
| `bad argument #1 to 'close' (integer out of range)` | The code of `socket:close` is beyond the 32-bit integers. |
| `A WebSocket close reason fits in 123 bytes.` | The reason of `socket:close` is longer. |
| `The type "haylen.WebSocket" has no member "<name>".` | The code read a member that a socket does not have. |
| `The bytes are not valid MessagePack: <problem>.` | The bytes of `net.decodeMessagePack`, `net.decodeMessagePackAsync` or a method of a codec are broken, such as a timestamp of another size than its forms. |
| `The bytes hold the integer <value>, above 9223372036854775807, the largest Lua integer. Decode with the option "largeIntegers" set to "signed" to read the negative integer of the same 64 bits.` | A decode met an unsigned integer that no Lua integer holds, and its option `largeIntegers` is `'refuse'`. |
| `The bytes hold a map with a nil key, which a Lua table cannot hold.` | A decoded map has a `nil` key. |
| `The bytes hold a map with a key that is not a number, which a Lua table cannot hold.` | A decoded map has a key of NaN. |
| `The bytes hold an extension of type <type>, which no extension of the codec decodes. Decode them with a codec of "net.newMessagePack" whose "extensions" decode the type.` | A decoded message holds an extension whose type has no decoder in the codec. |
| `The value cannot be encoded as MessagePack: <problem>.` | The value of `net.encodeMessagePack` or `codec:encode` holds what MessagePack cannot hold, nests deeper than 128 levels, or a table changed while it was encoded. |
| `The type of a MessagePack extension is an integer from -128 to 127.` | An extension of `net.newMessagePack` has no type or one out of range. |
| `A MessagePack extension takes a "decode" function, an "encode" function with its "metatable", or both.` | An extension of `net.newMessagePack` has neither function. |
| `A MessagePack extension that encodes takes the "encode" function with the "metatable" of the values it encodes.` | An extension of `net.newMessagePack` has `encode` without `metatable`, or the other way. |
| `Two MessagePack extensions of one codec decode the type <type>. Give each type one decoder.` | Two extensions of a codec decode the type. |
| `Two MessagePack extensions of one codec encode the values of one metatable. Give each metatable one encoder.` | Two extensions of a codec encode the values of the metatable. |
| `Item <index> of the MessagePack extensions is no table. Give each extension as a table with its "type" and its functions.` | The list `extensions` of `net.newMessagePack` holds another value. |
| `The "extensions" of a MessagePack codec are a list of tables, one for each extension.` | The option `extensions` of `net.newMessagePack` is no table. |
| `The "<key>" of the MessagePack extension of type <type> is no function.` | The key `decode` or `encode` of an extension holds another value. |
| `The "metatable" of the MessagePack extension of type <type> is no table.` | The key `metatable` of an extension holds another value. |
| `A MessagePack timestamp holds from 0 to 999999999 nanoseconds, and <value> is outside that range.` | The nanoseconds of `net.messagePackTimestamp` are out of range. |
| `The encoder of the MessagePack extension of type <type> returned no string of bytes.` | The `encode` function of an extension returned another value. |
| `This platform has no WebTransport client, so the WebTransport connections of the engine cannot connect.` | The function `net.connectWebTransport`, or `net.newWebTransportSession` without `fallbackUrl`, ran in a browser without WebTransport or on a platform without QUIC. |
| `The WebTransport address "<url>" must start with "https://".` | The address of `net.connectWebTransport` or the option `url` of `net.newWebTransportSession` has another scheme or is missing. |
| `The WebTransport address holds a space, a line break or another control character. Write it percent-encoded, such as "%20" for a space.` | The address of `net.connectWebTransport` or the option `url` of `net.newWebTransportSession` holds text that was not encoded. |
| `The page of a browser sends no headers with a WebTransport session. Carry their values in the address or in the first bytes of a stream.` | The option `headers` of `net.connectWebTransport` holds a header in the browser build. |
| `The headers of a WebTransport session are a table with a string for the name and the value of each one.` | The option `headers` holds a list or a value that is no string. |
| `The name "<name>" of a WebTransport header holds characters that no header takes. Use letters, digits and dashes.` | A name of `headers` is empty or holds a space or a separator. |
| `HTTP/3 carries no header "<name>", which belongs to the connection. Remove it from the headers of the WebTransport session.` | A name of `headers` is one that manages a connection of HTTP/1, such as `connection` or `host`. |
| `The value of the WebTransport header "<name>" holds a line break or a zero byte.` | A value of `headers` would end its header. |
| `The WebTransport session with "<url>" is not open.` | The method `transport:openStream` or `transport:sendDatagram` ran before the event `connected` or after the session closed. |
| `The WebTransport server allows no more streams at once.` | The method `transport:openStream` ran on a native build while the server allows no more streams. Finish streams first. |
| `A datagram of <size> bytes is larger than the <largest> bytes that one datagram of this WebTransport session carries. Send it on a stream.` | The method `transport:sendDatagram` got more bytes than `transport.maxDatagramSize`. |
| `The reason of a WebTransport session that closes holds at most 1024 bytes, and this one holds <size>.` | The reason of `transport:close` is too long. |
| `The WebTransport session of the stream is not open.` | The method `stream:write` ran after the session closed. |
| `The server alone writes on this WebTransport stream. Open a stream of this side to send bytes.` | The method `stream:write` ran on a stream of one direction that the server opened. |
| `This WebTransport stream was finished, so nothing more is written on it.` | The method `stream:write` ran after `stream:finish`. |
| `This WebTransport stream was reset, so nothing more is written on it.` | The method `stream:write` ran after `stream:reset`. |
| `The WebTransport session has no event "<event>". Its events are "connected", "stream", "datagram", "error" and "closed".` | The method `transport:on` got another name. |
| `The WebTransport stream has no event "<event>". Its events are "data", "finished", "reset" and "stopped".` | The method `stream:on` got another name. |
| `The fallback address "<url>" of a WebTransport session must start with "ws://" or "wss://".` | The option `fallbackUrl` of `net.newWebTransportSession` has another scheme. |
| `The "keepAlive" of WebTransport is a time in seconds below 30, after which a silent connection ends, or 0 for none.` | The option `keepAlive` of `net.connectWebTransport`, `net.newWebTransportSession` or `net.newWebTransportServer` is something else. |
| `The certificate hash "<hash>" of a WebTransport session is not the 64 hexadecimal digits of a SHA-256 hash.` | An item of the option `serverCertificateHashes` of `net.connectWebTransport` or `net.newWebTransportSession` is something else. |
| `A WebTransport session holds the peer of one player, which it already has.` | The method `session:addPeer` ran a second time. |
| `A message of <size> bytes is larger than the <largest> bytes that one datagram of this WebTransport session carries. Send it on a reliable channel.` | The method `peer:send` of a WebTransport peer got an unreliable message larger than a datagram. |
| `A local network needs a latency and a jitter of 0 seconds or more.` | The option `latency` or `jitter` of `net.newLocalNetwork` is negative or not finite. |
| `A local network needs a loss from 0 up to below 1.` | The option `loss` of `net.newLocalNetwork` is out of its range. |
| `The conditions of a network need a latency and a jitter of 0 seconds or more.` | The value `latency` or `jitter` of `net.setConditions` is negative or not finite. |
| `The conditions of a network need a loss from 0 up to below 1.` | The value `loss` of `net.setConditions` is out of its range. |
| `This peer records already. Stop its recording before another one starts.` | The method `peer:startRecording` ran twice for one peer. |
| `This peer records nothing. Start a recording before it stops.` | The method `peer:stopRecording` ran without a recording. |
| `The tools of the network do not follow this peer.` | The peer of a replay cannot record and is not shared. |
| `These bytes are no recording of a match, or they are damaged. Play the bytes that "stopRecording" of a peer returned.` | The function `net.newReplay` got other bytes, or a file that lost a part. The code is `badData`. |
| `Another version of Haylen made this recording of a match. Play it with the version that made it.` | The format of the recording is another one. The code is `versionMismatch`. |
| `A replay holds one peer. Close it before another one plays.` | The method `replay:addPeer` ran while a peer of the replay is open. |
| `A replay plays through its peer. Add the peer before the replay advances.` | The method `replay:advance` ran before `replay:addPeer`. |
| `A replay advances by a finite step of 0 seconds or more.` | The step of `replay:advance` is negative or not finite. |
| `A local network needs messages of 1 byte or more on every channel.` | The option `maxReliableSize` or `maxUnreliableSize` of `net.newLocalNetwork` is `0`. |
| `A local network advances by a finite step of 0 seconds or more.` | The step of `network:advance` is negative or not finite. |
| `A local network holds one server at most.` | The method `network:addPeer` adds a second server. |
| `This platform has no WebRTC connections, so the WebRTC sessions of the engine cannot connect.` | The function `net.newWebRtcSession` ran in an app that removes the plugin `haylen.net.webrtc`, or on a port without WebRTC. |
| `This platform gives an app no UDP socket, so its players reach each other directly over WebRTC alone, with a WebRTC session.` | The function `net.newDirectSession` ran in the browser build. |
| `The address "<url>" names no STUN server. Write it such as "stun:lobby.example.com:3478".` | An address in the option `iceServers` of `net.newDirectSession` is none of a STUN or a TURN server. |
| `A direct session needs a largest message between 1 and 563200 bytes.` | The option `maxMessageSize` of `net.newDirectSession` is out of its range. |
| `A direct session needs a timeout of more than 0 seconds.` | The option `timeout` of `net.newDirectSession` is not above `0` or not finite. |
| `A direct session needs a rate of packets above 0 per second.` | The option `maxPacketsPerSecond` of `net.newDirectSession` is not above `0` or not finite. |
| `The player of a direct session has an ID above 0.` | The method `session:addPeer` of a direct session got the ID `0`. |
| `A direct session holds the peer of one player, which it already has.` | The method `session:addPeer` of a direct session ran a second time. |
| `Add the peer of this direct session with "addPeer" before it connects.` | The method `session:connect` or `session:signal` of a direct session ran before `session:addPeer`. |
| `The peer of this direct session left the session, so the session connects no more.` | The method `session:connect` or `session:signal` of a direct session ran after the peer closed. |
| `Every item of "iceServers" is a table with "urls" and, for a TURN server, "username" and "credential".` | An item of the option `iceServers` is not a table. |
| `Every ICE server of a WebRTC session needs one address or more in "urls".` | An item of the option `iceServers` has no address. |
| `The player of a WebRTC session has an ID above 0.` | The method `session:addPeer` got the ID `0`. |
| `A WebRTC session holds the peer of one player, which it already has.` | The method `session:addPeer` ran a second time. |
| `Add the peer of this WebRTC session with "addPeer" before it connects.` | The method `session:connect` or `session:signal` ran before `session:addPeer`. |
| `The peer of this WebRTC session left the session, so the session connects no more.` | The method `session:connect` or `session:signal` ran after the peer closed. |
| `The player <id> connects to other players with IDs above 0, never to the player <other>.` | The method `session:connect` or `session:signal` named the ID `0` or the player of the session. |
| `The player <id> connects to the player <other> already.` | The method `session:connect` named a player that the peer connects to. |
| `The client <id> connects to its server alone, so it cannot connect to the player <other>.` | A client connects to a second player. |
| `A client joins a local network that holds a server, so add the server first.` | The method `network:addPeer` adds a client to a network without a server. |
| `A local network holds a server with its clients or members, never both.` | The method `network:addPeer` mixes members with a server or clients. |
| `The player <id> does not reach the player <other>.` | The methods `peer:send`, `peer:stats` or `peer:disconnect`, or the method `session:tokenData` of a UDP session, name a player that the peer does not reach. |
| `A message of <size> bytes is larger than the <largest> bytes that the channel "<channel>" carries.` | The data of `peer:send` is larger than `peer:maxMessageSize` of its channel. |
| `More than <count> bytes wait for the lobby server, which carries a bounded number of bytes for each player in a second, so it takes another message only once some of them left.` | The method `peer:send` of a peer of a lobby sent more on the reliable channels than the lobby server carries, with the code `busy`. Send it again in a later frame. |
| `The connection holds <count> pieces of messages that wait for the other side to acknowledge them, so it takes the <count> pieces of this message only once the other side acknowledged more.` | The method `peer:send` of the client of a UDP session or of a direct session sent more on the reliable channels than the network carries, with the code `busy`. Send it again in a later frame. |
| `The peer is closed.` | A method of a peer ran after `peer:close`. |
| `A WebSocket server needs the address to listen on in "host", such as "0.0.0.0" for every network of the machine.` | The option `host` of `net.newWebSocketServer` is empty. |
| `A WebSocket server listens on a port from 0 to 65535, where 0 lets the system pick one.` | The option `port` of `net.newWebSocketServer` is out of its range. |
| `A WebSocket server needs a window to resume of 0 seconds or more, where 0 lets no player come back.` | The option `resumeWindow` of `net.newWebSocketServer` is negative or not finite. |
| `A WebSocket server needs a largest message between 1 and 2147483646 bytes.` | The option `maxMessageSize` of `net.newWebSocketServer` is out of its range. |
| `A WebSocket server needs room for at least one client in "maxConnections".` | The option `maxConnections` of `net.newWebSocketServer` is `0`. |
| `The "keepAlive" of a WebSocket server is a time in seconds below 30, or 0 for none.` | The option `keepAlive` of `net.newWebSocketServer` is something else. |
| `A WebSocket server with TLS needs both "certificateFile" and "keyFile".` | Only one of the two options was given. |
| `The server cannot read the file "<file>" of "<option>". Check that it exists, that it is not empty and that the user who runs the server may read it.` | The file of `certificateFile` or `keyFile` of a WebSocket or a WebTransport server is missing, is empty or belongs to another user when `server:addPeer` runs. |
| `A WebSocket server holds one peer at a time, which it already has.` | The method `server:addPeer` ran while the server holds a peer. |
| `This platform accepts no connections, as the page of a browser does not, so it opens no WebSocket server.` | The method `server:addPeer` ran in the browser build. |
| `The address <host>:<port> is already in use.` | Another program listens on the address of `server:addPeer`. |
| `A WebTransport server needs the address to listen on in "host", such as "0.0.0.0" for every network of the machine.` | The option `host` of `net.newWebTransportServer` is empty. |
| `A WebTransport server listens on a port from 0 to 65535, where 0 lets the system pick one.` | The option `port` of `net.newWebTransportServer` is out of its range. |
| `A WebTransport server needs a largest message between 1 and 262144 bytes.` | The option `maxMessageSize` of `net.newWebTransportServer` is out of its range. |
| `A WebTransport server needs a window to resume of 0 seconds or more, where 0 lets no player come back.` | The option `resumeWindow` of `net.newWebTransportServer` is negative or not finite. |
| `A WebTransport server needs room for at least one client in "maxConnections".` | The option `maxConnections` of `net.newWebTransportServer` is `0`. |
| `A WebTransport server needs a certificate. Name its PEM files in "certificateFile" and "keyFile", or set "certificate" to "development" for a certificate of this machine that clients trust through its hash.` | The options of `net.newWebTransportServer` name neither both PEM files nor the certificate for development. |
| `A WebTransport server shows either the certificate of "certificateFile" and "keyFile" or the certificate for development of "certificate", not both.` | The options of `net.newWebTransportServer` name PEM files with `certificate = 'development'`. |
| `A WebTransport server holds one peer at a time, which it already has.` | The method `server:addPeer` ran while the server holds a peer. |
| `This platform has no QUIC, as the page of a browser has not, so it opens no WebTransport server.` | The method `server:addPeer` of a WebTransport server ran in the browser build. |
| `A message of <size> bytes is larger than the <largest> bytes that one datagram of the session of the player <id> carries. Send it on a reliable channel.` | The method `peer:send` of a WebTransport server got an unreliable message larger than a datagram of the client. |
| `A UDP session takes the role "server" or "client".` | The option `role` of `net.newUdpSession` is `'member'`. |
| `A client of a UDP session needs the address of its server in "host".` | The option `host` of a client is missing. |
| `A client of a UDP session connects to a port from 1 to 65535, and <port> is not one.` | The option `port` of a client is out of its range. |
| `A server of a UDP session binds a port from 0 to 65535, where 0 lets the system pick one, and <port> is not one.` | The option `port` of a server is out of its range. |
| `A UDP session needs a largest message between 1 and 563200 bytes.` | The option `maxMessageSize` of `net.newUdpSession` is out of its range. |
| `A server of a UDP session takes at least one client in "maxConnections".` | The option `maxConnections` is `0`. |
| `A UDP session needs a timeout of more than 0 seconds.` | The option `timeout` is not above `0` or not finite. |
| `A UDP session needs a window to resume of 0 seconds or more, where 0 lets no player resume.` | The option `resumeWindow` is negative or not finite. |
| `A UDP session needs rates of handshakes and packets above 0 per second.` | The option `maxHandshakesPerSecond` or `maxPacketsPerSecond` is not above `0` or not finite. |
| `The options "secretKey", "tokenKey" and "serverName" belong to the server of a UDP session.` | A client has one of these options. |
| `The options "serverKey" and "token" belong to a client of a UDP session.` | A server has one of these options. |
| `A server that checks connect tokens needs the name that its tokens name in "serverName", of 1 to 255 bytes.` | A server has a `tokenKey` without a `serverName`, or with a longer one. |
| `A connect token has at most 1024 bytes, and the token has <size>.` | The option `token` is too long. |
| `The key "<name>" holds 32 bytes, and the string has <size>.` | A key of `net.newUdpSession`, `net.connectToken` or `net.verifyConnectToken` is not a string of 32 bytes. |
| `A connect token needs a time to expire in "expiresIn" of more than 0 seconds and at most 100 years.` | The option `expiresIn` of `net.connectToken` is missing, not above `0`, not finite or longer than 100 years. |
| `A connect token names a server of 1 to 255 bytes, and the name has <size>.` | The option `server` of `net.connectToken` is missing or too long. |
| `A connect token carries at most 677 bytes of data, and the data has <size>.` | The option `data` of `net.connectToken` is too long. |
| `A UDP session holds one peer at a time, which it already has.` | The method `session:addPeer` ran while the session holds a peer. |
| `The delay of the view of a match clock takes a margin and bounds from 0 steps up, the least before the most.` | The options `viewMargin`, `minViewDelay` and `maxViewDelay` are not finite, below `0` or in the wrong order. |
| `A match clock runs above 0 and at most 1000 steps in a second.` | The option `stepRate` of `net.newMatchClock` is out of its range. |
| `A match clock runs from 1 to 240 steps in one advance.` | The option `maxSteps` is out of its range. |
| `A match clock changes its speed by a share from 0 up to below 1.` | The option `maxSpeedChange` is out of its range. |
| `A match clock needs a time to settle and a drift of more than 0 seconds.` | The option `settleTime` or `maxDrift` is not above `0`. |
| `A match clock runs ahead of its authority by a finite number of steps.` | The option `lead` is not finite. |
| `The least delay of the input of a match clock is at most its largest delay.` | The option `minInputDelay` is above `maxInputDelay`. |
| `A match clock needs a calm time of more than 0 seconds.` | The option `calmTime` is not above `0`. |
| `A match clock reads from 1 to 256 samples.` | The option `samples` is out of its range. |
| `A match clock advances by a finite time of 0 seconds or more.` | The time of `clock:advance` is negative or not finite. |
| `A sample of a match clock answers a ping sent between 0 and the <time> seconds of the clock, and <sent> is not.` | The first value of `clock:addSample` is outside the time of the clock. |
| `The step that the authority of a match answers is from 0 to 9007199254740991.` | The second value of `clock:addSample` is negative, not finite or larger than any step. |
| `No transport is named "<name>". Add the plugin that provides it to the app.` | The function `net.newPeer` named a transport that no plugin of the app added. |
| `No matchmaker is named "<name>". Add the plugin that provides it to the app.` | The functions `net.hostLobby`, `net.joinLobby`, `net.joinOrHostLobby` or `net.findLobbiesAsync` named a matchmaker that no plugin of the app added. |
| `The options "maxLobbies", "maxMembers" and "maxLobbiesPerPlayer" of a lobby server are above 0.` | An option of `net.newLobbyServer` is `0`. |
| `The option "maxRequestsPerSecond" of a lobby server is a number of 10 or more.` | The option is below `10` or not finite. |
| `The option "maxBytesPerSecond" of a lobby server is a number of 262144 or more.` | The option is below the largest message or not finite. |
| `The option "connectTimeout" of a lobby connection is a number of seconds above 0.` | The option is not above `0` or not finite. |
| `The options "maxFailedJoinsPerMinute" and "maxAddressFailedJoinsPerMinute" of a lobby server are numbers of 1 or more.` | One of the options is below `1` or not finite. |
| `The option "greetingTimeout" of a lobby server is a number of seconds above 0.` | The option is `0`, negative or not finite. |
| `The option "resumeWindow" of a lobby server is a number of seconds of 0 or more.` | The option is negative or not finite. |
| `A lobby server serves its lobbies on the peer of a server, such as the one of "net.newWebSocketServer".` | The method `server:addPeer` of a lobby server got a peer with another role. |
| `A lobby server needs a peer with a "maxMessageSize" of 109407 or more, which the answer of a search takes at most, and this one has <size>.` | The session of the peer of `server:addPeer` takes smaller messages. |
| `The peers of one lobby server need the same "maxMessageSize", and this one has <size> while the others have <size>.` | The session of the peer of `server:addPeer` takes a different largest message than the ones before it. |
| `The lobby server is closed, so it serves no other peer.` | The method `server:addPeer` ran after `server:close`. |
| `The option "peer" of "connectLobbies" is missing. Give it the peer that reaches the lobby server, such as the one of "newUdpSession" or "connectWebSocket".` | The function `net.connectLobbies` got no `peer`. |
| `A player reaches a lobby server through the peer of a client, such as the one of a WebSocket.` | The option `peer` of `net.connectLobbies` has another role. |
| `The name of a player in a lobby has up to 128 bytes of UTF-8.` | The option `playerName` is longer or no UTF-8. |
| `Every ICE server of a lobby connection needs one address or more in "urls".` | An item of the option `iceServers` has no `urls`. |
| `The connection to the lobby server is closed. Connect to the server again.` | A function named the lobbies of a connection in the moment that it closed, with the code `failed`. |
| `A lobby holds at least one member.` | The option `maxMembers` of `net.hostLobby` or `net.joinOrHostLobby` is `0` on a lobby server. |
| `The ID or the invite code of a lobby has from 1 to 128 bytes of UTF-8.` | The function `net.joinLobby` got an empty or longer text for a lobby server, or one that is no UTF-8. |
| `The data of a lobby is a map of texts in UTF-8, finite numbers and booleans.` | The option `data` of `net.hostLobby` or the data of `lobby:replaceData` holds another value. The data of a member and the filter of a search have the same rule and sentences that start with `The data of a member` and `The filter of a search`. |
| `The data of a lobby takes <size> bytes, and a lobby server takes up to 2048.` | The data, or the filter of a search, is too large for a lobby server. |
| `The data of the lobby and the filter hold different values for "<key>", so no player with the same filter would find the lobby.` | The options `data` and `filter` of `net.joinOrHostLobby` contradict each other. |
| `The version of the app in a lobby has up to 128 bytes of UTF-8.` | The option `appVersion` is longer or no UTF-8. |
| `Only the owner of the lobby changes its data.` | The method `lobby:replaceData` ran on another member, with the code `failed`. |
| `Only the owner of the lobby removes a member.` | The method `lobby:removeMember` ran on another member, with the code `failed`. |
| `Only the owner of the lobby hands it to another member.` | The method `lobby:transferOwnership` ran on another member, with the code `failed`. |
| `Only the owner of the lobby locks and unlocks it.` | The method `lobby:lock` or `lobby:unlock` ran on another member, with the code `failed`. |
| `No other member of the lobby has the ID "<member>".` | The methods `lobby:removeMember` and `lobby:transferOwnership` named the player itself or somebody who is not in the lobby, with the code `notFound`. |
| `Nobody shares this peer anymore, so it sends nothing more.` | A `peer:send` came after the peer of `net.findSharedPeer` closed or left its name. The code is `notOpen`. |
| `The shared peer "<name>" needs a name that starts with the id of its plugin and a dot, such as "store-network.Match".` | The name of `net.addSharedPeer` has no word before or after its dot. |
| `The shared peer "<name>" was already added. Each name holds one shared peer.` | The app or a plugin shares another peer under the name of `net.addSharedPeer`. |
| `The owner of the peer ended, so the peer sends nothing more.` | A `peer:send` came after the owner of the peer, or the one of the session that made it, ended. |
| `The transport of the peer left the app, so the peer sends nothing more.` | A `peer:send` came after the plugin of the transport removed it. |
| `The peer of a lobby takes the ID of a lobby that the player entered in the option "lobby", and no other option.` | The options of `net.newPeer` for the lobbies of a server hold no `lobby` or another key. |
| `The player is in no lobby with the ID "<lobby>". Host or join the lobby first, and open its peer once the player entered.` | The option `lobby` of `net.newPeer` names a lobby whose state is not `'entered'`. |
| `The player holds a peer of this lobby already. Close it before another one opens.` | A second `net.newPeer` named the lobby. |
| `Only the owner of the lobby opens the peer of its server.` | Another member asked `net.newPeer` for the role `'server'`. |
| `No authenticator is named "<name>". Add the plugin that provides it to the app.` | The functions `net.signInAsync` or `net.signOut` named an authenticator that no plugin of the app added. |
| `The authenticator "<name>" gave no answer.` | The authenticator let a sign-in go without saying how it ended. The promise of `net.signInAsync` rejects with it. |
| `The authenticator "<name>" was removed before it answered.` | The plugin of the authenticator removed it, or ended, while `net.signInAsync` waited for it. |
| `The matchmaker "<name>" gave no answer.` | The matchmaker let a search go without saying what it found. The promise of `net.findLobbiesAsync` rejects with it. |
| `The matchmaker "<name>" was removed before it answered.` | The plugin of the matchmaker removed it, or ended, while `net.findLobbiesAsync` waited for it. |
| `The player is not in the lobby, which has not entered yet, failed or closed.` | A method that changes the lobby ran while its state is not `'entered'`, with the code `notOpen`. |
| The sentence of the plugin | A transport, a matchmaker or an authenticator of a plugin refused a call, such as a role that a transport does not serve or data that a matchmaker does not take. |
| `The WebSocket to "<url>" closes, so it carries no peer.` | The method `socket:addPeer` ran on a socket that closes. |
| `The WebSocket to "<url>" carries one peer, which it already has.` | The method `socket:addPeer` ran a second time. |
| `A command history takes from 1 to 64 players, and <count> is not.` | The option `players` of `net.newCommandHistory` is out of its range. |
| `A command history keeps from 1 to 1024 steps, and <count> is not.` | The option `steps` is out of its range. |
| `A command of a command history holds from 1 to 4096 bytes at most, and <size> is not.` | The option `commandSize` is out of its range. |
| `The command history has <count> players, so it has no player <player>.` | The method `commands:add` or `commands:get` named a player beyond `players`. |
| `The command of player <player> holds <size> bytes, and the command history takes at most <size>.` | The method `commands:add` got a command longer than `commandSize`. |
| `The player <player> sent two different commands for the step <step>.` | The method `commands:add` got a second command of a step that differs from the first. |
| `The command history no longer keeps the step <step>, since its first step is <step>. Keep more steps.` | The methods `commands:add` or `commands:get` named a step before `firstStep`. |
| `The command history keeps <count> steps, so it cannot reach the step <step> before the model plays the step <step> again, whose prediction was wrong. Play the mismatch again before more commands arrive, or keep more steps.` | The method `commands:add` or `commands:get` named a step so far ahead that the step that [`commands:takeMismatch`](#commandstakemismatch) returns next would leave the window. |
| `The command history keeps <count> steps, so it cannot reach the step <step> while a player has not confirmed the step <step>. Keep more steps, or wait for the commands of the slowest player.` | The methods `commands:add` or `commands:get` named a step beyond the window. |
| `bad argument #<n> to '<function>' (players count from 1)` | A player of `commands:add` or `commands:get` is below `1`. |
| `A state replicator needs at least one type of object.` | The option `types` of `net.newStateReplicator` is missing or empty. |
| `A state replicator that is not the authority needs its "localPlayer", by which it knows the objects that it owns.` | The option `localPlayer` is missing without `authority = true`. |
| `A packet of a state replicator holds up to 65535 bytes, and <size> is more.` | The option `packetSize` is out of its range. |
| `A state replicator keeps from 64 to 1024 states of an object, and <count> is not.` | The option `history` is out of its range. |
| `A state replicator takes from 1 to 65536 objects, and <count> is not.` | The option `maxObjects` is out of its range. |
| `The extrapolation of a state replicator is a finite count of steps of 0 or more.` | The option `extrapolation` is negative or not finite. |
| `The whole state of an object of the type "<type>" takes up to <size> bytes, and a packet holds <size>. Give its fields fewer bits, split the type or raise "packetSize".` | A type is too large for one packet. |
| `The state takes up to 4096 types.` | The list `types` is too long. |
| `A type of the state needs a name that no other type has, and "<type>" is not.` | A `name` of `types` is missing or repeats. |
| `The type "<type>" needs from 1 to 64 fields, and <count> is not.` | The list `fields` of a type is missing, empty or too long. |
| `A field of the type "<type>" needs a name that no other field has, and "<field>" is not.` | A `name` of `fields` is missing or repeats. |
| `The position of the type "<type>" names one of its fields that holds a vector, and "<field>" is not.` | The key `position` of a type names no field, or one of another kind. |
| `The priority of the type "<type>" is finite and above 0.` | The key `priority` of a type is out of its range. |
| `The radius of the type "<type>" is finite and 0 or more, and needs the "position" that it measures from.` | The key `radius` of a type is out of its range, or the type has no `position`. |
| `The field "<field>" of the type "<type>" takes no "min" and no "max", which only integers, numbers, vectors and colors have.` | A field of another kind has a range. |
| `The field "<field>" of the type "<type>" needs both "min" and "max", or none of them.` | A number or a vector has only one end of its range. |
| `The field "<field>" of the type "<type>" needs a finite "min" below its "max".` | The range of a field is empty or not finite. |
| `The field "<field>" of the type "<type>" needs a "min" and a "max" without a fraction, since it holds integers.` | An integer has a range with a fraction. |
| `The field "<field>" of the type "<type>" has more values than 32 bits hold. Give it a smaller range or a larger "precision".` | The range of a field divided by its precision is too large. |
| `The field "<field>" of the type "<type>" takes no "precision", which only numbers, vectors, rotations and colors have.` | A field of another kind has a precision. |
| `The field "<field>" of the type "<type>" needs a "precision" above 0 that is finite.` | The key `precision` is out of its range. |
| `The field "<field>" of the type "<type>" needs a "precision" from 0.000001 to 1 radian.` | The key `precision` of a rotation is out of its range. |
| `The field "<field>" of the type "<type>" needs a "maxSize" from 1 to 255 bytes.` | The key `maxSize` of a string is out of its range. |
| `The field "<field>" of the type "<type>" cannot interpolate, which only numbers, vectors, rotations and colors do.` | A field of another kind has `interpolate`. |
| `The field "<field>" of the type "<type>" takes a "snapDistance" of 0 or more that is finite, and only when it interpolates.` | The key `snapDistance` is out of its range, or the field does not interpolate. |
| `The field "<field>" of the type "<type>" takes a value of the kind "<kind>", and got one of the kind "<kind>".` | A value of `state:setValue`, of a target or of `initial` has another kind. |
| `The field "<field>" of the type "<type>" takes values from <min> to <max>, and <value> is not.` | A value is outside the range of its field. |
| `The field "<field>" of the type "<type>" takes integers, and <value> is not.` | A value of an integer has a fraction. |
| `The field "<field>" of the type "<type>" takes strings of up to <size> bytes, and one of <size> bytes is longer.` | A text is longer than `maxSize`. |
| `The field "<field>" of the type "<type>" travels as a float of 32 bits, which cannot hold <value>.` | A number without a range is too large or not finite. |
| `The field "<field>" of the type "<type>" cannot hold <value> with its precision of <precision>.` | A number with a precision and no range is too large or not finite. |
| `The field "<field>" of the type "<type>" belongs to <writer>, so this player only reads it.` | The method `state:setValue` wrote a field of the authority or of the owner of the object. |
| `The type "<type>" has no field "<field>".` | A method named a field that the type does not describe. |
| `The state replicator has no type of objects named "<type>".` | The method `state:addObject` named a type that `types` does not describe. |
| `The state replicator has no object <object>.` | A method named an object that left or that this player does not show. |
| `This player is the authority of the state, and only a player whose authority left goes on with another one.` | The method `state:changeAuthority` ran on the authority. |
| `The objects that a player shows already are up to <count> identifiers above 0.` | The option `objects` of `state:addPlayer` holds `0` or more than twice `maxObjects`. |
| `The state replicator has no player <player>.` | A method named a player that `state:addPlayer` did not add. |
| `The state replicator already has the player <player>.` | The method `state:addPlayer` ran twice for a player. |
| `A state replicator that is not the authority takes one player, the authority.` | The method `state:addPlayer` ran a second time on a client. |
| `Only the authority of the state adds and removes objects and changes their owner and groups. Ask it with a message.` | The methods `state:addObject`, `state:removeObject`, `state:setOwner` or `state:setGroups` ran on another player. |
| `The state replicator holds <count> objects, the most that it takes. Raise "maxObjects" for every player.` | The method `state:addObject` passed `maxObjects`. |
| `The authority shares more than the <count> objects that this player takes. Raise "maxObjects" for every player.` | A packet for `state:read` holds more objects than the `maxObjects` of this player lets it take. |
| `The bytes in a step of a player are finite and 0 or more.` | The option `bytesPerStep` of `state:addPlayer` or the bytes of `state:setBytesPerStep` are out of their range. |
| `The viewpoint of a player is finite.` | The place of `state:setViewpoint` is not finite. |
| `The priority of an object is finite and above 0.` | The option `priority` of `state:addObject` is out of its range. |
| `The radius of an object is finite and 0 or more, and needs a type with a "position", which "<type>" may lack.` | The option `radius` of `state:addObject` is out of its range, or its type has no `position`. |
| `The state captures its steps in ascending order up to 4294967295, and <step> does not come after <step>.` | The method `state:capture` got a step that is not after the last one. |
| `The state replicator writes the packets of a step that it captured. Call "capture" first.` | The method `state:write` ran before `state:capture`. |
| `The state shows a finite step.` | The step of `state:update` is not finite. |
| `The step of a value in the past is finite.` | The step of `state:valueAt` is not finite. |
| `The state packet is damaged or comes from an app that describes its objects another way.` | The method `state:read` got bytes that no replicator of the same `types` wrote. |
| `The state replicator is still showing or capturing the state. Call it again once that call returned.` | A metamethod of a target called the replicator while it read or wrote that target. |
| `A table that holds an object of the type "<type>" has no "<field>", which this player writes. Set the field in the table before it captures the state, or bind the table to the other fields alone.` | The method `state:capture` read a table without a value for a field. |
| `An object of the type "<name>" cannot hold the field "<field>" of the type "<type>", since it has no property with that name and the kind "<kind>" that can be written.` | The method `state:bind` named a field that the target has no property for. |
| `An object of the type "<name>" has no property that holds a field of the type "<type>". A property holds the field with its name and its kind.` | The method `state:bind` got an object that has none of the fields. |
| `bad argument #2 to 'bind' (table or object of a registered type, such as a node expected, got <type>)` | The target of `state:bind` is something else. |

These messages reach the `error` event of a socket. A connection that did not open in time has the code `timeout`, a message larger than `maxMessageSize` the code `tooLarge`, bytes that break the form of a WebSocket or of a session the code `badData`, and every other one the code `failed`.

| Message | Cause |
| --- | --- |
| `The server of the WebSocket "<url>" did not answer for <seconds> seconds, so the connection counts as lost.` | The server left the ping of the option `keepAlive` without an answer, such as after the device changed its network. |
| `The WebSocket connection to "<url>" did not open within <seconds> seconds.` | An attempt did not open within `connectTimeout`, on every platform. This also covers browsers that would wait minutes for a server that never answers. |
| `The WebSocket connection to "<url>" failed. The server refused the connection.` | Nothing listens on the port, on native builds. |
| `The WebSocket connection to "<url>" failed. The host "<host>" was not found.` | The host name does not resolve, on native builds. |
| `The WebSocket connection to "<url>" failed. The host "<host>" is out of reach of this network.` | No route leads to the host, on native builds. |
| `The WebSocket connection to "<url>" failed. The server reset the connection.` | The server dropped the connection, on native builds. |
| `The WebSocket connection to "<url>" failed. The TLS handshake failed with "<reason>".` | The secure connection of a `wss://` address failed, such as for a certificate that does not verify, on native builds. |
| `The WebSocket connection to "<url>" failed. The server did not accept the WebSocket and answered "<answer>".` | The server refused the upgrade to a WebSocket, on native builds. |
| `The WebSocket connection to "<url>" failed. The network libraries reported "<text>".` | Any other failure of a native build. |
| `The WebSocket connection to "<url>" failed. No CA trust store was found for certificate verification: <searched places>.` | A native build outside Windows found no trust store to check certificates with. |
| `The WebSocket connection to "<url>" failed. No trusted root certificate was found in the system store of Windows.` | A Windows build found no trusted root certificate to check certificates with. |
| `The server sent a WebSocket message larger than the maximum of <size> bytes.` | A message passed `maxMessageSize`, on native builds. The socket then closes with code `1009`. |
| `The server at "<url>" is no server of a session of players, since it sent a message of a channel before its welcome.` | The socket carries a peer, and the first message of the server was no welcome. The socket then closes. |
| `The server at "<url>" is no server of a session of players. <sentence>` | The socket carries a peer, and the welcome of the server is no JSON object with valid IDs and a valid largest message, which the second sentence names, such as `The welcome of the server lacks the key "player".`. The socket then closes. |
| `The server at "<url>" sent a text message after its welcome, while a session carries binary messages alone.` | The socket carries a peer, and the server broke the form of its messages. The socket then closes. |
| `The connection carried a message that is damaged or was not made by this version of Haylen.` | The socket carries a peer, and a message of the server names no channel. The socket then closes. |
| `The WebSocket connection to "<url>" failed.` | The browser build failed to connect. Browsers hide the cause from pages, and when the browser refuses the address itself, its own reason follows. |

On Android, the message of an app that lacks the permission `android.permission.INTERNET` ends with a sentence that names the permission and how to add it, as [Android permissions](system.md#android-permissions) describes.
