-- Plays a match by itself and writes what this device saw to the log, one line of JSON for each fact, so `tools/check-matches.py` compares the devices of a match with each other. Only the launch argument `--check` loads it.
local haylen = require('haylen')
local json = require('json')
local log = require('haylen.log')
local net = require('haylen.net')

local Bot = require('rules.bot')
local Command = require('rules.command')
local Plane = require('rules.plane')
local Ranks = require('rules.ranks')
local Replica = require('matches.replica')

-- The states of the planes go to the log every `stateSteps`, and the way of a plane that a player predicts in pieces of `trackSteps`.
local MatchCheck = {mark = 'Match check: ', stateSteps = 30, trackSteps = 60, edge = 0.2}
MatchCheck.__index = MatchCheck

-- Takes the seconds to play, the way into the match, the network to simulate and the seconds after which a host leaves its friends. Only a player who joins simulates a network, since each side adds its own to the same connection.
function MatchCheck.new(way, seconds, network, leave)
    if network and way ~= 'host' and way ~= 'server' then
        net.setConditions(network)
    end
    return setmetatable({way = way, seconds = seconds, leave = leave, time = 0, corrections = 0, logged = {}, tracks = {}, copies = {}}, MatchCheck)
end

function MatchCheck.write(kind, fact)
    fact.kind = kind
    log.info(MatchCheck.mark .. json.encode(fact))
end

-- Follows the match of a player in every frame, which its entry holds or, in practice, its scene, until its seconds are over. A player who hosts plays on until the other one leaves a duel or the script ends its squad.
function MatchCheck:update(dt, entry)
    local match = entry.match
    if self.finished then
        return
    end

    if not self.code and self.way == 'host' and entry:code() then
        self.code = entry:code()
        MatchCheck.write('code', {code = self.code})
    end
    if match then
        self:follow(match)
    end

    if entry.failure then
        self:finish(self.way == 'host' and entry.failure == 'left' and self.time > 0, entry.failure)
    elseif self:isPlaying(match) then
        self.time = self.time + dt
        if self.leave and self.time >= self.leave then
            self:leaveFriends(entry)
        elseif self.way ~= 'host' and self.time >= self.seconds then
            self:finish(true)
        end
    end
end

-- Watches the match, and tells the log when it is another one than before, such as after a host left, and whether this player hosts it.
function MatchCheck:follow(match)
    if match ~= self.match then
        self.match, self.logged, self.bot = match, {}, nil
        MatchCheck.write('match', {hosts = match.players ~= nil})
    end
    match.watcher = self
end

-- Leaves as a pilot does who presses the button, back to the menu, where the app stays until the script ends it.
function MatchCheck:leaveFriends(entry)
    self.finished = true
    self:report(true)
    entry.owner:leave()
end

-- Tells whether the player flies together with another one.
function MatchCheck:isPlaying(match)
    if not match or not match.slot or not match.world.planes[match.slot] then
        return false
    end

    local others = 0
    for player in pairs(match.players or {}) do
        others = others + (player ~= match.peer.localPlayer and 1 or 0)
    end
    return self.way ~= 'host' or match.players == nil or others > 0
end

-- The plane of the player flies as a bot does.
function MatchCheck:command(match)
    if not match or not match.slot or not match.world.planes[match.slot] then
        return Command.none
    end

    self.bot = self.bot or Bot.new(match.slot)
    return self.bot:think(match.world)
end

function MatchCheck:finish(passed, reason)
    self.finished = true
    self:report(passed, reason)
    haylen.quit({status = passed and 0 or 1})
end

function MatchCheck:report(passed, reason)
    MatchCheck.write('done', {passed = passed, reason = reason, seconds = math.floor(self.time), corrections = self.corrections, platform = haylen.platform, network = net.conditions()})
end

-- Hears the state of a step of a duel that no command changes any more.
function MatchCheck.confirmed(_, step, hash)
    MatchCheck.write('hash', {step = step, hash = tostring(hash)})
end

-- Hears that a duel played steps again.
function MatchCheck:corrected()
    self.corrections = self.corrections + 1
end

