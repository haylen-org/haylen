# 🌐 Networking

This guide shows how an app talks to servers and to other devices. It covers HTTP requests, WebSockets, WebTransport, raw TCP and UDP sockets and servers that run inside the app, and it helps you pick the right one. It also explains what each platform allows, how timeouts and owners work, how to send large data and how errors reach your code. Read it before you add an online feature, such as a leaderboard or a chat. For a match of several players, read the [multiplayer guide](multiplayer.md).

## Your first request

This app asks a server for a small text, the version of the newest Haylen, and shows it. Make an app with `haylen app new my-news`, put this in its `source/main.lua` in the place of what is there and start it with `haylen app run my-news`:

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local http = require('http')
local scene = require('haylen.scene')

local News = {text = 'Asking...'}

function News:enter()
    haylen.spawn(function()
        local address = 'https://raw.githubusercontent.com/haylen-org/haylen/main/engine/VERSION'
        local response, problem = http.client.get(address, {timeoutSeconds = 10}):await()
        if not response then
            self.text = 'No answer: ' .. problem
        elseif not response.ok then
            self.text = 'The server answered with the status ' .. response.status .. '.'
        else
            self.text = 'The newest Haylen is ' .. response.body
        end
    end, {owner = self})
end

function News:ui()
    graphics2d.beginScreen()
    graphics2d.drawText(nil, self.text, 960, 540, {size = 40, anchor = {0.5, 0.5}})
end

scene.push(News)
```

The text changes from `Asking...` to the answer a moment later, and the app draws every frame in between. The line with `:await()` waits inside its task alone, so nothing else stops. Turn the network of your computer off and start the app again, and it shows why no answer came.

These words come back on this page:

- A **server** is a program that waits for others to connect, and a **client** is the one that connects. Here the app is the client.
- **HTTP** is the way in which browsers and apps ask: one request, one answer. The number `status` of the answer says how it went, such as `200` for success and `404` for an address that does not exist.
- A **WebSocket** is a connection that stays open, on which both sides send whenever they want.
- **TCP** and **UDP** carry the bytes below both. TCP delivers everything in order and waits for what was lost. UDP sends single packets, which are fast and may get lost.
- A **port** is a number that tells the programs of one machine apart, such as `7400` in `192.168.1.20:7400`.

An app that only asks a web service reads on with [how results arrive](#results-arrive-on-the-frame-thread), [HTTP requests](#http-requests) and [errors](#errors). An app with a live connection goes to [WebSockets](#websockets). A game that people play together starts better with the [multiplayer guide](multiplayer.md).

## Pick a tool

Haylen gives an app three modules for the network. The modules `http` and `socket` come from [Varn](https://github.com/varn-org/varn), the Lua runtime of the engine, and the module `haylen.net` comes from the engine.

| You want to | Use | Module |
| --- | --- | --- |
| Call a web API, send a score, read a news feed or download a file | `http.client.get`, `http.client.post` and `http.client.stream` | `http` of Varn |
| Keep a live connection where the server can send at any time, such as a chat or a match | `net.connectWebSocket` | [`haylen.net`](../lua-api/net.md) |
| Speak a protocol of your own over many streams and datagrams with a server of HTTP/3, also from the browser | `net.connectWebTransport` | [`haylen.net`](../lua-api/net.md#netconnectwebtransporturl-options) |
| Speak a protocol of your own over TCP or UDP, such as a game on the local network | `socket.tcp` and `socket.udp` | `socket` of Varn |
| Serve HTTP or WebSockets from the app itself, such as a tool on the local network or a test server | `http.createServer` and `http.createApp` | `http` of Varn |
| Play a session of players through one interface on any transport, or several players inside one app | `net.newLocalNetwork` and the methods of a peer | [`haylen.net`](../lua-api/net.md#netnewlocalnetworkoptions) |
| Run a fast match between native apps and a dedicated server, whose state may get lost while commands must arrive | `net.newUdpSession` and the methods of a peer | [`haylen.net`](../lua-api/net.md#netnewudpsessionoptions) |
| Connect players straight with each other, a page of a browser included | `net.newWebRtcSession` and the methods of a peer | [`haylen.net`](../lua-api/net.md#netnewwebrtcsessionoptions) |
| Pack messages into small binary data | `net.encodeMessagePack` and `net.decodeMessagePack` | [`haylen.net`](../lua-api/net.md#netencodemessagepackvalue) |
| Know whether the device is online | `haylen.networkState()` and the events `networkOnline` and `networkOffline` | [`haylen`](../lua-api/haylen.md#haylennetworkstate) |

Use HTTP when the app asks and the server answers. It works on every platform, and every server, proxy and content delivery network speaks it. Use a WebSocket when the server must send to the app without being asked, such as the moves of other players. Use WebTransport when several flows of data share one connection and a lost packet of one may not hold back the others, or when the browser must send data that may get lost. Use raw sockets only when you need a protocol of your own or UDP on native builds, because the browser has none.

The images, sounds and maps of the app itself never need these modules. The engine brings them to the device on its own, as the [loading guide](../content/loading.md#delivery) explains.

## Results arrive on the frame thread

App code never runs on another thread. Every result, event and failure of the network reaches Lua on the frame thread. It arrives during the poll of the event loop at the start of a frame, or with the events of the frame. So every callback may change scenes, sprites and the UI.

The functions of `http` and `socket` return promises. A promise is a value that settles later with a result or an error. A task waits for it with `:await()`, which returns the result, or `nil` and the error message. Start a task with `haylen.spawn(fn, {owner})`, which ends the task for good when its owner ends, such as the scene that started it. Use `async.spawn(fn)` for a task that belongs to nobody. A WebSocket reports through listeners instead, which `socket:on` adds.

```lua
local haylen = require('haylen')
local http = require('http')

local leaderboard = {}

function leaderboard:enter()
    -- The task ends with the scene, so it never touches a scene that is gone.
    haylen.spawn(function()
        local response, failure = http.client.get('https://api.example.com/scores', {timeoutSeconds = 10}):await()
        if not response then
            print('The scores did not load: ' .. failure)
            return
        end
        self.scores = response.json()
    end, {owner = self})
end

return leaderboard
```

The [Lua guide](../core/lua.md#asynchronous-code) explains tasks and promises in depth, and why a promise that fails while nothing waits for it stops the app.

## HTTP requests

The client of the `http` module sends a request and returns a promise of the response. The functions `http.client.get(url, options)` and `http.client.post(url, options)` cover most needs, and `http.client.request(options)` takes any method in its `method` option.

The response is a table:

| Field | Meaning |
| --- | --- |
| `status` | The HTTP status, such as `200` or `404`. |
| `ok` | `true` when the status is below `400`. |
| `headers` | The headers of the response, with lowercase names, such as `headers['content-type']`. |
| `body` | The body as a Lua string. |
| `json()` | A function that parses the body as JSON and returns it. |

A status such as `404` or `500` still resolves the promise, so check `ok`. The promise rejects when the request itself fails, such as when the host does not exist, the deadline passed or the body grew past `maxResponseBytes`.

```lua
local async = require('async')
local http = require('http')

