-- The host of a match, a player of a squad or the server of the arena. It runs the only true world, takes what the players do and shares with each one what is near it.
local m = require('haylen.math')
local net = require('haylen.net')

local Bot = require('rules.bot')
local Command = require('rules.command')
local MatchTime = require('matches.match-time')
local Profile = require('matches.profile')
local Replica = require('matches.replica')
local World = require('rules.world')

-- A shot looks back by `mostLag` steps at most to where its pilot saw the others, a command waits for its step when it comes up to `mostEarly` steps before it, as after a moment in which the server stood still, and the host shows the planes that players fly `flightDelay` steps late, so their next place is there before it is needed. A player who connects tells who it is within `patience` steps, or makes room for others. In the arena a player whose connection was lost keeps its plane and its score for `absence` steps, while a bot flies on.
local Authority = {bytesPerStep = 600, mostLag = 45, mostEarly = 240, flightDelay = 4, patience = 600, absence = 3600}
Authority.__index = Authority

-- Takes the peer of the host, the mode and, when the host plays too, its own profile.
function Authority.new(peer, mode, profile)
    local self = setmetatable({peer = peer, mode = mode, step = 0, players = {}, strangers = {}, bots = {}, planes = {}, pilots = {}, pieces = {}, alpha = 0}, Authority)
    self.world = World.new(mode, math.random(1, 0x7FFFFFFF))
    self.time = MatchTime.new(peer, peer.localPlayer)
    self.state = net.newStateReplicator({types = Replica.types(mode), authority = true, localPlayer = profile and peer.localPlayer or nil})
    self.shared = {phase = 1, timer = 0, winner = 0, crown = 0, crownPlace = m.vec2(0, 0)}
    self.state:bind(self.state:addObject('match', {}), self.shared)
    self.rewind = function(slot, lag)
        local place = self.state:valueAt(self.planes[slot], 'place', self.step - lag)
        return place.x, place.y
    end

    if profile then
        self.slot = self:seat(peer.localPlayer, profile)
    end
    self:fillWithBots()
    return self
end

-- Plays one frame with the command of the player who hosts.
function Authority:update(dt, command)
    self:receive()
    self:dropStrangers()
    self:dropAbsent()
    if self.slot then
        self.world.planes[self.slot].command = command
    end

    self.time:advance(dt)
    while self.step < self.time.clock.step do
        self.step = self.step + 1
        self:run()
    end
    self.alpha = self.time.clock.alpha
end

function Authority:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.strangers[event.player] = self.step
        elseif event.kind == 'left' then
            self.strangers[event.player] = nil
            if event.mayReturn and self.mode == 'arena' then
                self:keepSeat(event.player)
            else
                self:leave(event.player)
            end
        elseif event.kind == 'received' and not self.time:hear(event.player, event.data) and not self:read(event.player, event.data) then
            self.strangers[event.player] = nil
            self:leave(event.player)
            self.peer:disconnect(event.player)
        end
    end
end

-- Ends the connection of every player who came and never took a seat.
function Authority:dropStrangers()
    for player, since in pairs(self.strangers) do
        if self.step - since > Authority.patience then
            self.strangers[player] = nil
            self.peer:disconnect(player)
        end
    end
end

-- The bot of a player who is away flies its plane, so it is no easy prey, and nothing goes to the player meanwhile.
function Authority:keepSeat(player)
    local seat = self.players[player]
    if seat and not seat.away then
        seat.away, seat.bot = self.step, Bot.new(seat.slot)
        self.state:removePlayer(player)
    end
end

function Authority:dropAbsent()
    for player, seat in pairs(self.players) do
        if seat.away and self.step - seat.away > Authority.absence then
            self:leave(player)
        end
    end
end

-- Reads a message of a player, and returns whether it was one of this match.
function Authority:read(player, data)
    local kind = data:sub(1, 1)
    local seat = self.players[player]
    if not seat or seat.away then
        local profile = Profile.unpack(data)
        if profile then
            self:join(player, profile)
        end
        return profile ~= nil
    elseif kind == 'S' then
        return pcall(self.state.read, self.state, player, data:sub(2))
    elseif kind == 'C' and self.mode == 'arena' then
        return self:readCommands(player, seat, data)
    end
    return false
end

-- Keeps the commands of the steps that are still to come, which a player sends several times so a lost packet loses none, and tells the player how early they came. The step that the player saw the others in tells how far its shots look back.
function Authority:readCommands(player, seat, data)
    local read, _, first, seen, commands = pcall(string.unpack, '<c1I4I4s1', data)
    if not read or #commands % Command.size ~= 0 then
        return false
    end

    local count = #commands // Command.size
    local last = first + count - 1
    for index = 1, count do
        local step = first + index - 1
        if step > self.step and step <= self.step + Authority.mostEarly then
            seat.commands[step] = Command.read(commands, index)
        end
    end

    -- A packet repeats commands that arrived before, so the oldest new one tells how early the player is.
    local heard = seat.heard or last - 1
    if last > heard then
        self.time:tellArrival(player, math.max(first, heard + 1))
        seat.heard, seat.lag = last, Authority.lag(last - seen)
    end
    return true
end

function Authority.lag(steps)
    return math.max(0, math.min(Authority.mostLag, steps))
end

-- Takes a player into the match and tells it the ID that it plays with here. A player that came back takes its plane over from the bot.
function Authority:join(player, profile)
    local kept = self.players[player]
    if kept then
        self.players[player] = Authority.newSeat(kept.slot)
    elseif not self:seat(player, profile) then
        self.peer:send(player, 'F')
        return
    end

    self.strangers[player] = nil
    self.state:addPlayer(player, {bytesPerStep = Authority.bytesPerStep})
    self.peer:send(player, string.pack('<c1I8', 'W', player))
    self:fillWithBots()
