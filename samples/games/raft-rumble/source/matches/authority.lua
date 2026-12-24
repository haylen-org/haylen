-- The host of a match, a player of a party or the server of the arena. It runs the only true world, takes the commands of the players and shares what happened.
local net = require('haylen.net')
local Bot = require('rules.bot')
local MatchTime = require('matches.match-time')
local Profile = require('matches.profile')
local Replica = require('matches.replica')
local World = require('rules.world')

local Authority = {bytesPerStep = 500}
Authority.__index = Authority

-- Takes the peer of the host, the mode and, when the host plays too, its own profile.
function Authority.new(peer, mode, profile)
    local self = setmetatable({peer = peer, mode = mode, step = 0, players = {}, bots = {}, objects = {}, alpha = 0}, Authority)
    self.world = World.new(mode, math.random(1, 0x7FFFFFFF))
    self.time = MatchTime.new(peer, peer.localPlayer)
    self.state = net.newStateReplicator({types = Replica.types(mode), authority = true, localPlayer = profile and peer.localPlayer or nil})
    self.shared = {phase = 1, timer = 0, winner = 0}
    self.state:bind(self.state:addObject('match', {}), self.shared)
    for slot, star in ipairs(self.world.stars) do
        star.slot = slot
        self.state:bind(self.state:addObject('star', {}), star)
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
    if self.slot then
        self.world.riders[self.slot].command = command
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
        if event.kind == 'left' then
            self:leave(event.player)
        elseif event.kind == 'received' and not self.time:hear(event.player, event.data) and not self:read(event.player, event.data) then
            self:leave(event.player)
            self.peer:disconnect(event.player)
        end
    end
end

-- Reads a message of a player, and returns whether it was one of this match.
function Authority:read(player, data)
    local kind = data:sub(1, 1)
    local seat = self.players[player]
    if not seat then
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

-- Keeps the commands of the steps that are still to come, which a player sends several times so a lost packet loses none, and tells the player how early they came.
function Authority:readCommands(player, seat, data)
    local read, _, first, commands = pcall(string.unpack, '<c1I4s1', data)
    if not read then
        return false
    end

    local last = first + #commands - 1
    for index = 1, #commands do
        local step = first + index - 1
        if step > self.step and step <= self.step + 60 then
            seat.commands[step] = commands:byte(index) & 127
        end
    end

    -- A packet repeats commands that arrived before, so the oldest new one tells how early the player is.
    local heard = seat.heard or last - 1
    if last > heard then
        self.time:tellArrival(player, math.max(first, heard + 1))
        seat.heard = last
    end
    return true
end

-- Takes a player into the match and tells it the ID that it plays with here.
function Authority:join(player, profile)
    if not self:seat(player, profile) then
        self.peer:send(player, 'F')
        return
    end

    self.state:addPlayer(player, {bytesPerStep = Authority.bytesPerStep})
    self.peer:send(player, string.pack('<c1I8', 'W', player))
    self:fillWithBots()
end

function Authority:leave(player)
    local seat = self.players[player]
    if seat then
        self.players[player] = nil
        self.state:removePlayer(player)
        self:removeRider(seat.slot)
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
        self:removeRider(slot)
    end

    self.players[player] = {slot = slot, commands = {}}
    self:addRider(slot, profile, player)
    return slot
end

function Authority:freeSlot()
    for slot = 1, World.rules(self.world).slots do
        if not self.world.riders[slot] then
            return slot
        end
    end
end

function Authority:addRider(slot, profile, player)
    local rider = World.addRider(self.world, slot)
    rider.name, rider.skin = profile.name, profile.skin
    self.objects[slot] = self.state:addObject('rider', {owner = player})
    self.state:bind(self.objects[slot], rider)
end

function Authority:removeRider(slot)
    World.removeRider(self.world, slot)
    self.state:removeObject(self.objects[slot])
    self.objects[slot], self.bots[slot] = nil, nil
end

-- Bots keep the raft busy while few players are there, and make room as more come in.
function Authority:fillWithBots()
    local count = 0
    for _ in pairs(self.world.riders) do
        count = count + 1
    end

    while count > World.rules(self.world).riders and next(self.bots) do
        self:removeRider(next(self.bots))
        count = count - 1
    end
    while count < World.rules(self.world).riders do
        local slot = self:freeSlot()
        self.bots[slot] = Bot.new(slot)
        self:addRider(slot, {name = Bot.names[slot], skin = 1 + slot % Profile.skins})
        count = count + 1
    end
end

-- Runs one step and sends every player what changed for it.
function Authority:run()
    self.state:update(self.step)
    for slot, bot in pairs(self.bots) do
        self.world.riders[slot].command = bot:think(self.world)
    end
    if self.mode == 'arena' then
        self:takeCommands()
    end

    World.step(self.world)
    self.shared.phase, self.shared.timer, self.shared.winner = Replica.phaseNumber(self.world.phase), self.world.timer, self.world.winner
    self.state:capture(self.step)
    for player in pairs(self.players) do
        if player ~= self.peer.localPlayer then
            self:send(player)
        end
    end
    if self.watcher then
        self.watcher:shared(self)
    end
end

-- Gives every player the command of this step. A player whose command did not arrive in time goes on with its last one.
function Authority:takeCommands()
    for _, seat in pairs(self.players) do
        local rider = self.world.riders[seat.slot]
        rider.command = seat.commands[self.step] or rider.command
        rider.step = self.step
        seat.commands[self.step] = nil
    end
end

function Authority:send(player)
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
