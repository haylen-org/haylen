-- A player of a party. It sends the command that it holds and shows what the host shares, a moment in the past so the riders move without a pause.
local net = require('haylen.net')
local MatchTime = require('matches.match-time')
local Modes = require('rules.modes')
local Profile = require('matches.profile')
local Replica = require('matches.replica')

local Mirror = {mode = 'party', viewDelay = 6}
Mirror.__index = Mirror

function Mirror.new(peer, profile)
    return setmetatable(Mirror.newState(peer, profile, Mirror.mode), Mirror)
end

function Mirror.newState(peer, profile, mode)
    local world = {mode = mode, radius = Modes[mode].radius, phase = 'play', timer = 0, winner = 0, riders = {}, stars = {}}
    return {peer = peer, profile = profile, world = world, step = 0, objects = {}, alpha = 1}
end

function Mirror:update(dt, command)
    self:receive()
    if not self.state then
        return
    end

    self.time:advance(dt)
    if self.time:isReady() then
        self:play(dt, command)
    end
end

function Mirror:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.host = event.player
            self.peer:send(event.player, Profile.pack(self.profile))
        elseif event.kind == 'left' then
            self.host, self.ended = nil, self.ended or 'left'
        else
            self:take(event.player, event.data)
        end
    end
end

-- Ends the match of a host that sends anything else than the messages of the match, since the host is another player, whose app may be damaged or changed.
function Mirror:take(player, data)
    if not self.ended and not self:read(player, data) then
        self.ended = 'damaged'
        self.peer:disconnect(player)
    end
end

-- Reads a message of the host, and returns whether it was one of this match. A state that overtook the welcome comes again, so it counts for nothing.
function Mirror:read(player, data)
    local kind = data:sub(1, 1)
    if data == 'F' then
        self.ended = 'full'
        return true
    elseif kind == 'W' then
        return self:welcome(data)
    elseif kind == 'S' then
        return not self.state or self:readState(player, data:sub(2))
    end
    return self.state ~= nil and self.time:hear(player, data)
end

function Mirror:readState(player, packet)
    local read = pcall(self.state.read, self.state, player, packet)
    if read and self.watcher then
        self.watcher:heard(self)
    end
    return read
end

function Mirror:welcome(data)
    local player = #data == 9 and string.unpack('<i8', data, 2) or 0
    if self.state or player <= 0 then
        return false
    end

    self:begin(player)
    return true
end

-- Starts once the host told the ID that this player has in the match.
function Mirror:begin(player)
    self.player = player
    self.time = MatchTime.new(self.peer, self.host, {minInputDelay = 2, maxInputDelay = 30})
    self.state = net.newStateReplicator({types = Replica.types(self.world.mode), localPlayer = player})
    self.state:addPlayer(self.host)
end

function Mirror:play(_, command)
    self:show()
    if self.step >= self.time.clock.step then
        return
    end

    self.step = self.time.clock.step
    if self.own then
        self.own.command = command
    end
    self:send()
end

-- Sends what this player writes and which states arrived.
function Mirror:send()
    if not self.host then
        return
    end

    self.state:capture(self.step)
    local packet = self.state:write(self.host)
    while packet do
        self.peer:send(self.host, 'S' .. packet, {channel = 'unreliable'})
        packet = self.state:write(self.host)
    end
end

function Mirror:show()
    for _, event in ipairs(self.state:update(self.time.clock.preciseStep - self.viewDelay)) do
        if event.kind == 'created' then
            self:add(event.object, event.type)
        elseif event.kind == 'removed' then
            self:remove(event.object)
        end
    end

    if self.match then
        self.world.phase, self.world.timer, self.world.winner = Replica.phases[self.match.phase], self.match.timer, self.match.winner
    end
end

function Mirror:add(object, type)
    local record = self:record(object, type)
    self.objects[object] = {type = type, record = record}
    if type == 'match' then
        self.match = record
    elseif type == 'star' then
        self.world.stars[record.slot] = record
    else
        self.world.riders[record.slot] = record
        if self.state:owner(object) == self.player then
            self.own, self.ownObject, self.slot = record, object, record.slot
        end
    end
    self:bind(object, record)
end

function Mirror:remove(object)
    local entry = self.objects[object]
    self.objects[object] = nil
    if entry.type == 'rider' and self.world.riders[entry.record.slot] == entry.record then
        self.world.riders[entry.record.slot] = nil
    end
end

-- Returns a table with the values of every field that this player receives.
function Mirror:record(object, type)
    local record = {vx = 0, vy = 0, command = 0}
    for _, field in ipairs(Replica[type]) do
        record[field.name] = self.state:value(object, field.name)
    end
    return record
end

function Mirror:bind(object, record)
    self.state:bind(object, record)
end

function Mirror:close()
    self.peer:close()
end

return Mirror
