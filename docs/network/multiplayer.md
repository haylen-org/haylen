# 🤝 Multiplayer

This guide shows how to build a match that several people play over the network. It explains the parts of a match, the three models that keep its players in step and when to use each one, with a complete example of every model. It also covers how the players meet, how they connect, how to run and publish a server, how to keep a match fair and how to test it. The [network architecture guide](architecture.md) explains how each piece works inside, and the [`haylen.net` reference](../lua-api/net.md) lists every function and option.

## Your first match

In this app each player moves a circle and sees the circles of the others. Make an app with `haylen app new first-match` and put this in its `source/main.lua` in the place of what is there:

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local net = require('haylen.net')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:up'}, down = {'key:down'}, left = {'key:left'}, right = {'key:right'}, bindings = {'stick:left'}},
}})

local Match = {places = {}}

function Match:enter()
    self.place = {x = 960, y = 540}
    if haylen.launchArguments()[1] == 'host' then
        self.peer = net.newWebSocketServer({host = '127.0.0.1', port = 7400}):addPeer()
    else
        self.peer = net.connectWebSocket('ws://127.0.0.1:7400'):addPeer()
    end
end

function Match:update(dt)
    self:receive()

    local x, y = input.vector('move')
    self.place.x, self.place.y = self.place.x + x * 400 * dt, self.place.y + y * 400 * dt
    self.places[self.peer.localPlayer] = self.place

    self:send()
end

function Match:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.places[event.player] = {x = 960, y = 540}
        elseif event.kind == 'left' then
            self.places[event.player] = nil
        elseif self.peer.role == 'server' then
            self.places[event.player] = net.decodeMessagePack(event.data)
        else
            self.places = net.decodeMessagePack(event.data)
        end
    end
end

-- The host sends every place to every player, and a player sends its own place to the host.
function Match:send()
    local message = net.encodeMessagePack(self.peer.role == 'server' and self.places or self.place)
    for player in pairs(self.places) do
        if player ~= self.peer.localPlayer and (player == 1 or self.peer.role == 'server') then
            self.peer:send(player, message)
        end
    end
end

function Match:ui()
    graphics2d.beginScreen()
    for player, place in pairs(self.places) do
        graphics2d.drawCircle(place.x, place.y, 30, player == self.peer.localPlayer and '#F2B23A' or '#5BB8F0')
    end
end

scene.push(Match)
```

Start it in two terminals of the same computer. The first player hosts the match and the second one joins it. Two runs at the same time need ports of their own for the tools, which the options of the second one name:

```sh
haylen app run first-match -- host
haylen app run first-match --port 8001 --debugger-port 4712
```

The arrows move the circle of the window that has the focus, and it moves in the other window too. Every other run that joins adds a circle, and one that closes takes its circle away.

The host opened a server at the address `127.0.0.1`, which always means this computer. To play between two computers of one network, let the host listen on every address with `host = '0.0.0.0'`, and give the player who joins the address of the computer of the host, such as `ws://192.168.1.20:7400`.

This match is honest and simple, and it shows what the rest of this guide solves. The host believes every place that arrives, so a changed app could jump anywhere. The circles of the others move in small jumps when the network is slow. And two circles never touch, since no one decides who was there first. The three models below answer these questions, each in its own way.

These words come back on this page:

- The **host** is a player whose app is also the server of the match. A **dedicated server** is a server without a player.
- **Latency** is the time that a message travels, and a **round trip** the time of a message with its answer.
- The **state** is everything that the rules of the match know, such as places, points and lives.
- A **command** is what a player does in one moment, such as the buttons that it holds.
- A **step** is one move of the rules, of the same length for everyone, such as a sixtieth of a second.
- The **authority** is the one who decides, when two players see different things.