-- Hears that the host of a match ran a step and shares it.
function MatchCheck:shared(match)
    if match.step % MatchCheck.stateSteps == 0 then
        local planes = {}
        for slot, object in pairs(match.planes) do
            planes[tostring(object)] = MatchCheck.read(function(field)
                return match.world.planes[slot][field]
            end)
        end
        MatchCheck.write('state', {step = match.step, planes = planes})
    end

    if match.mode == 'arena' then
        for _, seat in pairs(match.players) do
            self:trackPlane(match, match.world.planes[seat.slot], match.planes[seat.slot])
        end
    end
end

-- Hears that a state of the host arrived, and writes the planes whose newest state is one of the steps that the host writes too. A player who flies its own plane hears nothing new about its place, so that one stays out.
function MatchCheck:heard(match)
    local steps = {}
    for object, entry in pairs(match.objects) do
        local newest = entry.type == 'plane' and not (match.fate and object == match.ownObject) and match.state:newestStep(object)
        if newest and newest % MatchCheck.stateSteps == 0 and self.logged[object] ~= newest then
            self.logged[object], steps[newest] = newest, steps[newest] or {}
            steps[newest][tostring(object)] = MatchCheck.read(function(field)
                return match.state:newestValue(object, field)
            end)
        end
    end
    for step, planes in pairs(steps) do
        MatchCheck.write('state', {step = step, planes = planes})
    end
end

function MatchCheck.read(value)
    local place = value('place')
    local values = {x = MatchCheck.round(place.x), y = MatchCheck.round(place.y)}
    for _, list in ipairs({Replica.fate, Replica.flight}) do
        for _, field in ipairs(list) do
            if field.name ~= 'place' and field.audience ~= 'owner' then
                values[field.name] = value(field.name)
            end
        end
    end
    return values
end

-- Hears that a player of the arena ran a step of its own plane for the first time. The step is `known` up to the newest state of the server that the player started from.
function MatchCheck:predicted(match)
    self.inputRise = match.time.clock.inputRise
    self:track(match.ownObject, match.step, match.own, match.commands[match.step], 'known', match.confirmed)
end

-- Follows the plane of a player on the server. A step is `pushed` when the rules of the plane alone do not tell where it goes: it was shot down, it started a new life, or it flies so near to the storm that the exact numbers of the server decide whether it turns back.
function MatchCheck:trackPlane(match, plane, object)
    local copy, radius = self.copies[object], match.world.radius
    local pushed = copy == nil
    if copy then
        pushed = math.abs(math.sqrt(copy.x * copy.x + copy.y * copy.y) - radius) < MatchCheck.edge
        Plane.step(copy, plane.command, radius, Ranks.of(match.world.roster[plane.slot].score))
    end

    local own = {power = plane.power}
    for _, field in ipairs(Plane.moving) do
        pushed = pushed or (field ~= 'pause' and field ~= 'shots' and copy[field] ~= plane[field])
        own[field] = plane[field]
    end
    self.copies[object] = own
    self:track(object, match.step, plane, plane.command, 'pushed', pushed and 1 or 0)
end

-- Collects a piece of the way of a plane with one more value of each step, and writes it once it is long enough or the steps jump.
function MatchCheck:track(object, step, plane, command, name, value)
    local track = self.tracks[object]
    if track and (step ~= track.first + #track.x or #track.x == MatchCheck.trackSteps) then
        track.object, track.roundTrip, track.inputRise = object, self:roundTrip(), self.inputRise
        MatchCheck.write('track', track)
        track = nil
    end

    track = track or {first = step, x = {}, y = {}, commands = {}, [name] = {}}
    self.tracks[object] = track
    local index = #track.x + 1
    track.x[index], track.y[index] = MatchCheck.round(plane.x), MatchCheck.round(plane.y)
    track.commands[index], track[name][index] = command, value
end

function MatchCheck.round(value)
    return math.floor(value * 1000 + 0.5) / 1000
end

-- The seconds of the round trip to the server, with the simulated ones, as a player measures them.
function MatchCheck:roundTrip()
    local connection = self.way ~= 'server' and net.connections()[1]
    return connection and connection.roundTrip or nil
end

return MatchCheck
