-- A duel. Both players run the whole world at once, guess the commands of the other one and play the last steps again when a guess was wrong.
local log = require('haylen.log')
local net = require('haylen.net')
local snapshots = require('haylen.snapshots')
local Command = require('rules.command')
local DesyncCheck = require('matches.desync-check')
local MatchTime = require('matches.match-time')
local Profile = require('matches.profile')
local Smoothing = require('matches.smoothing')
local World = require('rules.world')

local RollbackMatch = {inputDelay = 2, maxPrediction = 8}
RollbackMatch.__index = RollbackMatch

function RollbackMatch.new(peer, profile)
    local self = setmetatable({peer = peer, profile = profile, step = 0, nextInput = 0, expected = 0, acknowledged = 0, alpha = 0}, RollbackMatch)
    self.world = World.new('duel', 1)
    self.smoothing = Smoothing.new()
    return self
end

-- Plays one frame with the command that the player holds now.
function RollbackMatch:update(dt, command)
    self:receive()
    if not self.commands or self.ended then
        return
    end

    self.smoothing:update(dt)
    self:correct()
    self.time:advance(dt)
    if self.time:isReady() then
        local last = math.min(self.time.clock.step, self.commands.unconfirmedStep + self.maxPrediction)
        while self.step < last do
            self:gather(command)
            self:run()
        end
        self.alpha = self.step < self.time.clock.step and 1 or self.time.clock.alpha
    end

    self:send()
    self.check:send(self.slots, self.commands.unconfirmedStep)
    snapshots.discard(self.commands.unconfirmedStep)
    self:compare()
end

-- Ends a match whose two sides differ, since what they show from then on is no longer the same match.
function RollbackMatch:compare()
    if self.check.desync then
        log.warning('The two sides of the duel differ since the step ' .. self.check.desync.step .. '.')
        self.ended = 'differ'
    end
end

-- Starts once the profile of the other player arrived. The lower ID takes the first place on both sides, so both build the same world.
function RollbackMatch:begin(player, profile)
    local own = self.peer.localPlayer
    self.other, self.slot, self.otherSlot = player, own < player and 1 or 2, own < player and 2 or 1
    self.slots = {[own] = self.slot, [player] = self.otherSlot}
    self.time = MatchTime.new(self.peer, math.min(own, player))
    self.check = DesyncCheck.new(self.peer, self.watcher)
    self.commands = net.newCommandHistory({players = 2, steps = 120, commandSize = Command.size})
    for slot, known in ipairs(self.slot == 1 and {self.profile, profile} or {profile, self.profile}) do
        World.addPilot(self.world, slot, known.name, known.livery)
    end
    self.part = snapshots.addTable('duel', self.world)
end

-- Gives the command to a step a little ahead, so it reaches the other player before the step runs there.
function RollbackMatch:gather(command)
    while self.nextInput <= self.step + self.inputDelay do
        self.commands:add(self.slot, self.nextInput, Command.write(command))
        self.nextInput = self.nextInput + 1
    end
end

-- Runs one step with the commands of both players, the ones that arrived and the guessed ones.
function RollbackMatch:run()
    snapshots.save(self.step)
    self.check:note(self.step)
    snapshots.setSimulating(true)
    for slot, plane in ipairs(self.world.planes) do
        local command = self.commands:get(slot, self.step)
        plane.command = #command == Command.size and Command.read(command, 1) or Command.none
    end
    World.step(self.world)
    snapshots.setSimulating(false)
    self.step = self.step + 1
end

-- Plays the steps again from the first one that ran with a wrong guess.
function RollbackMatch:correct()
    local mismatch = self.commands:takeMismatch()
    if not mismatch then
        return
    end

    if self.watcher then
        self.watcher:corrected()
    end
    local present, shown = self.step, {}
    for slot, plane in ipairs(self.world.planes) do
        shown[slot] = {x = plane.x, y = plane.y}
    end

    self.step = mismatch
    snapshots.restore(mismatch)
    snapshots.setResimulating(true)
    while self.step < present do
        self:run()
    end
    snapshots.setResimulating(false)
    for slot, place in ipairs(shown) do
        self.smoothing:note(slot, place.x, place.y, self.world.planes[slot])
    end
end

-- Sends every command that the other player has not confirmed, so a lost packet needs no answer.
function RollbackMatch:send()
    local texts = {}
    for step = self.acknowledged, self.nextInput - 1 do
        texts[#texts + 1] = self.commands:get(self.slot, step)
    end
    local packet = string.pack('<c1I4I4s2', 'C', self.expected, self.acknowledged, table.concat(texts))
    self.peer:send(self.other, packet, {channel = 'unreliable'})
end

function RollbackMatch:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.peer:send(event.player, Profile.pack(self.profile))
        elseif event.kind == 'left' then
            -- A pilot who left before the duel began makes room for the next one.
            self.ended = self.ended or event.player == self.other and 'left' or nil
        elseif not self.ended and not self:read(event.player, event.data) then
            self.ended = 'damaged'
            self.peer:disconnect(event.player)
        end
    end
end

-- Reads a message of the other player, and returns whether it was one of this match. A message that overtook the profile comes again, so it counts for nothing.
function RollbackMatch:read(player, data)
    if self.commands then
        return self.time:hear(player, data) or self.check:hear(player, data) or self:take(data)
    elseif data:sub(1, 1) ~= 'N' then
        return true
    end

    local profile = Profile.unpack(data)
    if profile then
        self:begin(player, profile)
    end
    return profile ~= nil
end

-- Keeps the commands that come next, notes how many of the own ones arrived there, and returns whether the message held commands.
function RollbackMatch:take(data)
    local read, kind, acknowledged, first, commands = pcall(string.unpack, '<c1I4I4s2', data)
    if not read or kind ~= 'C' or #commands % Command.size ~= 0 then
        return false
    end

    self.acknowledged = math.max(self.acknowledged, math.min(acknowledged, self.nextInput))
    for index = 1, #commands // Command.size do
        local step = first + index - 1
        if step == self.expected and step <= self.step + 60 then
            self.commands:add(self.otherSlot, step, Command.write(Command.read(commands, index)))
            self.expected = step + 1
        end
    end
    return true
end

-- Leaves the match and takes its state out of the snapshots, so another match can start in the same run of the app.
function RollbackMatch:close()
    self.peer:close()
    if self.part then
        self.part:disconnect()
        snapshots.discard(self.step)
    end
end

return RollbackMatch