To build your own match, read [the parts of a match](#the-parts-of-a-match) and [pick a model](#pick-a-model). Then copy [the match of the examples](#the-match-of-the-examples) with the one model that you picked, and leave the other two. Add [a lobby](#meet-the-players) once two players can play, and read [keep the match fair](#keep-the-match-fair) and [test a match](#test-a-match) before you publish.

## The parts of a match

Every match has the same parts, whatever its rules are.

| Part | What it does | In Lua |
| --- | --- | --- |
| Lobby | The place where the players meet before the match, with an invite code or a search. | [`net.hostLobby`](../lua-api/net.md#nethostlobbymatchmaker-options), [`net.joinLobby`](../lua-api/net.md#netjoinlobbymatchmaker-lobby-options) |
| Peer | The connection of one player to the others. It sends bytes and hears who joined, who left and what arrived. | [`Peer`](../lua-api/net.md#peer) |
| Clock | Numbers the fixed steps of the match, so step 900 means the same moment for every player. | [`net.newMatchClock`](../lua-api/net.md#netnewmatchclockoptions) |
| Simulation | The rules of your game. It takes the commands of the players and moves the state by one step. | Your code |
| Model | Decides who runs the simulation and what travels between the players. | One of the three below |

The network is slow and it loses messages. A message from São Paulo to Lisbon takes about 100 milliseconds, and a player sees every wait above 50 or so. A model hides that time, and each model pays for it in another way.

## Pick a model

| Model | Who runs the simulation | What travels | What the player feels | Suits |
| --- | --- | --- | --- | --- |
| [Rollback](#rollback) | Every player, all of it. | The commands alone. | The own moves answer after a short delay that never changes. A late command of another player makes a small correction. | Duels, fighting, sports and racing with 2 to 4 players. |
| [Replicated state](#replicated-state) | The server or the player who hosts. | The commands to the server, and the state of the objects back. | The own moves answer after a round trip. Everything else is smooth. | Slower games, party games, building and cooperation, with any number of players. |
| [Prediction](#prediction-with-a-server) | The server, and each player its own character. | The same as with replicated state. | The own moves answer at once. The others show a moment in the past. | Shooters and action with many players, and every game where cheating matters. |

These questions settle most cases:

- **Do people compete for something that matters?** Take a server that you run, with replicated state or prediction. With rollback every player holds the whole state, so a changed app can show what should stay hidden, such as the cards of the other player.
- **Is the simulation small and the timing strict?** Take rollback. The commands of a player take a few bytes in each step, whatever the size of the world. The simulation has to run several steps in one frame and give the [same result on every machine](#the-rules-of-rollback-code).
- **Do players join in the middle, or is the world large?** Take a server. A new player receives the objects around it, and each player receives only what concerns it.
- **Does nothing need a fast answer?** Take replicated state alone, or no model at all. A card game or a turn sends one reliable message for each move.

The engine holds the pieces of a model, and the model itself is Lua code of the app or of a plugin. The examples below are whole models in one or two files each, so take them into your app and change them. The sample Haylen Aces in `samples/games/sky-arena` plays each of the three models in a mode of its own, over one set of rules, with bots, invite codes and a dedicated server. Its arena also sends each player only what is near its plane, and its server looks back to what a pilot saw as it fired.

## Pick a connection

The peers of a match speak the same way over every connection, so the model does not change with it. What changes is what the player feels when the network loses a packet.

| Connection | What a lost packet does | Suits |
| --- | --- | --- |
| [UDP](../lua-api/net.md#netnewudpsessionoptions) | It holds up nothing else. | The fast matches of native apps, on phones above all. |
| [WebTransport](networking.md#webtransport) | A lost datagram holds up nothing else. | The fast matches of pages, in a browser that has it. |
| [WebSocket](networking.md#websockets), `wss://` | Everything after it waits until it arrived again, since a WebSocket is one stream over TCP. | Turns, lobbies, chat and slower matches, and the pages that have nothing else. |

On a good network nobody sees a difference. On a bad one a fast match over a WebSocket stops again and again. These are two duels of ten minutes with [rollback](#rollback) between two players, through a lobby server in the same country. The network held every packet for 45 milliseconds more in each direction, 15 more or less, and lost some of them:

| Lost in each direction | Longest pause over UDP | Longest pause over `wss://` |
| --- | --- | --- |
| 3 %, as on a weak mobile network | 0.2 seconds | 1 second, and pauses above half a second in every third to fifth stretch of ten seconds |
| 25 %, as in a lift | 0.25 seconds | 3.3 seconds |

Nobody lost the match in either duel. So take UDP for a fast game in a native app, let its pages use WebTransport where the browser has it, and keep the WebSocket for the rest. The server of [Run your own server](#run-your-own-server) listens on a WebSocket and on UDP at once, with a match for each.

## The match of the examples

Every example plays the same small match: players walk in an arena. The simulation knows nothing of the network. It takes the buttons that a player holds, one bit for each direction, and moves the player by one step in whole numbers. This is `source/match/arena.lua`:

```lua
-- The simulation of the match: players that walk in an arena, in whole numbers.
local Arena = {width = 800, height = 480, speed = 4}

function Arena.newPlayer(slot)
    return {x = 200 * slot, y = 240}
end

-- Moves one player by the buttons of one step, one bit for each direction.
function Arena.move(player, buttons)
    local right = (buttons & 1) - ((buttons >> 1) & 1)
    local down = ((buttons >> 2) & 1) - ((buttons >> 3) & 1)
    player.x = math.max(0, math.min(Arena.width, player.x + right * Arena.speed))
    player.y = math.max(0, math.min(Arena.height, player.y + down * Arena.speed))
end

return Arena
```

The steps of a match do not follow the frames of the app. A phone draws 120 frames in a second and a laptop 60, and both run 60 steps. One player is the authority of the time: the server, or the first player of the list. The others ask it for its step four times a second and follow it with their own [clock](architecture.md#the-clock-of-a-match). Every message of the examples starts with one letter that says what it is. This is `source/match/match-time.lua`:

```lua
local net = require('haylen.net')

-- Keeps every player of a match at the step of its authority.
local MatchTime = {lastStep = 0x7fffffff, returnWindow = 60}
MatchTime.__index = MatchTime

function MatchTime.new(peer, authority, options)
    return setmetatable({peer = peer, authority = authority, clock = net.newMatchClock(options), nextPing = 0}, MatchTime)
end

-- Tells whether the steps of the clock are the ones of the match.
function MatchTime:isReady()
    return self.peer.localPlayer == self.authority or self.clock.synced
end

-- Moves the clock by a frame and asks the authority for its step four times a second.
function MatchTime:advance(dt)
    self.clock:advance(dt)
    if self.peer.localPlayer ~= self.authority and self.clock.time >= self.nextPing then
        self.nextPing = self.clock.time + 0.25
        self.peer:send(self.authority, string.pack('<c1d', 'P', self.clock.time), {channel = 'unreliable'})
    end
end

-- Takes a ping, its answer or the margin of a command, and returns whether the message was one of them. An answer that no clock gives is none.
function MatchTime:hear(player, data)
    local kind = data:sub(1, 1)
    if kind == 'P' and #data == 9 then
        local _, sentTime = string.unpack('<c1d', data)
        self.peer:send(player, string.pack('<c1dd', 'A', sentTime, self.clock.preciseStep), {channel = 'unreliable'})
        return true
    elseif kind == 'A' and #data == 17 and player == self.authority then
        local _, sentTime, step = string.unpack('<c1dd', data)
        return step <= MatchTime.lastStep and (pcall(self.clock.addSample, self.clock, sentTime, step))
    elseif kind == 'M' and #data == 2 and player == self.authority then
        self.clock:addArrival((string.unpack('<b', data, 2)))
        return true
    end

    return false
end

-- Tells a player how many steps before its turn a new command arrived, so the clock of the player sends the next ones as early as its machine and its network need.
function MatchTime:tellArrival(player, step)
    local margin = math.max(-128, math.min(127, step - 1 - self.clock.step))
    self.peer:send(player, string.pack('<c1b', 'M', margin), {channel = 'unreliable'})
end

return MatchTime
```

## Rollback

With rollback, every player runs the whole simulation and sends only its commands. A step of the match needs the commands of everyone, and the ones of the other players are still on their way. So the app predicts them: it repeats the last command that arrived. Most of the time that is right, since people hold a button for many steps. When a late command differs, the app takes the state back to that step and plays the steps again within the same frame.

Here one step goes wrong and is played again:

1. At step 100 the other player held right in the last command that arrived, so the app moves it right.
2. The app runs the steps 101 to 104 the same way.
3. The command of step 100 arrives, and it says up.
4. The app restores the state before step 100, runs step 100 with up, and runs 101 to 104 again.
5. The next frame shows the corrected place, which is a few pixels away.

Three pieces of the engine carry this. The [command history](../lua-api/net.md#commandhistory) keeps the commands by step, predicts the missing ones and tells the first step that was wrong. The [snapshots](../lua-api/snapshots.md) save the state of each step and take it back. The unreliable channel carries the commands, and every packet repeats the ones that the other player has not confirmed, so a lost packet costs nothing. This is `source/match/rollback-match.lua`:

```lua
local net = require('haylen.net')
local snapshots = require('haylen.snapshots')
local Arena = require('match.arena')
local DesyncCheck = require('match.desync-check')
local MatchTime = require('match.match-time')

-- A match that rolls back. Every player runs the whole simulation.
local RollbackMatch = {inputDelay = 2, maxPrediction = 8}
RollbackMatch.__index = RollbackMatch

-- Takes a peer that reaches every other player and the IDs of all of them, in the same order on every machine.
function RollbackMatch.new(peer, players)
    local self = setmetatable({peer = peer, step = 0, nextInput = 0, slots = {}, expected = {}, acknowledged = {}, away = {}, waited = 0}, RollbackMatch)
    self.time = MatchTime.new(peer, players[1])
    self.check = DesyncCheck.new(peer)
    self.commands = net.newCommandHistory({players = #players, steps = 120, commandSize = 1})
    self.state = {players = {}}
    for slot, player in ipairs(players) do
        self.slots[player], self.expected[player], self.acknowledged[player] = slot, 0, 0
        self.state.players[slot] = Arena.newPlayer(slot)
    end

    self.slot, self.players = self.slots[peer.localPlayer], self.state.players
    self.part = snapshots.addTable('arena', self.state)
    return self
end

-- Plays one frame with the buttons that the player holds now. The match stands still while a player is away.
function RollbackMatch:update(dt, buttons)
    self:receive()
    self.waiting = next(self.away) ~= nil
    self.waited = self.waiting and self.waited + dt or 0
    self.ended = self.ended or self.waited > MatchTime.returnWindow
    if self.ended or self.waiting then
        return
    end

    self:correct()
    -- The first player keeps the time, so its clock waits with the match when the commands of the others are late.
    if self.slot ~= 1 or self.step < self.commands.unconfirmedStep + self.maxPrediction then
        self.time:advance(dt)
    end

    if self.time:isReady() then
        local last = math.min(self.time.clock.step, self.commands.unconfirmedStep + self.maxPrediction)
        while self.step < last do
            self:gather(buttons)
            self:run()
        end
    end

    self:send()
    self.check:send(self.slots, self.commands.unconfirmedStep)
    snapshots.discard(self.commands.unconfirmedStep)
end

-- Gives the buttons to a step a little ahead, so they reach the other players before they need them.
function RollbackMatch:gather(buttons)
    while self.nextInput <= self.step + self.inputDelay do
        self.commands:add(self.slot, self.nextInput, string.char(buttons))
        self.nextInput = self.nextInput + 1
    end
end

-- Runs one step with the buttons of every player, the ones that arrived and the predicted ones.
function RollbackMatch:run()
    snapshots.save(self.step)
    self.check:note(self.step)
    snapshots.setSimulating(true)
    for slot, player in ipairs(self.state.players) do
        local command = self.commands:get(slot, self.step)
        Arena.move(player, command:byte() or 0)
    end

    snapshots.setSimulating(false)
    self.step = self.step + 1
end

-- Plays the steps again from the first one that ran with a wrong prediction.
function RollbackMatch:correct()
    local mismatch = self.commands:takeMismatch()
    if not mismatch then
        return
    end

    local present = self.step
    self.step = mismatch
    snapshots.restore(mismatch)
    snapshots.setResimulating(true)
    while self.step < present do
        self:run()
    end

    snapshots.setResimulating(false)
end

-- Sends each player every command that it has not confirmed, so a lost packet needs no answer.
function RollbackMatch:send()
    for player in pairs(self.slots) do
        if player ~= self.peer.localPlayer then
            local first = self.acknowledged[player]
            local commands = {}
            for step = first, self.nextInput - 1 do
                commands[#commands + 1] = self.commands:get(self.slot, step)
            end

            local packet = string.pack('<c1I4I4s1', 'C', self.expected[player], first, table.concat(commands))
            self.peer:send(player, packet, {channel = 'unreliable'})
        end
    end
end

function RollbackMatch:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'left' then
            self.away[event.player] = true
            self.ended = not event.mayReturn
        elseif event.kind == 'joined' then
            self.away[event.player] = nil
        elseif event.kind == 'received' and not self.time:hear(event.player, event.data) and not self.check:hear(event.player, event.data) then
            self:take(event.player, event.data)
        end
    end
end

-- Keeps the commands that come next, and notes how many of the own ones arrived there.
function RollbackMatch:take(player, data)
    local read, kind, acknowledged, first, commands = pcall(string.unpack, '<c1I4I4s1', data)
    if not read or kind ~= 'C' then
        return
    end

    self.acknowledged[player] = math.max(self.acknowledged[player], math.min(acknowledged, self.nextInput))
    for index = 1, #commands do
        local step = first + index - 1
        if step == self.expected[player] and step <= self.step + 60 then
            self.commands:add(self.slots[player], step, commands:sub(index, index))
            self.expected[player] = step + 1
        end
    end
end

-- Leaves the match and takes its state out of the snapshots, so another match can start in the same run of the app.
function RollbackMatch:close()
    self.peer:close()
    self.part:disconnect()
    snapshots.discard(self.step)
end

return RollbackMatch
```

- **`inputDelay`** makes the own buttons wait two steps, 33 milliseconds, before they count. Most commands then arrive in time and need no correction. People do not notice two steps, and they start to at about four.
- **`maxPrediction`** bounds how far a player runs ahead of the commands of the others. When the network stops, the match waits after eight steps instead of drifting apart. A rollback therefore plays at most about eight steps in one frame, so measure that eight steps of your simulation fit in a frame of your slowest device.
- **`away`** holds the match while the connection of a player is lost. Both players then stand still, and nothing of the match is lost: every packet repeats the commands that the other one has not confirmed, so the match goes on from the same step.
- **`close`** ends the match, and the [scene of the match](#meet-the-players) calls it in its `exit` hook, whether the match ended or the player left. The snapshots belong to the app, so a match that stays in them keeps the next one from starting.
- **Sounds and bursts of particles** hold while the steps play again, since `snapshots.setResimulating` tells the engine, so a hit sounds once.

### The rules of rollback code

Both players must reach the same state from the same commands, to the last bit. A difference of one step never heals: it grows until the two players see different matches. This is called a desync. The rules are short:

- Change the state of the match in the step alone, never in `update`, in a callback of the UI or from the network.
- Read nothing in a step that differs between two machines, such as the time of day, the frame rate, the language or the size of the screen.
- Take random numbers from a seeded generator that joins the snapshots, and sines and cosines from `haylen.math`.
- Go through tables in a fixed order, with `ipairs` or sorted keys.
- Keep everything that the step changes in the snapshots, the physics world and the timers of the match too.

The section [deterministic Lua](architecture.md#deterministic-lua) has the whole list with the reasons. In development, the engine warns about a step that reads a clock, draws from `math.random` or runs `pairs` in an order that may differ, since the match marks its steps with `snapshots.setSimulating`. The 2D and 3D physics of the engine give the same result on every platform.

Let the players compare the hash of a step that nobody can change any more, about once a second, so a desync shows in your tests and not in the reviews of your game. The match above does it with `source/match/desync-check.lua`:

```lua
local snapshots = require('haylen.snapshots')

-- Compares the state of one step in each second with the other players, once nobody can change it any more.
local DesyncCheck = {interval = 60}
DesyncCheck.__index = DesyncCheck

function DesyncCheck.new(peer)
    return setmetatable({peer = peer, next = 0, own = {}, waiting = {}, heard = {}}, DesyncCheck)
end

-- Notes the state of a step right after its save. A step that plays again notes its new state.
function DesyncCheck:note(step)
    if step % self.interval == 0 and step >= self.next then
        self.own[step] = snapshots.hash(step)
    end
end

-- Sends the states that are final, which are those of the steps up to `confirmed`.
function DesyncCheck:send(players, confirmed)
    while self.next <= confirmed and self.own[self.next] do
        local step = self.next
        self.next = step + self.interval
        self.waiting[step] = {}
        for player in pairs(players) do
            if player ~= self.peer.localPlayer then
                self.waiting[step][player] = true
                self.peer:send(player, string.pack('<c1I4i8', 'H', step, self.own[step]))
            end
        end

        for player, hashes in pairs(self.heard) do
            self:compare(player, step, hashes[step])
        end
    end
end

-- Takes the hash of another player, and returns whether the message was one.
function DesyncCheck:hear(player, data)
    if data:sub(1, 1) ~= 'H' or #data ~= 13 then
        return false
    end

    local _, step, hash = string.unpack('<c1I4i8', data)
    if step < self.next then
        self:compare(player, step, hash)
    elseif step % self.interval == 0 and step <= self.next + 600 then
        self.heard[player] = self.heard[player] or {}
        self.heard[player][step] = hash
    end

    return true
end

-- Compares a step with one player, and drops its hash once every player compared it.
function DesyncCheck:compare(player, step, hash)
    local waiting = self.waiting[step]
    if not hash or not waiting or not waiting[player] then
        return
    end

    if hash ~= self.own[step] then
        self.desync = {step = step, player = player}
    end

    waiting[player] = nil
    if self.heard[player] then
        self.heard[player][step] = nil
    end

    if not next(waiting) then
        self.waiting[step], self.own[step] = nil, nil
    end
end

return DesyncCheck
```

Once `match.check.desync` holds a step, send the list of [`snapshots.hashes`](../lua-api/snapshots.md#snapshotshashesstep) instead of the one hash, and [`snapshots.compare`](../lua-api/snapshots.md#snapshotscomparestep-hashes) names the parts of the state that differ, such as the physics or the score.

## Replicated state

With replicated state, one player decides everything: the authority, which is a server that you run or the player who hosts the match. The others send it the buttons that they hold and show the state that comes back. The [state replicator](architecture.md#replicated-state) does the work in between. It sends only what changed, packs each field into a few bits, repeats a lost change by itself and brings a player who joins late up to date.

The match describes its objects once in `types`. Each field says how large it gets, how exact it is, who writes it and who receives it. Then `bind` ties an object to a table, a node or a body, and the replicator reads and writes its fields there. This is `source/match/replicated-match.lua`, for the server and for the players:

```lua
local net = require('haylen.net')
local Arena = require('match.arena')
local MatchTime = require('match.match-time')

-- A match whose server decides everything. The other players send their buttons and show what arrives.
local ReplicatedMatch = {
    types = {
        {
            name = 'player',
            fields = {
                {name = 'x', min = 0, max = Arena.width, precision = 1, interpolate = true},
                {name = 'y', min = 0, max = Arena.height, precision = 1, interpolate = true},
                {name = 'buttons', kind = 'integer', min = 0, max = 15, writer = 'owner'},
            },
        },
    },
}
ReplicatedMatch.__index = ReplicatedMatch

-- Takes the peer of a server or of a client. With `plays`, the server is also a player, as the host of a match is.
function ReplicatedMatch.new(peer, plays)
    local self = setmetatable({peer = peer, step = 0, players = {}, others = {}}, ReplicatedMatch)
    if peer.role == 'server' then
        self:begin(peer.localPlayer)
        if plays then
            self:addPlayer(peer.localPlayer)
        end
    end

    return self
end

function ReplicatedMatch:begin(authority)
    self.time = MatchTime.new(self.peer, authority)
    self.state = net.newStateReplicator({types = self.types, authority = self.peer.role == 'server', localPlayer = self.peer.localPlayer})
end

function ReplicatedMatch:update(dt, buttons)
    self:receive()
    if not self.time or self.ended or self.waiting then
        return
    end

    self.time:advance(dt)
    if not self.time:isReady() then
        return
    end

    while self.step < self.time.clock.step do
        self.step = math.max(self.step + 1, self.time.clock.step - 8)
        self:run(buttons)
    end

    if not self.state.authority then
        self:show()
    end
end

function ReplicatedMatch:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self:join(event.player)
        elseif event.kind == 'left' and event.mayReturn then
            self:wait(event.player)
        elseif event.kind == 'left' then
            self:leave(event.player)
        elseif self.others[event.player] and not self.time:hear(event.player, event.data) then
            self:read(event.player, event.data)
        end
    end
end

-- Takes a packet of the state, and ends the connection to a player that sends anything else.
function ReplicatedMatch:read(player, data)
    if data:sub(1, 1) ~= 'S' or not pcall(self.state.read, self.state, player, data:sub(2)) then
        self:leave(player)
        self.peer:disconnect(player)
    end
end

-- A player that hears its server begins with the state that arrives, the first time and after a lost connection alike. The server gives a player that comes back the object that it had.
function ReplicatedMatch:join(player)
    if self.peer.role ~= 'server' then
        self.players, self.step, self.waiting = {}, 0, false
        self:begin(player)
    end

    self.others[player] = true
    self.state:addPlayer(player, {bytesPerStep = 400})
    if self.state.authority and not self:giveBack(player) then
        self:addPlayer(player)
    end
end

function ReplicatedMatch:giveBack(player)
    for object, record in pairs(self.players) do
        if record.owner == player then
            self.state:setOwner(object, player)
            record.awayUntil = nil
            return true
        end
    end
    return false
end

-- Keeps the object of a player whose connection was lost, which stands still. A player that lost its server waits for it.
function ReplicatedMatch:wait(player)
    self.others[player] = nil
    if not self.state.authority then
        self.waiting = true
        return
    end

    self.state:removePlayer(player)
    for _, record in pairs(self.players) do
        if record.owner == player then
            record.buttons, record.awayUntil = 0, self.step + 60 * MatchTime.returnWindow
        end
    end
end

-- Without its server a match is over, and a server goes on without the player.
function ReplicatedMatch:leave(player)
    if not self.state.authority then
        self.ended = true
        return
    end

    if self.others[player] then
        self.others[player] = nil
        self.state:removePlayer(player)
    end

    for object, record in pairs(self.players) do
        if record.owner == player then
            self.state:removeObject(object)
            self.players[object] = nil
        end
    end
end

function ReplicatedMatch:addPlayer(player)
    local object = self.state:addObject('player', {owner = player})
    local record = Arena.newPlayer(1 + object % 3)
    record.owner, record.buttons = player, 0
    self.players[object] = record
    self.state:bind(object, record)
end

-- Runs one step: the server moves every player, and every side sends what the others need.
function ReplicatedMatch:run(buttons)
    for _, record in pairs(self.players) do
        if record.owner == self.peer.localPlayer then
            record.buttons = buttons
        elseif record.awayUntil and self.step > record.awayUntil then
            self:leave(record.owner)
        end
    end

    if self.state.authority then
        self.state:update(self.step)
        for _, record in pairs(self.players) do
            Arena.move(record, record.buttons)
        end
    end

    self.state:capture(self.step)
    for player in pairs(self.others) do
        local packet = self.state:write(player)
        while packet do
            self.peer:send(player, 'S' .. packet, {channel = 'unreliable'})
            packet = self.state:write(player)
        end
    end
end

-- Shows the players a few steps in the past, so the next state is there before it is needed.
function ReplicatedMatch:show()
    for _, event in ipairs(self.state:update(self.time.clock.viewStep)) do
        local object = event.object
        if event.kind == 'created' then
            self.players[object] = {owner = self.state:owner(object), x = self.state:value(object, 'x'), y = self.state:value(object, 'y'), buttons = 0}
            self.state:bind(object, self.players[object])
        elseif event.kind == 'removed' then
            self.players[object] = nil
        end
    end
end

function ReplicatedMatch:close()
    self.peer:close()
end

return ReplicatedMatch
```

- **`writer = 'owner'`** lets a player write the buttons of its own object alone. Nobody writes the place of an object but the authority, so a changed app cannot teleport.
- **`viewStep`** of the clock is the moment of the match that the player shows. It lies as far in the past as the network needs, about 80 milliseconds on a good line and more on a slow one, so the next state is almost always there and `interpolate` moves the object smoothly between the two.
- **`bytesPerStep`** bounds what a player receives. Near and important objects travel first when not everything fits.
- **`plays`** makes the host a player of its own match. Its moves answer at once, while those of the others take a round trip, so a competitive game takes a dedicated server instead.

The match goes on when the host leaves, if the players agree on another one. The section [replicated state](architecture.md#replicated-state) shows `changeAuthority`, and the lobby names the new owner by itself.

## Prediction with a server

Prediction adds one thing to replicated state: the own character moves at once. The app runs the simulation of its own player without waiting for the server, and remembers the commands. Each state of the server says which step it is the result of. The app starts from that state, runs the commands that the server has not run yet, and lands where it already was, unless something happened that it could not know, such as a push of another player. Only then does the player see a correction.

The server runs the command of step 100 in its step 100, so the command has to arrive before. The clock of the player therefore reads ahead: [`clock.inputStep`](../lua-api/net.md#clockinputstep) is the step whose command arrives just in time, and it follows the round trip. The `margin` of the client adds two steps to it, since a command also waits for the next frame of the player and of the server. A slow machine makes its commands wait longer than that, which no ping shows, so the server also tells each player how early its commands arrive, and [`clock:addArrival`](../lua-api/net.md#clockaddarrivalmargin) sends the next ones earlier after a late one. This is `source/match/prediction-server.lua`:

```lua
local net = require('haylen.net')
local Arena = require('match.arena')
local MatchTime = require('match.match-time')

-- The server of a match whose players predict their own moves. It runs each command in the step that the command names.
local PredictionServer = {
    types = {
        {
            name = 'player',
            fields = {
                {name = 'x', min = 0, max = Arena.width, precision = 1, interpolate = true},
                {name = 'y', min = 0, max = Arena.height, precision = 1, interpolate = true},
                {name = 'step', kind = 'integer', min = 0, max = 0x7fffffff, audience = 'owner'},
            },
        },
    },
}
PredictionServer.__index = PredictionServer

function PredictionServer.new(peer)
    local self = setmetatable({peer = peer, step = 0, players = {}}, PredictionServer)
    self.time = MatchTime.new(peer, peer.localPlayer)
    self.state = net.newStateReplicator({types = self.types, authority = true, localPlayer = peer.localPlayer})
    return self
end

function PredictionServer:update(dt)
    self:receive()
    self.time:advance(dt)
    while self.step < self.time.clock.step do
        self.step = self.step + 1
        self:run()
    end
end

function PredictionServer:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self:join(event.player)
        elseif event.kind == 'left' and event.mayReturn then
            self:wait(event.player)
        elseif event.kind == 'left' then
            self:leave(event.player)
        elseif self.players[event.player] and not self.time:hear(event.player, event.data) and not self:read(event.player, event.data) then
            self:leave(event.player)
            self.peer:disconnect(event.player)
        end
    end
end

-- Gives a new player an object, and one that comes back after a lost connection the object that it had.
function PredictionServer:join(player)
    self.state:addPlayer(player, {bytesPerStep = 400})
    local held = self.players[player]
    if held then
        self.state:setOwner(held.object, player)
        held.awayUntil, held.heard, held.commands = nil, nil, {}
        return
    end

    local record = Arena.newPlayer(1 + player % 3)
    record.object, record.step, record.buttons, record.commands = self.state:addObject('player', {owner = player}), 0, 0, {}
    self.players[player] = record
    self.state:bind(record.object, record)
end

-- Keeps the object of a player whose connection was lost, which stands still until the player is back or its time ran out.
function PredictionServer:wait(player)
    local record = self.players[player]
    if record then
        self.state:removePlayer(player)
        record.buttons, record.commands, record.awayUntil = 0, {}, self.step + 60 * MatchTime.returnWindow
    end
end

function PredictionServer:leave(player)
    local record = self.players[player]
    if record then
        self.state:removeObject(record.object)
        self.players[player] = nil
        if not record.awayUntil then
            self.state:removePlayer(player)
        end
    end
end

-- Reads a packet of a player, and returns whether it was one of this match.
function PredictionServer:read(player, data)
    local kind = data:sub(1, 1)
    if kind == 'S' then
        return pcall(self.state.read, self.state, player, data:sub(2))
    end

    local read, _, first, commands = pcall(string.unpack, '<c1I4s1', data)
    if not read or kind ~= 'C' then
        return false
    end

    local record, last = self.players[player], first + #commands - 1
    for index = 1, #commands do
        local step = first + index - 1
        -- After a pause of the server the clocks of the players run ahead for a moment, so commands up to four seconds early still count.
        if step > self.step and step <= self.step + 240 then
            record.commands[step] = commands:byte(index)
        end
    end

    -- A packet repeats commands that arrived before, so the oldest new one tells how early the player is.
    local heard = record.heard or last - 1
    if last > heard then
        self.time:tellArrival(player, math.max(first, heard + 1))
        record.heard = last
    end

    return true
end

-- Runs one step. A player whose command did not arrive in time goes on with its last one.
function PredictionServer:run()
    for player, record in pairs(self.players) do
        if record.awayUntil and self.step > record.awayUntil then
            self:leave(player)
        end

        record.buttons = record.commands[self.step] or record.buttons
        record.commands[self.step] = nil
        record.step = self.step
        Arena.move(record, record.buttons)
    end

    self.state:capture(self.step)
    for player, record in pairs(self.players) do
        local packet = not record.awayUntil and self.state:write(player)
        while packet do
            self.peer:send(player, 'S' .. packet, {channel = 'unreliable'})
            packet = self.state:write(player)
        end
    end
end

return PredictionServer
```

The field `step` changes in every step, so the owner of an object hears of it in every step, even while it stands still. Without it, a player whose command got lost would move alone and never hear that the server did not. This is `source/match/prediction-client.lua`:

```lua
local net = require('haylen.net')
local Arena = require('match.arena')
local MatchTime = require('match.match-time')
local PredictionServer = require('match.prediction-server')

-- A player that moves at once and corrects itself with every state of its server.
local PredictionClient = {margin = 2}
PredictionClient.__index = PredictionClient

function PredictionClient.new(peer)
    return setmetatable({peer = peer, players = {}}, PredictionClient)
end

-- Begins with the state that the server sends, the first time and after a lost connection alike.
function PredictionClient:begin(server)
    self.server, self.waiting, self.own = server, false, nil
    self.players, self.commands, self.step, self.confirmed, self.sent = {}, {}, 0, 0, 0
    self.time = MatchTime.new(self.peer, server, {minInputDelay = 2, maxInputDelay = 30})
    self.state = net.newStateReplicator({types = PredictionServer.types, localPlayer = self.peer.localPlayer})
    self.state:addPlayer(server)
end

function PredictionClient:update(dt, buttons)
    self:receive()
    if not self.time or self.ended or self.waiting then
        return
    end

    self.time:advance(dt)
    if not self.time:isReady() then
        return
    end

    -- A command leaves so early that it reaches the server before the server runs its step.
    local target = self.time.clock.inputStep + self.margin
    self.step = math.max(self.step, target - 30)
    while self.step < target do
        self.step = self.step + 1
        self.commands[self.step] = buttons
        if self.own then
            Arena.move(self.own, buttons)
        end
    end

    self:show()
    self:correct()
    self:send()
end

function PredictionClient:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self:begin(event.player)
        elseif event.kind == 'left' then
            self.server, self.waiting, self.ended = nil, event.mayReturn, not event.mayReturn
        elseif not self.time:hear(event.player, event.data) then
            self.state:read(event.player, event.data:sub(2))
        end
    end
end

-- Shows the other players a few steps in the past.
function PredictionClient:show()
    for _, event in ipairs(self.state:update(self.time.clock.viewStep)) do
        local object = event.object
        if event.kind == 'removed' then
            self.players[object] = nil
        elseif event.kind == 'created' then
            local record = {owner = self.state:owner(object), x = self.state:value(object, 'x'), y = self.state:value(object, 'y')}
            self.players[object] = record
            if record.owner == self.peer.localPlayer then
                self.own, self.ownObject = record, object
            else
                self.state:bind(object, record, {'x', 'y'})
            end
        end
    end
end

-- Starts from the newest state of the server and runs the commands that the server has not run yet.
function PredictionClient:correct()
    local confirmed = self.own and self.state:newestStep(self.ownObject)
    if not confirmed or confirmed <= self.confirmed then
        return
    end

    self.confirmed = confirmed
    self.own.x, self.own.y = self.state:newestValue(self.ownObject, 'x'), self.state:newestValue(self.ownObject, 'y')
    for step in pairs(self.commands) do
        if step <= confirmed then
            self.commands[step] = nil
        end
    end

    for step = confirmed + 1, self.step do
        Arena.move(self.own, self.commands[step] or 0)
    end
end

-- Sends the last commands again with the new one, so one lost packet loses none of them.
function PredictionClient:send()
    if not self.server or self.step == self.sent then
        return
    end

    self.sent = self.step
    local first, bytes = math.max(1, self.step - 9), {}
    for step = first, self.step do
        bytes[#bytes + 1] = string.char(self.commands[step] or 0)
    end

    self.peer:send(self.server, string.pack('<c1I4s1', 'C', first, table.concat(bytes)), {channel = 'unreliable'})
    self.state:capture(self.step)
    local packet = self.state:write(self.server)
    while packet do
        self.peer:send(self.server, 'S' .. packet, {channel = 'unreliable'})
        packet = self.state:write(self.server)
    end
end

return PredictionClient
```

The other players show 100 milliseconds in the past, so a player aims at a place that the target already left. A server that checks a shot looks back too: [`state:valueAt`](../lua-api/net.md#statevalueatobject-field-step) answers where the target was in the step that the player saw.

## Meet the players

The players find each other in a lobby. A store brings lobbies of its own through a plugin, and a game without a store runs the [lobby server](dedicated-server.md#a-lobby-server) of the engine. The code of the match is the same for both. The host gets an invite code of six characters that a person reads aloud, such as `K7QX4M`.

This scene, `source/scenes/match-scene.lua`, hosts a lobby or joins one, opens the peer of the match and plays the duel with rollback or the arena with replicated state. The action `move` is a [vector action](../input/input.md) of the app.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local net = require('haylen.net')
local ReplicatedMatch = require('match.replicated-match')
local RollbackMatch = require('match.rollback-match')

-- Meets the other player in a lobby and plays the match of its mode, `duel` or `arena`.
local MatchScene = {}
MatchScene.__index = MatchScene

-- Hosts a lobby of the mode, or joins the one of an invite code.
function MatchScene.new(options)
    return setmetatable({mode = options.mode, code = options.code}, MatchScene)
end

function MatchScene:enter()
    net.connectLobbies('my-game.Lobbies', {
        peer = net.connectWebSocket('wss://play.example.com', {reconnect = true}):addPeer(),
        playerName = 'Ana',
        iceServers = {{urls = {'stun:play.example.com:7401'}}},
        owner = self,
    })
    if self.code then
        self.lobby = net.joinLobby('my-game.Lobbies', self.code)
    else
        self.lobby = net.hostLobby('my-game.Lobbies', {maxMembers = 2, visibility = 'private', data = {mode = self.mode}})
    end
end

function MatchScene:update(dt)
    if not self.match and self.lobby.state == 'entered' then
        self:open()
    elseif self.match then
        self.match:update(dt, MatchScene.readButtons())
    end
end

-- A duel starts once both players reach each other. The owner of the lobby hosts an arena, which starts at once.
function MatchScene:open()
    local duel = self.lobby.data.mode == 'duel'
    local hosts = self.lobby.owner == self.lobby.localMember
    if not self.peer then
        self.peer = net.newPeer('my-game.Lobbies', duel and 'member' or hosts and 'server' or 'client', {lobby = self.lobby.id})
    end

    if not duel then
        self.match = ReplicatedMatch.new(self.peer, true)
        return
    end

    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            local players = {self.peer.localPlayer, event.player}
            table.sort(players)
            self.match = RollbackMatch.new(self.peer, players)
        end
    end
end

-- Leaves the match and the lobby with the scene, so the next match starts from nothing.
function MatchScene:exit()
    if self.match then
        self.match:close()
    elseif self.peer then
        self.peer:close()
    end

    self.lobby:close()
end

-- Packs the direction that the player holds into one bit for each side.
function MatchScene.readButtons()
    local x, y = input.vector('move')
    return (x > 0.5 and 1 or 0) | (x < -0.5 and 2 or 0) | (y > 0.5 and 4 or 0) | (y < -0.5 and 8 or 0)
end

function MatchScene:ui()
    graphics2d.beginScreen()
    if not self.match then
        local ended = self.lobby.state == 'failed' or self.lobby.state == 'closed'
        graphics2d.drawText(nil, ended and self.lobby.failure.message or 'Invite code ' .. self.lobby.inviteCode, 40, 40, {size = 32})
        return
    end

    for _, player in pairs(self.match.players) do
        graphics2d.drawCircle(player.x, player.y, 24, '#FFFFD040')
    end

    if self.match.ended or self.match.waiting then
        graphics2d.drawText(nil, self.match.ended and 'The other player left.' or 'The connection is lost. The match waits for it.', 40, 40, {size = 32})
    end
end

return MatchScene
```

To try all of it on one computer, name your own machine in the scene: `ws://127.0.0.1:7400` in the place of `wss://play.example.com`, and `stun:127.0.0.1:7401` in `iceServers`. This `source/main.lua` takes the mode and the invite code from the command:

```lua
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local MatchScene = require('scenes.match-scene')

input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:up'}, down = {'key:down'}, left = {'key:left'}, right = {'key:right'}, bindings = {'stick:left'}},
}})

local arguments = haylen.launchArguments()
scene.push(MatchScene.new({mode = arguments[1] or 'duel', code = arguments[2]}))
```

Make the [lobby server](dedicated-server.md#a-lobby-server) once, and start it, the player who hosts and the player who joins, each in a terminal of its own. The window of the host shows the invite code, which the last command takes in the place of `K7QX4M`:

```sh
haylen app new lobbies --starter lobby-server
haylen app run lobbies --target server
haylen app run my-game --port 8001 --debugger-port 4712 -- duel
haylen app run my-game --port 8002 --debugger-port 4713 -- duel K7QX4M
```

The mode `arena` in the place of `duel` plays the replicated state instead.

A public lobby shows up in a search, which filters by the data of the lobby:

```lua
local haylen = require('haylen')
local net = require('haylen.net')

haylen.spawn(function()
    local lobbies, problem = net.findLobbiesAsync('my-game.Lobbies', {filter = {mode = 'duel'}}):await()
    if not lobbies then
        print(problem)
        return
    end

    for _, found in ipairs(lobbies) do
        print(found.id)
    end
end)
```

### One button that plays

Most players do not want a list. They press "Play" and expect a match. The function `net.joinOrHostLobby` joins a public lobby that fits, or hosts one when none has room:

```lua
self.lobby = net.joinOrHostLobby('my-game.Lobbies', {filter = {mode = 'duel'}, maxMembers = 2, owner = self})
```

The server decides it in one step. A hundred players may press the button in the same moment, and all of them are in a lobby afterwards. Three calls of your own, a search, a join and a host, cannot promise that, since another player may take the last place between two of them. A player who gives up calls `self.lobby:close()`, and a lobby that was just made for it ends too.

### Before the match starts

Players wait in the lobby until everybody is ready. Each one shows the others a small table of its own, and the owner decides when the match starts:

```lua
-- Every player, from a button.
self.lobby:replaceMemberData({team = 'red', ready = true})

-- The owner, in each update.
function MatchScene:canStart()
    for _, member in ipairs(self.lobby.members) do
        if not member.data.ready then
            return false
        end
    end
    return #self.lobby.members >= 2
end

function MatchScene:start()
    self.lobby:lock()
    self.lobby:replaceData({mode = self.mode, started = true})
end
```

| The owner calls | What happens |
| --- | --- |
| `lobby:lock()` | No search finds the lobby and nobody joins it, by the invite code either. Somebody who lost the connection still comes back. `lobby:unlock()` opens it again. |
| `lobby:removeMember(id)` | The player leaves and hears the code `removed`. It may come back by the invite code, so lock the lobby to keep it out. |
| `lobby:transferOwnership(id)` | Another member owns the lobby from now on. In a match with a server among the players, the server ends with the owner, and the new owner opens the next one. |

A lobby always has one owner. An owner who loses the connection keeps the lobby and finds it again when it comes back in time. When the owner leaves or stays away for too long, the member that joined first among the others becomes the owner, and every member hears `ownerChanged` once. So check `lobby.owner == lobby.localMember` when you need it, and keep no copy of the answer.

### Versions of the app

Two versions of a game that count a match in different ways must not meet, or the match falls apart without a reason that anybody sees. So only players with the same `appVersion` share a lobby, and by default that is the `version` of `haylen.json`. This is the safe choice, and it has a price: the stores release an update on different days, so a friend with `1.0.1` cannot join a friend with `1.0.0`, even when the update only changed a menu. A game that wants those two to play together names a version of its own, which it changes only when the match itself changes:

```lua
local Match = {version = 'match-3'}

self.lobby = net.joinLobby('my-game.Lobbies', code, {appVersion = Match.version, owner = self})
```

Give the same value to `net.hostLobby`, `net.joinOrHostLobby` and `net.findLobbiesAsync`. A player with another version who types an invite code gets the code `versionMismatch` and a sentence with both versions, such as `The players of the lobby have the version "1.1.0" of the app, and this player has "1.0.0". Update the older app.`. A search leaves those lobbies out, and `net.joinOrHostLobby` hosts a new one.

A lobby server compares the versions of the players and never its own, so one server serves every version of a game at once and needs no update when the game gets one. A [dedicated server](dedicated-server.md) that runs the match itself plays the same package as the players, so its version is the `version` of the `haylen.json` that it was built from, or the value of its own that the code of the match holds. Players reach it without a lobby, so let it send that value as its first message, and let the app compare it before the match starts.

### When a connection is lost

A phone in a lift loses its connection for some seconds, and so does a WebSocket of a phone that changes from the Wi-Fi to the mobile network. The lobby waits for it, `60` seconds unless the server sets another `resumeWindow`, so nobody has to type the invite code again.

| Who lost the connection | What the game sees | What the game does |
| --- | --- | --- |
| This player | The `state` of its connection is `'reconnecting'`, and the lobby stays `'entered'`. | It shows a sign and goes on. The connection comes back by itself. |
| Another member | The lobby reports `connectionChanged`, and the `connected` of the member is `false`. | It keeps the place of the member and shows that it is away. |
| A member that did not come back in time | The lobby reports `left`. | It gives the place away or ends the match. |
| This player, for too long | The `state` of its connection and of the lobby is `'closed'`, with the reason in `failure`. | It goes back to the menu. |

The match itself hears the same through its peer. Two players with a direct way play on and notice nothing. A player that only the relay reaches leaves the peer at once and joins it again with the same ID. So a `left` of the peer means that the player is out of reach now, and a `left` of the lobby means that it is gone. A match that waits for its players pauses at the first one and ends at the second one, and so do the matches of this guide: they stand still for up to a minute and go on when the player is back, with everything where it was.

The game hears of a lost connection only once nothing arrives for a while: after about 10 seconds over UDP and 15 over a WebSocket. The `timeout` of a [UDP session](../lua-api/net.md#netnewudpsessionoptions) and the `keepAlive` of a [WebSocket](../lua-api/net.md#netconnectwebsocketurl-options) make that shorter, which also drops players whose network only stutters. A page cannot ask for a sign of life, so there the browser decides.

This function returns the line that the screen shows above the match, or nothing while everybody is there. Keep the connection that `net.connectLobbies` returns in `self.connection`:

```lua
function MatchScene:readAway()
    if self.connection.state == 'reconnecting' then
        return 'The connection is lost. Trying again.'
    end

    for _, member in ipairs(self.lobby.members) do
        if not member.connected then
            return member.name .. ' lost the connection and may come back.'
        end
    end
end
```

## Direct connections and the relay

The players of a lobby reach each other through its server from the first moment, which is called a relay. Meanwhile, each two of them look for a direct way, and the messages move to it once it opens. The match notices nothing: nothing gets lost and the order stays. A direct way is faster and costs the server nothing.

| Two players | The direct way | When none opens |
| --- | --- | --- |
| Both in native apps | [UDP](architecture.md#direct-sessions) | The relay goes on. |
| One or both in a page | [WebRTC](architecture.md#webrtc) | The relay goes on. |

The routers of two homes let a direct way open in most networks, but not in all of them, such as in many companies. A small server, called a STUN server, tells each player its address outside its network, and `iceServers` names it. The UDP session of the lobby server is one, so your game needs no other for native apps. The [table of routers](architecture.md#direct-sessions) tells which pairs connect.

Two players with a direct way learn the public address of each other. A game that does not want that keeps everything on the relay:

```lua
net.connectLobbies('my-game.Lobbies', {peer = socket:addPeer(), playerName = 'Ana', direct = false})
```

The function `peer:stats` tells the way of each player, such as for a sign in the corner:

```lua
local stats = peer:stats(friend)
print(string.format('%.0f ms, %s', stats.roundTrip * 1000, stats.relayed and 'over the server' or 'direct'))
```

## Run your own server

A server that you run decides the match, so nobody needs to trust the machine of a player. It is the same app as the game: it starts without a window and picks another start. This `source/main.lua` opens a WebSocket for pages and a UDP session for native apps, each with a match of its own that predicts:

```lua
local events = require('haylen.events')
local haylen = require('haylen')
local net = require('haylen.net')
local scene = require('haylen.scene')
local PredictionServer = require('match.prediction-server')

if haylen.launchReason() ~= 'server' then
    scene.push(require('scenes.match-scene').new({mode = 'duel'}))
    return
end

local Server = {matches = {}}

function Server:enter()
    self.sockets = net.newWebSocketServer({port = 7400})
    self.session = net.newUdpSession({role = 'server', port = 7401, maxConnections = 32})
    self.matches[1] = PredictionServer.new(self.sockets:addPeer())
    self.matches[2] = PredictionServer.new(self.session:addPeer())
    events.on('appQuitRequested', function()
        haylen.quit()
    end, {owner = self})
end

function Server:update(dt)
    for _, match in ipairs(self.matches) do
        match:update(dt)
    end
end

scene.push(Server)
```

A player joins it with the client peer of the same transport:

```lua
local net = require('haylen.net')
local PredictionClient = require('match.prediction-client')

-- In a page and in every native app.
local match = PredictionClient.new(net.connectWebSocket('wss://eu-1.example.com', {reconnect = true}):addPeer())

-- In a native app, where a lost packet never holds back the ones after it.
local faster = PredictionClient.new(net.newUdpSession({host = 'eu-1.example.com', port = 7401}):addPeer())
```

### When a player loses the connection

Your server decides what happens to a player whose phone lost the network. The transport holds the ID of the player for the `resumeWindow` of the server, `60` seconds by default, over UDP, WebSocket and WebTransport alike. A client over UDP comes back by itself, and a WebSocket or a WebTransport session comes back with the option `reconnect`.

| Event on the server | What happened | What the game does |
| --- | --- | --- |
| `left` with `mayReturn` | The connection was lost, and the player may come back. | It keeps the place, and a bot or the last command moves the character meanwhile. |
| `joined` with `returned` | The same player is back, with the same ID. | It sends the whole state again, since what was on its way is lost. |
| `left` without `mayReturn` | The player closed the game, the server let it go, or it did not come back in time after a `left` with `mayReturn`. | It gives the place away. |
| `joined` without `returned` | A new player, also one that came back too late. | It gives the player a place. |

These functions of a server need no clock of their own, since the engine tells when the time of a player ran out. The methods `addPlayer`, `removePlayer` and `sendState` are those of your match:

```lua
local Places = {}

function Places:hear(event)
    if event.kind == 'joined' then
        self:welcome(event)
    elseif event.kind == 'left' and not event.mayReturn then
        self.match:removePlayer(event.player)
    end
end

function Places:welcome(event)
    if not event.returned then
        self.match:addPlayer(event.player)
    end
    self.match:sendState(event.player)
end
```

The app of the player hears the same two events of its server. After `left` with `mayReturn` it shows a sign and keeps the match on the screen. After `joined` with `returned` it goes on, and after `joined` without it the match is over for this player, so it starts again.

A server that starts again, such as after an update, knows none of its players. Over a WebSocket and WebTransport the player joins it as a new one, and the match begins anew. Over UDP the player hears `left` without `mayReturn` within one round trip, since its connection cannot turn into another one, so the game opens a new session for a new match. In a lobby the `state` of the lobby is `'closed'` and the match hears that everybody left, so the game goes back to the menu. The [architecture guide](architecture.md#a-player-that-comes-back) tells what proves that a player is the same one.

Run the server next to the game while you work, with one command. A saved file reloads in both, and the server ends with the game. The [guide of the dedicated server](dedicated-server.md#running-the-server-in-development) tells how the game reads the address of the server.

```sh
haylen app run my-game --target web --open --with-server
```

A Linux machine with Docker builds the server as a container, which any host of containers runs:

```sh
haylen app package my-game --target server --format container
docker run --publish 7400:7400 --publish 7401:7401/udp --publish 8081:8081 --volume my-game-data:/data my-game-server:1.0.0
docker tag my-game-server:1.0.0 registry.example.com/my-game-server:1.0.0
docker push registry.example.com/my-game-server:1.0.0
```

Pages that come from an `https://` address connect only to `wss://`, so a published server needs a certificate, which [a proxy in front of it](dedicated-server.md#a-certificate-for-pages) gets and renews by itself. The [dedicated server guide](dedicated-server.md) explains the options, the tick rate, the health checks, the metrics, how a server stops without cutting a match and [how to publish it](dedicated-server.md#building-and-publishing-the-server).

## Keep the match fair

Anyone can change the app on their own device and send whatever they like. A match stays fair when it never believes a player:

- **Take commands, never results.** A player says "I hold right", never "I am here" or "I hit". The server works out the rest.
- **Check every value.** The replicator refuses a value outside the range of its field, and the examples drop a player that sends a broken packet. A command that comes from the network goes through the same checks as a file from a stranger, so read it with `pcall`, or look at its size first.
- **Send only what the player may know.** The `audience` of a field and the groups of an object keep the cards of one player away from the others. What never arrives cannot be read.
- **Let only invited players in.** A [connect token](architecture.md#connect-tokens) that your backend signs names the account and the server, works once and expires within seconds.
- **Know the server.** UDP sessions are encrypted, and `serverKey` makes sure that the app talks to your server. A WebSocket takes a `wss://` address.

```lua
-- On the server, which takes only the players that the backend sent.
local session = net.newUdpSession({role = 'server', port = 7401, tokenKey = backendPublicKey, serverName = 'eu-1'})

-- In the app, with the token that the backend answered.
local player = net.newUdpSession({host = 'eu-1.example.com', port = 7401, token = token, serverKey = serverPublicKey})
```

A match between players has no server to trust. Rollback notices a player that runs other rules, since the hashes differ, but it cannot say who changed the app and it cannot hide the state. So a ranking that matters needs a server.

## Test a match

A match that works on one desk may break on a train. Test it with the network of your players from the first day.

- Press `n` in the terminal of `haylen app run` to step through the networks Wi-Fi, mobile and poor. A match should stay playable on the poor one.
- Run the command `network window` of the console for the round trip, the loss and the bytes of each player, and `network record` to record a match and play it again.
- Play several players in one app over a [local network](architecture.md#the-local-network), which gives the same delays and losses in every run. This is how an automatic test checks a match:

```lua
local net = require('haylen.net')
local ReplicatedMatch = require('match.replicated-match')

local network = net.newLocalNetwork({latency = 0.06, jitter = 0.03, loss = 0.05})
local host = ReplicatedMatch.new(network:addPeer('server'), true)
local guest = ReplicatedMatch.new(network:addPeer('client'))

for _ = 1, 600 do
    network:advance(1 / 60)
    host:update(1 / 60, 0)
    guest:update(1 / 60, 1)
end

for object, player in pairs(host.players) do
    print(player.x, guest.players[object].x)
end
```

The snapshots belong to the app, so one app holds one match with rollback. A test of a duel gives each player an app of its own, such as two [embedded apps](../platform/embedded-apps.md) or two runs of the player. The [developer tools guide](../tools/developer-tools.md#the-network-of-a-match) explains every tool of the network.

## Extend the network

The match talks to a peer and to the names of services, so a plugin replaces any part of the way without a change in the match.

| A plugin adds | Through | The match uses it as |
| --- | --- | --- |
| A way to carry a match, such as the network of a store. | [Transports](architecture.md#transports-of-plugins) | `net.newPeer('store-network.Relay', 'member', options)` |
| The peer of a session that the plugin opened itself. | [Shared peers](architecture.md#shared-peers) | `net.findSharedPeer('store-network.Match')` |
| Lobbies and invites, such as those of a store. | [Matchmakers](architecture.md#matchmakers-of-plugins) | `net.hostLobby('store-network.Lobbies', options)` |
| Accounts and sign-in. | [Authenticators](architecture.md#authenticators-of-plugins) | `net.signInAsync('store-network.Account', options)` |
| Its own state in the snapshots of a rollback. | [The registry of snapshots](architecture.md#the-pieces-of-a-network-model) | `snapshots.save` and `snapshots.restore`, as before |
| A whole model. | A Lua module of the plugin | `require` with the id of the plugin |

C++ apps and plugins build a model on the same pieces: `net::MatchClock`, `net::CommandHistory`, `core::Snapshots` and `net::StateReplicator`. The [network architecture guide](architecture.md) shows each one in C++.

<!-- example
extern std::uint64_t step;
struct Duel {
    void update(double seconds, haylen::net::MatchClock& clock, haylen::net::CommandHistory& commands);
    void playAgainFrom(std::uint64_t wrong);
    void run(std::uint64_t place);
};
-->
```cpp
#include "haylen/net/CommandHistory.hpp"
#include "haylen/net/MatchClock.hpp"

void Duel::update(double seconds, haylen::net::MatchClock& clock, haylen::net::CommandHistory& commands) {
    clock.advance(seconds);
    if (const std::optional<std::uint64_t> mismatch = commands.takeMismatch()) {
        playAgainFrom(*mismatch);
    }

    while (step < clock.getStep()) {
        run(step);
        ++step;
    }
}
```