end

function Authority:leave(player)
    local seat = self.players[player]
    if seat then
        self.players[player] = nil
        if not seat.away then
            self.state:removePlayer(player)
        end
        self:removePilot(seat.slot)
        self:fillWithBots()
    end
end

-- Gives a player the first free place, or the one of a bot in a full match, and returns its slot.
function Authority:seat(player, profile)
    local slot = self:freeSlot()
    if not slot then
        slot = next(self.bots)
        if not slot then
            return nil
        end
        self:removePilot(slot)
    end

    self.players[player] = Authority.newSeat(slot)
    self:addPilot(slot, profile.name, profile.livery, player)
    return slot
end

function Authority.newSeat(slot)
    return {slot = slot, commands = {}, lag = 0}
end

function Authority:freeSlot()
    for slot = 1, World.rules(self.world).slots do
        if not self.world.planes[slot] then
            return slot
        end
    end
end

function Authority:addPilot(slot, name, livery, player)
    World.addPilot(self.world, slot, name, livery, self.mode ~= 'arena' and player ~= nil and player ~= self.peer.localPlayer)
    local plane = self.world.planes[slot]
    plane.place, plane.life, plane.seen = m.vec2(plane.x, plane.y), 0, 0
    self.planes[slot], self.pilots[slot] = self.state:addObject('plane', {owner = player}), self.state:addObject('pilot', {})
    self.state:bind(self.planes[slot], plane)
    self.state:bind(self.pilots[slot], self.world.roster[slot])
end

function Authority:removePilot(slot)
    World.removePilot(self.world, slot)
    self.state:removeObject(self.planes[slot])
    self.state:removeObject(self.pilots[slot])
    self.planes[slot], self.pilots[slot], self.bots[slot] = nil, nil, nil
end

-- Bots keep the sky busy while few players are there, and make room as more come in.
function Authority:fillWithBots()
    local count = 0
    for _ in pairs(self.world.planes) do
        count = count + 1
    end

    while count > World.rules(self.world).planes and next(self.bots) do
        self:removePilot(next(self.bots))
        count = count - 1
    end
    while count < World.rules(self.world).planes do
        local slot = self:freeSlot()
        self.bots[slot] = Bot.new(slot)
        self:addPilot(slot, Bot.names[slot], Profile.liveryOf(slot))
        count = count + 1
    end
end

-- Runs one step and sends every player what changed for it.
function Authority:run()
    self.state:update(self.step - Authority.flightDelay)
    for slot, bot in pairs(self.bots) do
        self.world.planes[slot].command = bot:think(self.world)
    end
    self:takeCommands()

    World.step(self.world, self.rewind)
    self:share()
    self.state:capture(self.step)
    for player, seat in pairs(self.players) do
        if player ~= self.peer.localPlayer and not seat.away then
            self:send(player, self.world.planes[seat.slot])
        end
    end
    if self.watcher then
        self.watcher:shared(self)
    end
end

-- Gives the planes of the players what they do in this step. In the arena that is a command, and a player whose command did not arrive in time goes on with its last one. In a squad each player flies its own plane, so only the place comes.
function Authority:takeCommands()
    for player, seat in pairs(self.players) do
        local plane = self.world.planes[seat.slot]
        if seat.away then
            plane.command, plane.step, plane.lag = seat.bot:think(self.world), self.step, 0
        elseif plane.flown then
            plane.x, plane.y = plane.place.x, plane.place.y
            plane.lag = Authority.lag(self.step - plane.seen)
        elseif player ~= self.peer.localPlayer then
            plane.command = seat.commands[self.step] or plane.command
            plane.step, plane.lag = self.step, seat.lag
            seat.commands[self.step] = nil
        end
    end
end

-- Writes the world into the values that the replicator reads.
function Authority:share()
    local world, shared = self.world, self.shared
    for _, plane in pairs(world.planes) do
        if not plane.flown then
            plane.place.x, plane.place.y = plane.x, plane.y
        end
    end

    local leader = world.planes[world.crown]
    shared.phase, shared.timer, shared.winner, shared.crown = Replica.phaseNumber(world.phase), world.timer, world.winner, world.crown
    if leader and self.step % 30 == 0 then
        shared.crownPlace = m.vec2(leader.x, leader.y)
    end
    self:sharePieces('loot', world.loot)
    self:sharePieces('balloon', world.balloons)
end

-- Keeps one object for each piece of loot and each balloon in the air. A balloon that rises somewhere else is a new one.
function Authority:sharePieces(type, list)
    local pieces, before = {}, self.pieces[type] or {}
    for _, piece in ipairs(list) do
        if piece.health ~= 0 then
            pieces[piece] = before[piece] or self:addPiece(type, piece)
            before[piece] = nil
        end
    end
    for _, object in pairs(before) do
        self.state:removeObject(object)
    end
    self.pieces[type] = pieces
end

function Authority:addPiece(type, piece)
    local object = self.state:addObject(type, {})
    piece.place = m.vec2(piece.x, piece.y)
    piece.from = piece.fromX and m.vec2(piece.fromX, piece.fromY)
    self.state:bind(object, piece)
    return object
end

-- Sends what is near the plane of a player. A squad is so small that each player receives all of it.
function Authority:send(player, plane)
    if self.mode == 'arena' then
        self.state:setViewpoint(player, plane.place)
    end

    local packet = self.state:write(player)
    while packet do
        self.peer:send(player, 'S' .. packet, {channel = 'unreliable'})
        packet = self.state:write(player)
    end
end

function Authority:close()
    self.peer:close()
end

return Authority