async.spawn(function()
    -- The option "query" adds the values to the address, and "json" sends a table as JSON.
    local page = http.client.get('https://api.example.com/news', {query = {language = 'en', page = 2}}):await()
    if page and page.ok then
        print(#page.json().items .. ' news items.')
    end

    local saved, failure = http.client.post('https://api.example.com/scores', {json = {player = 'Ana', score = 4200}, headers = {['Authorization'] = 'Bearer token-of-the-player'}}):await()
    print(saved and saved.status or failure)
end)
```

These options of a request come up most often. The reference of Varn lists every option.

| Option | Default | Meaning |
| --- | --- | --- |
| `query` | none | A table of values that the client adds to the address, sorted and encoded. |
| `json` | none | A value that the client sends as JSON with the header `Content-Type: application/json`. |
| `body` | none | The body as a string, for any other format. |
| `headers` | none | A table of the headers to send. |
| `timeoutSeconds` | `60` | One deadline for the whole request, as [timeouts](#timeouts-cancellation-and-owners) describes. |
| `maxResponseBytes` | 64 MB | The largest body the client accepts. A larger one fails the request. |
| `redirect` | `'follow'` | What to do with a redirect: `'follow'`, `'manual'` or `'error'`. |

### Several requests at once

Start every request first and wait for all of them together with `async.all`. It returns the responses in the order of the requests, or `nil` and the first error. Waiting for each request in turn would leave the later ones unobserved while the task waits for the first.

```lua
local async = require('async')
local http = require('http')

async.spawn(function()
    local pages, failure = async.all({
        http.client.get('https://api.example.com/profile'),
        http.client.get('https://api.example.com/inventory'),
        http.client.get('https://api.example.com/friends'),
    }):await()
    if not pages then
        print('The account did not load: ' .. failure)
        return
    end
    print(pages[1].status, pages[2].status, pages[3].status)
end)
```

### Large downloads

A request keeps its whole body in memory, so a large file takes one of two other ways. Both hold no more than a bounded piece of the body in memory, whatever its size.

- The function `http.client.download(options)` writes the body to the file of `options.path` as it arrives. The body goes into a partial file next to it, `<path>.part`, which becomes the file only once the body is whole. A download that fails or is cancelled removes the partial file and leaves the file at `path` as it was. Its `onProgress(received, total)` reports how far it got, and it resolves to `{status, headers, path, size, resumed}`.
- The function `http.client.open(options)` resolves to the response once its head arrives, and `response:read()` resolves to each piece of the body in turn and to `nil` at its end. The pieces the app has not read yet hold the transfer back, so an app that reads slowly slows the download down instead of filling its memory. Use it to parse a body as it arrives, such as a long list of records.

Keep downloaded files under the folder of [`haylen.storage`](../lua-api/storage.md#storageroot). A large download raises `maxResponseBytes`, 64 MiB by default, and `timeoutSeconds`, which is one deadline for the whole download. The [reference of the `http` module of Varn](https://github.com/varn-org/varn/blob/main/docs/lua-api/http.md#downloading-to-a-file) lists every option. On the web the files of the page live in its memory, and `storage.flush()` copies them to IndexedDB, so a download there holds its file in the memory of the page.

```lua
local async = require('async')
local http = require('http')
local storage = require('haylen.storage')

async.spawn(function()
    local done, failure = http.client.download({
        url = 'https://cdn.example.com/levels/forest.bin',
        path = storage.root() .. '/downloads/forest.bin',
        timeoutSeconds = 600,
        maxResponseBytes = 1024 * 1024 * 1024,
        onProgress = function(received, total)
            print(string.format('%d of %s bytes', received, total or 'unknown'))
        end,
    }):await()
    if not done then
        print('The download failed: ' .. failure)
        return
    end
    print('Saved ' .. done.size .. ' bytes.')
end)
```

A download with `resume = true` keeps its partial file when it fails, together with the validator of the response, its `ETag` or its `Last-Modified` date. The next download of the same `path` with `resume = true` asks the server for the rest with the headers `Range` and `If-Range`. A server that still has the same file sends only the rest, and one whose file changed sends the whole new file. Use it for large files on networks that drop, where starting over would waste what already arrived.

```lua
local http = require('http')
local storage = require('haylen.storage')

-- Runs inside a task, such as one of `haylen.spawn`. Each try continues where the one before it stopped.
local function fetchPack()
    for _ = 1, 3 do
        local done = http.client.download({
            url = 'https://cdn.example.com/packs/music.pak',
            path = storage.root() .. '/packs/music.pak',
            resume = true,
            timeoutSeconds = 900,
            maxResponseBytes = 2 * 1024 * 1024 * 1024,
        }):await()
        if done then
            return done.path
        end
    end
end
```

The option `bodyFile` sends a file as the body of a request, read from the disk as it is sent, so a large upload never sits in memory either, except on the web, where the browser gathers the body before it sends it.

```lua
local http = require('http')
local storage = require('haylen.storage')

-- Runs inside a task, such as one of `haylen.spawn`.
local function uploadReplay()
    return http.client.request({
        url = 'https://game.example.com/replays',
        method = 'PUT',
        bodyFile = storage.root() .. '/replays/latest.bin',
        timeoutSeconds = 300,
    }):await()
end
```

### HTTP from C++

A C++ app sends its requests through `haylen::net::Http`, which runs on the event loop of the engine and the same HTTP stack of each platform as the client of Lua, with no thread for each request. Make one client from the job system of the engine and keep it while the app sends requests. Destroying it ends every request that it still runs, without calling their callbacks.

- The function `send(request, done, options)` answers with the whole response, whose body the client holds in memory up to `maxResponseBytes`.
- The function `stream(request, callbacks, options)` calls `onHead` first, then `onChunk` with each piece of the body as it arrives and `onProgress` after each piece, and `onComplete` once at the end, so a large body never sits in memory whole.

Every callback runs on the frame thread. Both functions answer with a [`core::Result`](../core/architecture.md#results-and-failures). A status such as `404` is a response, and a request that fails answers with an `Http::Failure`, whose code tells why: `invalid`, `unavailable`, `offline`, `interrupted`, `tls`, `timeout`, `cancelled`, `tooLarge`, `redirect` or `callback`. The `owner` of the options ends the request as it ends, and no callback runs for an owner that ended. A completion that throws becomes an error of the engine. The `Transfer` that both functions return cancels the request from any thread.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Http.hpp"

class Leaderboard final {
  public:
    explicit Leaderboard(haylen::core::Engine& engine) : http(engine.getJobs()) {}

    void load() {
        // clang-format off
        http.send({.url = "https://api.example.com/scores", .timeout = std::chrono::seconds(10)}, [this](haylen::net::Http::Result result) {
            if (!result.isOk()) {
                haylen::core::Log::warning("The scores did not load. {}", result.getFailure().message);
                return;
            }

            scores = std::move(result).getValue().body;
        }, {.owner = lifetime.getLifetime()});
        // clang-format on
    }

  private:
    haylen::core::LifetimeSource lifetime;
    haylen::net::Http http;
    std::string scores;
};
```

### Interceptors

The HTTP requests of an app pass through interceptors, which plugins add for what every request needs, such as signing requests in, answering them from a cache or writing them to a log. An interceptor runs on the frame thread in two steps. Its `prepare` changes the address and the headers of the request before it leaves, or answers the request with a response of its own, which skips the server and the interceptors after it. Its `complete` hears how the request ended, with the request as it left. The interceptors run in the order they were added, and each one leaves when its owner ends. These requests pass through them:

- The requests of plugins and of C++, which the service `haylen.net.Http` and `NetPlugin::getHttp` send.
- The files that assets name by the address of a server.
- The requests of scripts through the `http` module of Lua.
- The downloads of the protected content of the app, only for an interceptor whose `hearsContent` returns `true`. Any other one never sees the server of the content, so a sign-in of the app never travels there. An interceptor that takes them hears their status and headers and never their bytes, and one that answers a download itself changes nothing of what the app trusts, since every byte still passes the signature and the hashes of the release.

An interceptor hears the whole answer of a request whose caller takes the body at once, such as `http.client.request`, and the status and the headers alone of a body that streams. A header that it sets stays with the server that the request was for: a redirect to another origin drops it, whatever its name. A browser follows redirects by itself and drops only `Authorization` there, and it asks a server of another origin first whether it takes a header that the request did not have, as the rules of CORS say. A `haylen::net::Http` that a C++ app makes itself passes only through the interceptors that the app adds to it with `addInterceptor`.

An interceptor reads the address, the headers and the answer of what it passes, so a request with a secret sets `confidential`, a field of `Http::Request` and of the request of the service `haylen.net.Http`, such as one that fetches a content key or signs the player in. Interceptors hear neither that it left nor how it ended. The log names each interceptor as a plugin adds it, so whoever builds the app sees which plugins hear its requests.

A plugin of any language adds its interceptor by name to the registry `haylen.net.HttpInterceptors` of the [plugin contract](../reference/contract.md), and changes the request through the service `haylen.net.Http` while its `prepare` runs, with `setHeader`, `removeHeader`, `setUrl` and `answer`. A change outside `prepare` fails with `stale`, unless an interceptor holds the request. The same service sends requests of the plugin with `send`, which answers on the frame thread with the response or the failure. The `cancel` takes the handle that `send` returned, and the end of the `owner` of its options cancels the request without an answer, so no answer reaches a plugin that stopped.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorProvider.hpp"
#include "haylen/net/HttpInterceptorsClient.hpp"

namespace game_services_plugin {

class SignIn final : public haylen::net::HttpInterceptorProvider {
  public:
    explicit SignIn(haylen::net::HttpClient service) : http(service) {}

    void prepare(HaylenHandle request, const haylen::net::HttpClient::Request& info) override {
        if (info.url.starts_with("https://api.example.com/")) {
            http.setHeader(request, "Authorization", "Bearer " + token);
        }
    }

    void complete(const haylen::net::HttpClient::Request&, const haylen::net::HttpClient::Answer& answer) override {
        expired = answer.response.status == 401;
    }

    // The sign-in belongs to the server of the game, not to the one of its content.
    bool hearsContent() noexcept override {
        return false;
    }

    std::string token;
    bool expired = false;

  private:
    haylen::net::HttpClient http;
};

} // namespace game_services_plugin
```

The engine part adds it once it starts, with an owner whose end takes it out:

```cpp
const haylen::net::HttpInterceptorsClient interceptors = engine.getClient<haylen::net::HttpInterceptorsClient>();
const HaylenHandle added = interceptors.add("game-services.SignIn", signIn.getClient(), owner);
```

An interceptor that needs more time, such as a sign-in whose key expired, holds the request with `hold` while its `prepare` runs. The request then waits. The functions `setHeader`, `removeHeader`, `setUrl` and `answer` go on working on it until `releaseHold` lets it go to the interceptors after this one and to its server. A hold names the `reason` that it waits for and the `seconds` that it lasts at most. When they pass, the request ends with the failure `timeout`, whose sentence names the interceptor, the seconds and the reason, and it never leaves without what it waited for. The timeout of the request runs meanwhile and may end it earlier. A cancellation of the request ends its holds, the end of the `owner` of a hold releases it, and a later `releaseHold` fails with `stale`. A request that the plugin sends to renew the key sets `confidential`, or it would pass the same interceptor and wait for itself. When no key comes, the plugin answers the request with a response of its own, such as one with the status 401, and releases it.

This interceptor renews its key before the first request that finds it expired:

```cpp
#include <functional>
#include <string>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorProvider.hpp"

namespace game_services_plugin {

class Renewal final : public haylen::net::HttpInterceptorProvider {
  public:
    explicit Renewal(haylen::net::HttpClient service) : http(service) {}

    void prepare(HaylenHandle request, const haylen::net::HttpClient::Request&) override {
        if (!expired) {
            http.setHeader(request, "Authorization", "Bearer " + token);
            return;
        }

        const HaylenHandle hold = http.hold(request, {.seconds = 10.0, .reason = "a new key of the player"});
        // clang-format off
        std::function<void(const haylen::net::HttpClient::Answer&)> renewed = [this, request, hold](const haylen::net::HttpClient::Answer& answer) {
            expired = answer.response.status != 200;
            token.assign(reinterpret_cast<const char*>(answer.response.body.data()), answer.response.body.size());
            http.setHeader(request, "Authorization", "Bearer " + token);
            http.releaseHold(hold);
        };
        // clang-format on
        static_cast<void>(http.send({.method = "POST", .url = "https://api.example.com/key", .timeout = 8.0F, .maxResponseBytes = 4096, .confidential = true}, {}, haylen::core::ContractCallback::make(std::move(renewed))));
    }

    void complete(const haylen::net::HttpClient::Request&, const haylen::net::HttpClient::Answer& answer) override {
        expired = expired || answer.response.status == 401;
    }

    bool hearsContent() noexcept override {
        return false;
    }

  private:
    haylen::net::HttpClient http;
    std::string token;
    bool expired = true;
};

} // namespace game_services_plugin
```

The plugin file of a Lua plugin does the same with the client that it receives as it [wraps](../core/plugins.md#wrapping-a-service) `haylen.net.Http`: `local hold = http:hold(request, {seconds = 10, reason = 'a new key of the player'})` in the `prepare` of its interceptor, and `http:releaseHold(hold)` in the task that brought the key.

A C++ app adds a `haylen::net::Http::Interceptor` to a client of its own with `addInterceptor(interceptor, owner)`, whose `prepare(number, request)` changes the `Request` in place or returns a `Response`, and what it throws fails the request with the code `callback`. The timeout alone does not change there, since it runs from the moment that the request was sent. The function `Http::hold(number, options)` holds the request from inside `prepare` and returns a `Http::Hold`, whose `findRequest` gives the request to change, whose `answer` gives it a response and whose `release`, or its end, lets it go.

## WebSockets

A WebSocket is one connection that stays open, where the app and the server both send messages whenever they want. Open one with [`net.connectWebSocket(url, options)`](../lua-api/net.md#netconnectwebsocketurl-options), which takes a `ws://` address, or a `wss://` address for a connection encrypted with TLS, the encryption of HTTPS. The socket connects in the background and reports what happens through events: `connected`, `message`, `error`, `closed` and a few more that the [reference](../lua-api/net.md#socketonevent-listener-options) lists.

```lua
local json = require('json')
local net = require('haylen.net')

local lobby = {}

function lobby:load()
    -- The socket belongs to the scene, so it closes when the scene unloads.
    self.socket = net.connectWebSocket('wss://game.example.com/lobby', {owner = self})

    self.socket:on('connected', function()
        self.socket:send(json.encode({type = 'join', name = 'Ana'}))
    end, {owner = self})

    self.socket:on('message', function(data, binary)
        if not binary then
            local message = json.decode(data)
            print(message.type)
        end
    end, {owner = self})

    self.socket:on('closed', function(code, reason)
        print('The lobby closed with code ' .. code .. '. ' .. reason)
    end, {owner = self})
end

return lobby
```

A message that the app sends before the socket is open raises an error with the code `notOpen`, so send from the `connected` event on.

### How a socket lives

The engine delivers the events of every socket at the start of each frame, in the order they arrived, before the app updates. It keeps a socket alive until the socket closes, so an app may keep only its listeners and let the socket object go. The `closed` event is the last one: the socket then drops its listeners. When the app stops or restarts, the engine closes every open socket without a `closed` event.

On native builds every socket runs on the event loop of the engine, the same loop that runs timers, promises and HTTP, so its events reach the app on the frame thread and no socket keeps a thread of its own. The loop watches the socket only while it waits for the server or has bytes to write. Closing or releasing a socket never waits for the server, even while it still connects. This happens when the app restarts, when it quits or when it drops its last reference to the socket. The socket then reports nothing more, and a connection that still connects ends at once, also in the middle of the TLS handshake of a `wss://` address. The `connectTimeout` of an attempt covers the lookup of the host name, the connection, the TLS handshake and the upgrade request, which turns the HTTP connection into a WebSocket.

A native socket answers the pings of the server on its own, joins messages that the server sends in fragments and refuses messages larger than its `maxMessageSize`. It checks the certificate of a `wss://` server against the roots of the system. In the browser, a socket is a WebSocket of the page, as [the browser](#the-browser) describes.

### Reconnecting

Networks drop. Turn on the option `reconnect`, and the socket opens a new connection by itself after a drop or a failed attempt. It goes on until the app closes it. It waits a little longer before each new attempt, with some chance in the wait, so many players who lost the same server never retry at the same moment. The [reference](../lua-api/net.md#reconnection) lists the settings of the waits.

While it reconnects, the socket keeps its listeners. Each lost connection reports `disconnected`, each planned attempt reports `reconnecting`, and each connection that opens reports `connected` again. Messages cannot be sent while the socket is not open, so keep them in a queue and send them on the next `connected`.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/chat', {reconnect = {initialDelay = 1, maxDelay = 20}})
local outbox = {}

local function say(text)
    if socket.state == 'open' then
        socket:send(text)
    else
        outbox[#outbox + 1] = text
    end
end

socket:on('connected', function()
    for _, text in ipairs(outbox) do
        socket:send(text)
    end
    outbox = {}
end)

socket:on('reconnecting', function(attempt, delay)
    print(string.format('Attempt %d in %.1f seconds.', attempt, delay))
end)

say('Hello, everyone.')
```

### Heartbeats

A connection can die without a word, such as when a phone leaves its network. A ping is a small frame that the server answers with a pong, so a ping without an answer shows that the connection is dead and not just quiet. Send one with `socket:ping(payload)`, and listen to the `pong` event for the answer. Browsers give pages no way to send pings, so in the browser build an app that needs a heartbeat sends an ordinary message that its server answers. The [reference of `socket:ping`](../lua-api/net.md#socketpingpayload) shows a complete heartbeat.

### Binary messages and MessagePack

Text messages suit JSON. Binary messages suit compact data, such as the positions of a match. Send a Lua string of bytes with `socket:sendBinary(bytes)`, and a binary message arrives with `binary` set to `true`. Build the bytes with `string.pack`, or encode a whole table with MessagePack, a binary form of JSON values that is smaller and faster to read.

```lua
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match')

socket:on('connected', function()
    socket:sendBinary(net.encodeMessagePack({tick = 812, players = {{id = 1, x = 40.5, y = 12}}}))
end)

socket:on('message', function(data, binary)
    if binary then
        local state = net.decodeMessagePack(data)
        print('Tick ' .. state.tick)
    end
end)
```

A large message is checked off the frame thread with `net.decodeMessagePackAsync(bytes)`, which returns a promise. The timestamp of MessagePack, the extension of type `-1` that many servers write their times with, reads and writes as a [`MessagePackTimestamp`](../lua-api/net.md#messagepacktimestamp) everywhere. A server that sends other values of its own, such as IDs, gives them an extension type, and a codec of [`net.newMessagePack`](../lua-api/net.md#netnewmessagepackoptions) turns the bytes of each type into a value of the app and back, with extensions that belong to that codec alone, so each plugin and the app keep their own. An unsigned 64-bit ID above `math.maxinteger` is refused unless the decode reads it with `largeIntegers = 'signed'`.

In C++, `core::MessagePack` of `haylen/core/MessagePack.hpp` turns MessagePack into JSON values and back, and `core::MessagePackReader` and `core::MessagePackWriter` read and write a message value by value without a tree. The reader hands every extension with its type, so each decoder of C++ reads the types it knows, and it reads the timestamp of type `-1` as the `core::MessagePackTimestamp` of `haylen/core/MessagePackTimestamp.hpp`, whose seconds and nanoseconds `MessagePackWriter::writeTimestamp` writes in the shortest of its three forms.

```cpp
haylen::core::MessagePackWriter writer;
writer.writeMap(1);
writer.writeText("sent");
writer.writeTimestamp(haylen::core::MessagePackTimestamp(1700000000, 250000000));

haylen::core::MessagePackReader reader(writer.getBytes());
const std::uint32_t entries = reader.read().count;
const std::span<const std::byte> key = reader.read().bytes;
const haylen::core::MessagePackTimestamp sent = reader.read().timestamp;
```

The protocol of a game server often has binary messages of its own. A byte writer of [`haylen.collections`](../lua-api/collections.md#byte-writers-and-readers) builds one field by field, and a byte reader reads one without a string for each field, with integers of fixed and of variable length in either byte order. The benchmark of the [network architecture guide](architecture.md#performance-goals) measures how long Lua takes to decode the state of a match each way.

```lua
local collections = require('haylen.collections')
local net = require('haylen.net')

local socket = net.connectWebSocket('wss://game.example.com/match')
local writer = collections.newByteWriter()

socket:on('message', function(data, binary)
    if not binary then
        return
    end

    local reader = collections.newByteReader(data)
    local tick = reader:readVarint()
    writer:clear()
    writer:writeVarint(tick)
    socket:sendBinary(writer:toString())
end)
```

### Events of the event bus

Every socket also publishes `webSocketConnected`, `webSocketDisconnected` and `webSocketReconnecting` on [`haylen.events`](../lua-api/events.md#engine-events), so one listener can follow every connection of the app, such as a status icon in the corner of the screen. Plugins of every language hear the same events through the service `haylen.net.Sockets` of the plugin contract, which also [opens sockets](#sockets-of-plugins) for them and which the [contract reference](../reference/contract.md#haylennetsockets) lists with the fields of the events and with `getOpenSocketCount`, the count of the sockets that have not closed yet. In C++ they are the types `SocketsClient::WebSocketConnected`, `WebSocketDisconnected` and `WebSocketReconnecting` of `haylen/net/SocketsClient.hpp`.

## WebTransport

A WebTransport session is one connection to a server of HTTP/3 that carries many streams and datagrams at once. A WebSocket delivers everything in one order, so a lost packet holds back every message after it. Each stream of WebTransport has an order of its own, so a packet that one stream lost holds back that stream alone, and a datagram arrives whole on its own or never. The function `net.connectWebTransport` opens a session of any protocol, such as the one of a server of your own.

```lua
local net = require('haylen.net')

local transport = net.connectWebTransport('https://play.example.com/room')

-- The stream of the commands keeps their order, with the length of each one in front of it.
local commands
transport:on('connected', function()
    commands = transport:openStream()
    commands:write(string.pack('>s4', 'join'))
end)

-- The server opens a stream for each asset that it sends, so a slow one never holds back the others.
transport:on('stream', function(stream)
    local pieces = {}
    stream:on('data', function(bytes)
        pieces[#pieces + 1] = bytes
    end)
    stream:on('finished', function()
        print('Received ' .. #table.concat(pieces) .. ' bytes.')
    end)
end)

-- The positions that arrive late are worth nothing, so they travel in datagrams.
transport:on('datagram', function(bytes)
    local x, y = string.unpack('<ff', bytes)
end)

transport:on('closed', function(code, reason)
    print('The session ended with the code ' .. code .. '. ' .. reason)
end)
```

A stream carries bytes and no messages, so a piece that arrives may hold half a message or two of them. Put the length of each message in front of it, or give each message its own stream and read it whole at the event `finished`. Either side ends its writing with `finish`, or gives a stream up with `reset` and an application error code, which the other side hears.

C++ opens the same session through `NetPlugin::connectWebTransport`, whose signals fire at the start of each frame. The app that lets go of its last reference keeps its listeners, since the plugin holds the session until it closes.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/WebTransport.hpp"
#include "haylen/net/WebTransportStream.hpp"

const std::shared_ptr<haylen::net::WebTransport> transport = engine.getService<haylen::net::NetPlugin>().connectWebTransport("https://play.example.com/room", {.headers = {{.name = "authorization", .value = "Bearer 7f3a"}}});
transport->streamOpened.connect([](const std::shared_ptr<haylen::net::WebTransportStream>& stream) {
    stream->received.connect([](std::span<const std::byte> bytes) {
        haylen::core::Log::info("Received {} bytes.", bytes.size());
    });
});
```

The players of a match use [`net.newWebTransportSession`](architecture.md#webtransport) instead, which carries their messages over a session of the same kind.

## TCP and UDP sockets

The `socket` module of Varn opens raw connections. TCP carries a stream of bytes in order, and UDP carries separate messages called datagrams, which may arrive late, twice or never. Every operation returns a promise. The browser has no raw sockets, so this module does not exist there.

### A TCP client and server

A listener waits for connections on a port. Its `accept` resolves to a socket for each client. Both sides then `send` and `receive` bytes. A `receive` resolves to an empty string once the other side closed its end of the stream.

```lua
local async = require('async')
local socket = require('socket')

async.spawn(function()
    -- Port 0 asks the system for a free port, which the listener reports.
    local listener = socket.tcp.listen('127.0.0.1', 0):await()
    async.spawn(function()
        local client = listener:accept():await()
        local request = client:receive():await()
        client:send('Echo: ' .. request):await()
        client:close():await()
    end)

    local connection, failure = socket.tcp.connect('127.0.0.1', listener.port, {timeoutMs = 2000}):await()
    if not connection then
        print(failure)
        return
    end
    connection:send('Hello.'):await()
    print(connection:receive():await())
    connection:close():await()
    listener:close():await()
end)
```

The function `socket.tls.connect(host, port, options)` opens a TCP connection encrypted with TLS, with the same methods. Its `timeoutMs` covers the connection and the TLS handshake together.

### TCP from C++

A C++ app opens a TCP connection through `haylen::net::Socket`, which runs on the event loop of the engine with no thread of its own, as a WebSocket does. Open it with `connectSocket(host, port, options)` of the network plugin, which keeps the socket alive until it closes, delivers its events at the start of each frame and ends it when the app stops. The option `security` picks how the connection travels: `Socket::Security::Plain` by default, `Tls`, which encrypts the connection and checks the certificate of the server against the roots of the system and its name against the host, and `TlsUnverified`, which encrypts without that check and serves only a test against a server of its own. The `connectTimeout` covers the lookup of the host name, the connection and the TLS handshake together.

The signals of the socket fire on the frame thread: `opened`, then `received` with each piece of bytes as it arrives, `ended` when the server ends its side of the stream, `failed` with a sentence that names the address, and `closed` once at the end, after which the socket drops its listeners. The function `send(bytes)` queues bytes, which `getBufferedAmount()` counts until the connection writes them. The function `shutdownSend()` ends the side of the app once its bytes are written, while the socket goes on receiving, and the socket closes once both sides ended. The function `close()` ends the connection at once. In the browser build, which has no TCP, every socket fails with a sentence that says so. A platform whose apps open no connection of their own, such as a console, provides the service `haylen.platform.Sockets`, which every socket connects through instead, as [the services of a port](../platform/ports.md) list.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/net/NetPlugin.hpp"

class ScoreFeed final {
  public:
    explicit ScoreFeed(haylen::core::Engine& engine) {
        haylen::net::NetPlugin& net = engine.getService<haylen::net::NetPlugin>();
        socket = net.connectSocket("scores.example.com", 7000, {.security = haylen::net::Socket::Security::Tls, .noDelay = true});

        socket->opened.connect([this] { socket->send(kHello); });
        // clang-format off
        socket->received.connect([this](std::span<const std::uint8_t> bytes) {
            pending.insert(pending.end(), bytes.begin(), bytes.end());
        });
        // clang-format on
        socket->failed.connect([](const haylen::net::Failure& failure) { haylen::core::Log::warning("{}", failure.message); });
    }

  private:
    static constexpr std::array<std::uint8_t, 2> kHello{0x01, 0x00};

    std::shared_ptr<haylen::net::Socket> socket;
    std::vector<std::uint8_t> pending;
};
```

### UDP

A UDP socket binds a port and then sends and receives datagrams. A game that sends the state of each frame sends many datagrams at once with `udp:sendMany(list)`. It reads every datagram that waits with `udp:recvMany(maxDatagrams)`. That is one call each way instead of one await per datagram.

```lua
local async = require('async')
local socket = require('socket')

async.spawn(function()
    local server = socket.udp.bind('127.0.0.1', 0):await()
    local client = socket.udp.bind('127.0.0.1', 0):await()

    local burst = {}
    for index = 1, 10 do
        burst[index] = {host = '127.0.0.1', port = server.port, data = string.pack('<I4', index)}
    end
    client:sendMany(burst):await()

    local datagrams = server:recvMany(64):await()
    print(#datagrams .. ' datagrams, the first from port ' .. datagrams[1].port)

    client:close():await()
    server:close():await()
end)
```

### UDP from C++

A C++ app sends and receives datagrams through `haylen::net::UdpSocket`, which runs on the event loop of the engine as a TCP socket does. Open it with `openUdpSocket(options)` of the network plugin, which keeps the socket alive until it closes, delivers its events at the start of each frame and ends it when the app stops. The option `host` is the address to bind, `"0.0.0.0"` by default for every network of the machine, and `port` is the port, `0` by default so the system picks a free one, which `getPort()` reads once the socket opens. The option `broadcast` lets the socket send to the broadcast address of a network.

The signals of the socket fire on the frame thread: `opened`, then `received` with the bytes of each datagram and the address and the port of its sender, `failed` with a sentence that names the address of the socket, and `closed` once at the end, after which the socket drops its listeners. The function `send(host, port, bytes)` sends one datagram of at most `UdpSocket::kMaxDatagramSize` bytes to a host by address or by name, and `getBufferedAmount()` counts its bytes until the socket sent them. A send that fails reports `failed` and leaves the socket open, since UDP promises no delivery, while a socket that cannot bind or receive reports `failed` and closes. The function `close()` ends the socket once the datagrams sent before it left, so the last packet of a protocol still goes when the app lets go of the socket right after. In the browser build, which has no UDP, every socket fails with a sentence that says so.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/UdpSocket.hpp"

class LanBeacon final {
  public:
    explicit LanBeacon(haylen::core::Engine& engine) {
        haylen::net::NetPlugin& net = engine.getService<haylen::net::NetPlugin>();
        socket = net.openUdpSocket({.port = kPort, .broadcast = true});

        socket->opened.connect([this] { socket->send("255.255.255.255", kPort, kHello); });
        // clang-format off
        socket->received.connect([](std::span<const std::uint8_t> bytes, std::string_view host, int port) {
            haylen::core::Log::info("{} bytes from {}:{}.", bytes.size(), host, port);
        });
        // clang-format on
        socket->failed.connect([](const haylen::net::Failure& failure) { haylen::core::Log::warning("{}", failure.message); });
    }

  private:
    static constexpr int kPort = 47800;
    static constexpr std::array<std::uint8_t, 2> kHello{0x01, 0x00};

    std::shared_ptr<haylen::net::UdpSocket> socket;
};
```

### Ports and host names

A listener, a server or a UDP socket binds its port alone. A second one on a busy port fails with a message such as `The address 127.0.0.1:41000 is already in use.` instead of sharing the port. Port `0` asks the system for a free port, which the listener reports in `listener.port`, the server in `server.port` and a UDP socket in `udp.port`. So an app that serves something for itself, such as the servers of the test project, never collides with another program.

Host names resolve on the I/O pool, a set of worker threads for slow input and output. A connect, a listen, a bind or a datagram never waits for the resolver on the frame thread. The function `socket.resolve(host)` lists the addresses of a name.

## Sockets of plugins

A plugin of any language opens connections through the service `haylen.net.Sockets` of the [plugin contract](../reference/contract.md#haylennetsockets), such as a chat or the client of a service, so it brings no network library of its own. The sockets are those of the engine, with the same options, limits and sentences on every platform.

| Function | Connection | Where it runs |
| --- | --- | --- |
| `connectWebSocket` | A [WebSocket](#websockets), with the encryption of `wss://`, pings and [reconnection](#reconnecting). | Every platform. |
| `connectSocket` | A [TCP connection](#tcp-from-c), plain or with TLS. | Every platform but the page of a browser. |
| `openUdpSocket` | A [UDP socket](#udp-from-c), which sends and receives datagrams. | Every platform but the page of a browser. |

Each function takes a struct of options, whose fields of `0` or empty take the defaults of the engine, and a callback, and answers an object. What the plugin asks wrongly, such as an address that is no address, fails at once with `invalid`. Everything else is news of the connection, which reaches the callback on the frame thread at the start of a frame:

- `opened` comes once the connection carries bytes. A `send` before it fails with the code `notOpen`.
- `received` brings a whole message of a WebSocket, a whole datagram with its sender, or the bytes that TCP had, which cut the messages of a protocol anywhere.
- `failed` brings the `code` and the `message` of the failure. In a page, a TCP connection and a UDP socket fail this way, with a sentence that says that browsers open none.
- `closed` comes last. A WebSocket that reconnects reports `disconnected` and `reconnecting` before, and `opened` again.

The plugin lets the object go once with `release`, which ends the connection and reports nothing more, also from inside the callback. The engine releases the callback with it, once a call that runs returned. The connections that a plugin still holds end when the app stops.

A socket asks the person for nothing. Addresses of the local network need a [permission](#permission-to-reach-the-local-network) on some platforms, and the plugin that owns it asks for it before the connection opens, while the failure of a blocked connection says what is missing.

This plugin of C sends a line to a server and reads what comes back. Its definition requires `HAYLEN_NET_SOCKETS_SERVICE` into `sockets`, and `scoresRead` is the function of the plugin that puts the pieces of its protocol together:

```c
#include <string.h>

#include "haylen/contract/c/HaylenNet.h"

typedef struct Scores {
    HaylenObject sockets;
    HaylenObject socket;
} Scores;

static HaylenResult scoresHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    Scores* scores = (Scores*)user;
    const HaylenNetSocketEvent* event = (const HaylenNetSocketEvent*)arguments;
    const HaylenNetSocketTable* socket = (const HaylenNetSocketTable*)scores->socket.table;
    static const char hello[] = "HELLO\n";
    const HaylenBytes line = {hello, sizeof hello - 1};
    switch (event->kind) {
    case HAYLEN_NET_SOCKET_EVENT_KIND_OPENED:
        return socket->send(scores->socket.self, line, error);
    case HAYLEN_NET_SOCKET_EVENT_KIND_RECEIVED:
        return scoresRead(scores, event->data);
    default:
        return HAYLEN_RESULT_OK;
    }
}

static HaylenResult scoresConnect(Scores* scores, HaylenError* error) {
    const HaylenNetSocketsTable* sockets = (const HaylenNetSocketsTable*)scores->sockets.table;
    const HaylenString host = {"scores.example.com", 18};
    const HaylenCallback events = {.invoke = scoresHear, .user = scores, .release = NULL};
    HaylenNetSocketsSocketOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_NET_SOCKETS_SOCKET_OPTIONS_TYPE;
    options.security = HAYLEN_NET_SOCKET_SECURITY_TLS;
    return sockets->connectSocket(scores->sockets.self, host, 7000, &options, events, &scores->socket, error);
}

static void scoresLeave(Scores* scores) {
    ((const HaylenNetSocketTable*)scores->socket.table)->release(scores->socket.self);
}
```

The tests `SocketsServiceTest` pass bytes over TCP from a plugin of C to a server of one machine, and messages and datagrams through the C++ client.

## Servers inside the app

The `http` module also runs servers. The function `http.createServer(handler)` calls one function for every request, and `http.createApp()` adds routes, middleware and WebSocket routes with `app:ws(path, handlers)`. Their `listen` returns the running server. A server suits a tool on the local network, a companion app or a test that must run without the internet. The browser cannot accept connections, so it has no servers.

```lua
local http = require('http')
local net = require('haylen.net')

local app = http.createApp()

app:get('/hello', function(ctx)
    ctx:json({message = 'Hello, ' .. (ctx.query.name or 'player') .. '.'})
end)

app:ws('/echo', {
    message = function(conn, data, binary)
        conn:send(data, {binary = binary})
    end,
})

local server = app:listen({host = '127.0.0.1', port = 0})
local echo = net.connectWebSocket(string.format('ws://127.0.0.1:%d/echo', server.port))
echo:on('connected', function()
    echo:send('Ping.')
end)
echo:on('message', function(data)
    print(data)
    server:close()
end)
```

A handler or a route runs as a task, so it may `:await()`. A handler that fails answers its request with status `500`, and a WebSocket connection whose callback fails stays open.

## What each platform offers

| Capability | Desktops | iOS, iPadOS, tvOS, visionOS and Mac Catalyst | Android | Web |
| --- | --- | --- | --- | --- |
| WebSocket client, `haylen.net` | Yes | Yes | Yes | Yes, as a WebSocket of the page |
| WebTransport client, `haylen.net` | Yes, through the QUIC of the engine | Yes, through the QUIC of the engine | Yes, through the QUIC of the engine | Yes, through the `WebTransport` of the page, in a browser that has it |
| WebRTC between players, `haylen.net` | Yes, through the plugin `haylen.net.webrtc` | Yes, through the plugin `haylen.net.webrtc` | Yes, through the plugin `haylen.net.webrtc` | Yes, through the `RTCPeerConnection` of the page |
| HTTP client, `http.client` | Yes | Yes, through `NSURLSession` | Yes, through `HttpURLConnection` | Yes, through `fetch` of the page |
| HTTP and WebSocket server, `http.createServer` and `http.createApp` | Yes | Yes | Yes | No |
| TCP and UDP, `socket` | Yes | Yes | Yes | No |

The test project checks each row. The tests `NET-001` to `NET-006` run against public services. The tests `NET-008` to `NET-010` and `VRN-004` to `VRN-007` run against servers inside the app, so they need no internet, `NET-012` runs raw WebTransport against a server inside the app, and `NET-015` connects two players inside the app over WebRTC.

### Which servers a connection trusts

A `wss://` address, a WebTransport session and a request over HTTPS check the certificate of their server before a byte of the app leaves. The connection opens only while the certificate is valid, names the host of the address and comes from an authority that the system trusts. Each platform holds that list itself, so an app ships none and follows the updates of the system.

| Platform | What a connection trusts |
| --- | --- |
| Android | The authorities of the system, without the ones that the person turned off in the settings. An authority that the person added does not count, as for every Android app that does not ask for it. |
| iOS, iPadOS, tvOS, visionOS, macOS and Mac Catalyst | What the system answers for the certificate. An authority that the person or a company installed and trusted in full counts too. The system also refuses a certificate that breaks its own rules, such as one that is valid for too long, even from such an authority. |
| Linux | The bundle of authorities of the distribution, such as `/etc/ssl/certs/ca-certificates.crt`. |
| Web | What the browser trusts. |
| Windows | The root certificates in the store of the system. |

On Android and Apple platforms a worker of the engine finds the answer for sockets and sessions, so a connection holds up no frame.

An app may bring authorities of its own for its sockets, such as the one of a company or of a test. The environment variable `SSL_CERT_FILE` names a file or a folder of PEM certificates on every platform but Windows and the web, and on Apple platforms a file `cacert.pem` among the resources of the app does the same. The connections then trust those certificates alone and skip the ones of the system, and with them the rules that Apple adds. The HTTP client of iOS, iPadOS, tvOS, visionOS, Mac Catalyst and Android is the one of the system and reads neither. A WebTransport session with `serverCertificateHashes` trusts exactly the certificates that it names, on every platform.

### The browser

A web page lives inside the rules of the browser. They keep a page from acting as a server and from talking to any machine it likes.

- A page cannot accept connections. So the browser build has no HTTP server, no WebSocket server and no listener.
- Browsers open no raw TCP or UDP sockets. So the browser build has no `socket` module.
- A socket of `haylen.net` is a WebSocket of the page, which the web platform provides to the engine as the service `haylen.platform.WebSockets` of the [plugin contract](../reference/contract.md). A page served over HTTPS reaches only `wss://` addresses. The browser limits the size of messages instead of `maxMessageSize`, and the close codes come from the browser.
- A page cannot send pings and never sees pongs. So `socket:ping` raises `The WebSockets of this platform cannot send ping frames.`, and the event `pong` never comes. Every other event comes as on native builds, on the next frame of the app.
- Browsers hide the cause of a failed connection from pages on purpose. A failed connection reports `The WebSocket connection to "<url>" failed. A browser hides the reason from the app, and its console may show it.` When the browser refuses to open the address at all, its own reason follows.
- A session of `net.connectWebTransport` is a `WebTransport` of the page, and not every browser lets a page add headers to it, so the option `headers` raises an error on the web. Carry an authorization in the address or in the first bytes of a stream, which works on every platform.
- The option `connectTimeout`, the reconnection, the owners and `socket.bufferedAmount` work as on native builds.
- Requests of `http.client` follow the rules of `fetch`, the request function of the browser. CORS is the set of rules by which a server lets pages of other sites read its answers. A server on another origin answers only when it allows the origin of the page through CORS. A page served over HTTPS requests only `https://` addresses.
- The browser follows redirects itself, so `redirect` must be `'follow'`. A response shows only the headers that the CORS rules expose to the page.
- The function `http.client.stream` reads the body as it arrives, with the head first, and `maxResponseBytes` stops a body at the piece that passes the limit, as on native builds.

### Android

The Android template declares the permissions `INTERNET` and `ACCESS_NETWORK_STATE`. Every connection needs the first, and the network events need the second. The HTTP client of Varn runs on `HttpURLConnection` there. So Android refuses plain `http://` addresses unless the network security configuration of the app allows cleartext traffic. The `haylen.net` sockets and the `socket` module open their own connections, so they speak plain TCP and `ws://` as on desktops. The emulator reaches the machine that runs it at `10.0.2.2`.

The addresses of the local network need a permission besides, as [Permission to reach the local network](#permission-to-reach-the-local-network) describes.

### Apple platforms

On iOS, iPadOS, tvOS, visionOS and Mac Catalyst the HTTP client of Varn runs on `NSURLSession`. So App Transport Security, set in the `Info.plist`, decides which plain `http://` addresses an app may load. On macOS the client opens its connections itself, so App Transport Security does not apply to it.

### Permission to reach the local network

A local network is the network of the Wi-Fi or the cable that a device is on, such as the one of a home, and its addresses are those that no router stands before, such as `192.168.1.20`, with every multicast and broadcast address. Android and Apple platforms let an app reach these addresses only once the person allows it, for every kind of connection alike: the HTTP client, WebSockets, WebTransport, TCP and UDP, and so the sessions of [`net.newUdpSession`](../lua-api/net.md#netnewudpsessionoptions). The internet needs no permission, and neither do the addresses of the device itself, such as `127.0.0.1` or the ones that `adb reverse` forwards, so the development server of `haylen app run` reaches an app without it.

| Platform | Who asks | What the app declares | What needs it |
| --- | --- | --- | --- |
| Android 17 and later, for an app that targets API level 37 or later | A plugin of the app, at run time. | `android.permission.ACCESS_LOCAL_NETWORK` in the manifest. | Every connection and datagram to and from the local network. |
| iOS, iPadOS and visionOS, and macOS 15 and later, also for Mac Catalyst | The system, the first time that the app sends something there. | `NSLocalNetworkUsageDescription` in the `Info.plist`, the sentence that the system shows. | Connections that the app opens and datagrams that it sends, so a server of a UDP session needs it to answer its players. A TCP server that only accepts connections does not. |
| tvOS, Windows, Linux and the Apple simulators | Nobody. | Nothing. | Nothing. |

An app that targets API level 36 or lower with `platforms.android.targetSdkVersion` reaches the local network without the permission and must not declare it.

The engine declares and asks for none of this, since most apps never reach the local network. An app that plays with the devices around it takes a plugin that declares both and asks the person on Android, or declares them itself in its `haylen.json`. An app that declares the permission of Android itself still needs a plugin that asks the person, since a declared permission is not a granted one:

```json
{
    "platforms": {
        "android": {"manifest": {"permissions": ["android.permission.ACCESS_LOCAL_NETWORK"]}},
        "ios": {"infoPlist": {"NSLocalNetworkUsageDescription": "Haylen Arena finds the matches of the players near you."}},
        "macos": {"infoPlist": {"NSLocalNetworkUsageDescription": "Haylen Arena finds the matches of the players near you."}}
    }
}
```

On iPhones and iPads two more cases need a declaration of their own: `NSBonjourServices` in the `Info.plist` lists the services that a plugin looks for or announces with Bonjour, and the entitlement `com.apple.developer.networking.multicast`, which Apple grants on request, lets the app send and receive multicasts and broadcasts. An App Clip never reaches the local network, and an app in the background never makes the system ask.

What an app sees while the system refuses depends on the platform:

- **Android** drops the packets of a connection instead of refusing it, and tells the engine why. A socket of `haylen.net` and a connect of the `socket` module fail at once with a sentence that names the permission. A request of the HTTP client fails at its deadline, and the message of every request that fails by its deadline or by an error of the network ends with a sentence that says that the app does not hold the permission, while it does not hold it. The deadline stays because the client sends its requests through the HTTP stack of the platform, which hands out no socket, and Android tells [why it blocked a connection](https://developer.android.com/privacy-and-security/local-network-permission) only for a socket. A UDP session reports `failed` with that sentence for the datagrams that Android refuses.
- **Apple platforms** may refuse the first connection or datagram at once, while the person still reads the question. The failure carries the reason of the system alone, such as that there is no route to the host, and never says that the person refused the local network. Apple offers [no API that tells it](https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy#Check-for-local-network-access) for the sockets that the engine opens: the system reports a refusal only to a connection or a Bonjour search of its Network framework. A device that is off or out of reach fails with the same reason, so an app names both causes. A missing `NSLocalNetworkUsageDescription` appears in no failure either.

A client of a UDP session sends its first packet again until `timeout` runs out, so it joins by itself when the person answers in time. A WebSocket with `reconnect` tries again too, and any other connection is opened again by the app. An app gives the person a longer `timeout` for the first match, tells why it is about to ask and offers to try again:

```lua
local net = require('haylen.net')

local Lobby = {}

-- Opens the session with the host of a match on the same Wi-Fi. The first match waits longer, since the system may ask the person first.
function Lobby.join(address, first)
    Lobby.session = net.newUdpSession({host = address, port = 7400, timeout = first and 30 or 10})
    Lobby.peer = Lobby.session:addPeer()
end

-- Shows why the match is out of reach, with the settings where the person allows the local network.
function Lobby.update()
    for _, notice in ipairs(Lobby.session:receive()) do
        if notice.code == 'timeout' then
            Lobby.message = 'No match answered. Check that this app may use the local network in the settings of the device.'
        elseif notice.kind == 'failed' then
            print(notice.message)
        end
    end
end

return Lobby
```

## Timeouts, cancellation and owners

Every kind of connection has its own way to stop waiting.

- A socket of `haylen.net` fails an attempt that has not opened after `connectTimeout` seconds, `10` by default. The opening of the connection, the TLS handshake and the upgrade request share that time. With the option `reconnect` the socket then tries again on its own. A socket with an `owner` closes with code `1000` when the owner ends, such as the scene that opened it.
- A request of `http.client` ends at its `timeoutSeconds` deadline, which counts from the connection to the last byte of the body, as the [Lua guide](../core/lua.md#asynchronous-code) details.
- A controller of `http.client.controller()` cancels every request of `http.client` that names it in its option `controller`, at once, when the app calls `controller:cancel()`. A controller in a to-be-closed variable, `local scope <close> = http.client.controller()`, cancels them when its scope ends. A task of `haylen.spawn` that stops because its owner ended closes its variables, so a request made with such a controller ends with the scene that started it, and a download removes its partial file.
- The function `async.timeout(promise, ms)` stops waiting for any promise at a deadline of the app, and a task of `haylen.spawn` stops for good when its owner ends and never resumes. Neither of them cancels a request by itself: without a controller, the request runs to its end, and nobody receives its answer.
- The option `timeoutMs` of `socket.tcp.connect(host, port, {timeoutMs = 1000})` fails a connection that takes longer, the lookup of its host name included.
- A `receive` of the `socket` module has no timeout of its own. A task waits for it with `async.timeout` and closes the socket when the peer stays silent, which rejects the pending `receive` with `The socket was closed.` and the code `cancelled`. A connection that the other side ended fails with the code `closed` instead.
- A server that `listen` returned closes with `server:close()`. With `server:close({graceful = true})` it first lets the requests in flight finish. Either way its port is free again at once.
- A listener of the `socket` module closes with `listener:close()`, which rejects a pending `accept` with `The listener was closed.` and the code `cancelled`.

```lua
local haylen = require('haylen')
local http = require('http')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

local shop = {}

function shop:enter()
    -- The download belongs to the scene: leaving it closes the controller, which cancels the download.
    haylen.spawn(function()
        local scope <close> = http.client.controller()
        local done = http.client.download({
            url = 'https://cdn.example.com/shop/catalog.bin',
            path = storage.root() .. '/shop/catalog.bin',
            controller = scope,
        }):await()
        if done then
            print('The catalog is ready.')
        end
    end, {owner = self})
end
```

```lua
local async = require('async')
local socket = require('socket')

async.spawn(function()
    local peer, failure = socket.tcp.connect('192.168.1.20', 7000, {timeoutMs = 3000}):await()
    if not peer then
        print(failure)
        return
    end
    -- Gives up after 5 seconds of silence and closes the socket.
    local data = async.timeout(peer:receive(), 5000):await()
    if not data then
        peer:close():await()
        return
    end
    print(#data .. ' bytes.')
end)
```

## Large data and backpressure

Backpressure means that a sender slows down to the speed of the receiver, so data never piles up in memory. Each kind of connection gives the app a way to do it.

- A socket of `haylen.net` queues what the app sends, and `socket.bufferedAmount` counts the bytes that still wait. An app that sends faster than the network takes waits until that number falls, as the [reference](../lua-api/net.md#socketbufferedamount) shows.
- A WebTransport session queues what the app writes on its streams, and `transport.bufferedAmount` counts the bytes that still wait, while a datagram that finds no room is lost.
- On native builds, a socket of `haylen.net` keeps reading while it waits for room to write. So two sides that both send large messages never block each other, and messages up to `maxMessageSize`, 16 MiB by default, arrive whole.
- An awaited `send` of the `socket` module waits until the data left for the peer. So a task that awaits its sends never queues more than the peer takes. Sends that nobody awaits queue up to `maxQueuedBytes`, 64 MiB by default, and a send past that rejects at once.
- Requests of `http.client` hold their bodies in memory, up to `maxResponseBytes` for a response. The function `http.client.download` writes a response to a file as it arrives, `http.client.open` hands it to the app one piece per `response:read()` and holds the transfer back while the app does not read, and `http.client.stream` hands each piece to a callback, as [large downloads](#large-downloads) shows. The option `bodyFile` sends a file as the body of a request without reading it into memory.
- A handler of a server inside the app streams a body with `ctx:write(data)`. Its promise settles once the data left for the client, so a handler that awaits its writes never holds more than the client takes.
- A WebSocket route of `app:ws` sends with `conn:send(data, {binary = true})`. Its promise resolves to `true` once the message left and to `false` when the connection closed first, and `conn.bufferedAmount` counts what waits.

## Throughput within a frame

The engine polls the event loop of Varn once per frame, with a budget of a quarter of the frame time, between 1 and 8 milliseconds, as the [architecture guide](../core/architecture.md#the-frame) describes. The loop runs in passes while they make progress and the budget lasts. Each pass serves every socket of `haylen.net` and of the `socket` module and every connection of the servers of the `http` module until it would block. So a task that reads again after a receive reads in the same frame. A request to a server inside the app gets its answer within one frame, and a burst of datagrams or connections is served at once.

The events of a socket of `haylen.net` reach Lua together, right after the poll that read them, at the start of the frame.

## The network state

The function `haylen.networkState()` returns `'online'`, `'offline'` or `'unknown'`, and the events `networkOnline` and `networkOffline` report each change. Use them to show an offline badge, or to wait for the network before a retry. The state is `'unknown'` until the platform reports the network, usually by the first frame, and it stays so on the headless platform, which never does. The [reference](../lua-api/haylen.md#haylennetworkstate) lists the other cases and the permission of Android.

```lua
local events = require('haylen.events')
local haylen = require('haylen')

local badge = {visible = haylen.networkState() == 'offline'}

events.on('networkOffline', function()
    badge.visible = true
end, {owner = badge})

events.on('networkOnline', function()
    badge.visible = false
end, {owner = badge})
```

## Errors

A failure always names the address and the cause.

- A socket of `haylen.net` reports a failed connection in its `error` event with a table of its `code`, such as `timeout`, and its `message`, such as `The WebSocket connection to "ws://127.0.0.1:1/" failed. The server refused the connection.` or `The WebSocket connection to "<url>" did not open within <seconds> seconds.`. On Android, the message of an app without the permission `INTERNET` ends with what to add. The [reference](../lua-api/net.md#errors) lists every code and message.
- A function of `haylen.net` that fails raises the same table, so `pcall` hands the app a `code` to compare, such as `notOpen` for a message sent before the socket opened, and `tostring` reads the table as its message.
- The modules of Varn reject their promises with messages that name the address and the cause, such as `The connection to 127.0.0.1:1 was refused.`, and with a failure whose `code` an app compares, such as `offline`, `timeout` or `closed`, the third value of `await`. The [reference of the `async` module of Varn](https://github.com/varn-org/varn/blob/main/docs/lua-api/async.md#failure-codes) lists every code.
- An error raised in a listener, a callback or a task stops the app with the error screen and the stack of the code that failed. The same holds for a handler or a route of a server of the `http` module, a callback of a WebSocket route and a callback of `http.client.stream`. The [Lua guide](../core/lua.md#errors-and-stack-traces) describes the error screen.
- A server answers the request whose handler failed with status `500`, and the WebSocket connection whose callback failed stays open.
