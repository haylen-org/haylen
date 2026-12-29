-- A player of a squad. It flies its own plane, whose place it writes itself, and shows everything else as the host shares it, a moment in the past so the planes move without a pause. When the connection is lost, the match stands still for `patience` seconds until the player is back, and then `next` is the match that goes on.
local m = require('haylen.math')
local net = require('haylen.net')

local Command = require('rules.command')
local MatchTime = require('matches.match-time')
local Modes = require('rules.modes')
local Plane = require('rules.plane')
local Profile = require('matches.profile')
local Ranks = require('rules.ranks')
local Replica = require('matches.replica')
local Sky = require('rules.sky')

local Mirror = {mode = 'squad', patience = 60}
Mirror.__index = Mirror

function Mirror.new(peer, profile)
    return setmetatable(Mirror.newState(peer, profile, Mirror.mode), Mirror)
end

function Mirror.newState(peer, profile, mode)
    local world = {mode = mode, radius = Modes[mode].radius, phase = 'play', timer = 0, winner = 0, crown = 0, planes = {}, roster = {}, loot = {}, balloons = {}}
    return {peer = peer, profile = profile, world = world, step = 0, objects = {}, alpha = 1}
end

function Mirror:update(dt, command)
    if self.next then
        self.next:update(dt, command)
        self.ended = self.next.ended
        return
    end

    self:receive()
    if self.away then
        self.away = self.away + dt
        self.ended = self.ended or (self.away > Mirror.patience and 'left' or nil)
    end
    if self.away or not self.state then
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
            self:follow().host = event.player
            self.peer:send(event.player, Profile.pack(self.profile))
        elseif event.kind == 'left' and event.mayReturn then
            self.away, self.host = 0, nil
        elseif event.kind == 'left' then
            self.ended = self.ended or (self.host and 'left' or 'server')
            self.host = nil
        else
            (self.next or self):take(event.player, event.data)
        end
    end
end

-- Returns the match that a join belongs to: this one, or after a lost connection a new one with the same players, since what was on its way is gone and the host sends everything again.
function Mirror:follow()
    if self.away then
        self.next = getmetatable(self).new(self.peer, self.profile)
        self.next.watcher = self.watcher
    end
    return self.next or self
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

-- Flies the own plane by the steps of the clock, which nobody corrects, and shows it between the last two of them.
function Mirror:play(_, command)
    self:show()
    local from, target = self.step, self.time.clock.step
    self.step = math.max(self.step, target - 8)
    while self.step < target do
        self.step = self.step + 1
        if self.own then
            self:fly(command)
        end
    end

    self.alpha = self.time.clock.alpha
    if self.step > from and self.host then
        self:send()
    end
end

function Mirror:fly(command)
    local own, fate, pilot = self.own, self.fate, self.world.roster[self.slot]
    if own.life ~= fate.lives then
        self:launch(own, fate.lives)
    end

    if self.world.phase ~= 'play' then
        command = command & ~Command.fireBit
    end
    Plane.step(own, command, self.world.radius, pilot and Ranks.of(pilot.score) or 1)
    own.place.x, own.place.y, own.seen = own.x, own.y, self:seenStep()
end

-- Starts the life that the host counted, at the place that both sides know. The plane flies at once, while the host still waits to hear of it.
function Mirror:launch(own, life)
    local x, y, angle = Sky.start(Modes[self.world.mode], own.slot, life)
    Plane.launch(own, x, y, angle, self.fate.health)
    own.life, self.launched = life, true
end

-- Returns the step of the host that the screen shows, which its shots look back to.
function Mirror:seenStep()
    return math.floor(self.time.clock.viewStep)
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
    for _, event in ipairs(self.state:update(self.time.clock.viewStep)) do
        if event.kind == 'created' then
            self:add(event.object, event.type)
        elseif event.kind == 'removed' then
            self:remove(event.object)
        end
    end

    for _, plane in pairs(self.world.planes) do
        if plane ~= self.own then
            plane.x, plane.y = plane.place.x, plane.place.y
        end
    end
    if self.own then
        self:takeFate()
    end
    if self.match then
        local world, match = self.world, self.match
        world.phase, world.timer, world.winner, world.crown = Replica.phases[match.phase], match.timer, match.winner, match.crown
        world.crownX, world.crownY = match.crownPlace.x, match.crownPlace.y
    end
end

-- Takes over what the host decided about the own plane. A plane that just started a new life keeps flying until the host heard of it.
function Mirror:takeFate()
    local own, fate = self.own, self.fate
    for _, field in ipairs(Replica.fate) do
        own[field.name] = fate[field.name]
    end
    self.launched = self.launched and fate.fallen > 0
    if self.launched then
        own.fallen = 0
    end
end

function Mirror:add(object, type)
    local record = self:record(object, Replica.fieldsOf(self.world.mode, type))
    self.objects[object] = {type = type, record = record}
    if type == 'match' then
        self.match = record
        self.state:bind(object, record)
    elseif type == 'pilot' then
        self.world.roster[record.slot] = record
        self.state:bind(object, record)
    elseif type == 'plane' then
        self:addPlane(object, record)
    else
        record.x, record.y = record.place.x, record.place.y
        if type == 'loot' then
            record.fromX, record.fromY = record.from.x, record.from.y
        end
        self.world[type == 'loot' and 'loot' or 'balloons'][object] = record
        self.state:bind(object, record)
    end
end

function Mirror:addPlane(object, record)
    record.x, record.y, record.replicated = record.place.x, record.place.y, true
    self.world.planes[record.slot] = record
    if self.state:owner(object) == self.player then
        record.replicated = false
        self.ownObject, self.slot = object, record.slot
        self:takeOwn(object, record)
    else
        self.state:bind(object, record)
    end
end

-- The player writes the flight of its plane from one table, and the host writes its fate into another one.
function Mirror:takeOwn(object, record)
    local own, writes, fates = Plane.new(record.slot), {}, {}
    own.place, own.life, own.seen = m.vec2(0, 0), 0, 0
    for _, list in ipairs({Replica.flight, Replica.ownership}) do
        for _, field in ipairs(list) do
            writes[#writes + 1] = field.name
        end
    end
    for _, field in ipairs(Replica.fate) do
        fates[#fates + 1] = field.name
    end

    self.own, self.fate, self.world.planes[record.slot] = own, record, own
    self.state:bind(object, own, writes)
    self.state:bind(object, record, fates)
end

function Mirror:remove(object)
    local entry = self.objects[object]
    self.objects[object] = nil
    if entry.type == 'loot' or entry.type == 'balloon' then
        self.world[entry.type == 'loot' and 'loot' or 'balloons'][object] = nil
        return
    end

    local list = entry.type == 'plane' and self.world.planes or self.world.roster
    if list[entry.record.slot] == entry.record then
        list[entry.record.slot] = nil
    end
end

-- Returns a table with the values of every field that this player receives.
function Mirror:record(object, fields)
    local record = {}
    for _, field in ipairs(fields) do
        record[field.name] = self.state:value(object, field.name)
    end
    return record
end

function Mirror:close()
    self.peer:close()
end

return Mirror
