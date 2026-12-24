-- The player of the prediction test. It runs its own commands at once, some steps ahead of the server, and starts again from every state that the server confirms with the commands that the server has not run yet.
local haylen = require('haylen')
local net = require('haylen.net')

local PredictionServer = require('categories.network.prediction-server')

local PredictionPlayer = haylen.class('PredictionPlayer')

-- A command leaves this many steps earlier than the clock asks for, since it also waits for a frame on both machines.
PredictionPlayer.margin = 3
PredictionPlayer.repeated = 10
-- A correction closes this share of its way in each sixtieth of a second, so the disc glides to its place.
PredictionPlayer.glide = 0.14

function PredictionPlayer:init(peer)
    self.peer, self.commands = peer, {}
    self.step, self.sent, self.confirmed, self.nextPing = 0, 0, 0, 0
    self.corrections, self.correction, self.offset = 0, 0, {x = 0, y = 0}
    self.clock = net.newMatchClock({minInputDelay = 1, maxInputDelay = 40})
end

function PredictionPlayer:update(dt, buttons)
    self:receive()
    if not self.server then
        return
    end

    self.clock:advance(dt)
    self:ping()
    if self.clock.synced then
        self:correct()
        self:predict(dt, buttons)
        self:send()
    end

    local share = (1 - PredictionPlayer.glide) ^ (dt * 60)
    self.offset.x, self.offset.y = self.offset.x * share, self.offset.y * share
end

-- Asks the server for its step four times a second, which the clock follows.
function PredictionPlayer:ping()
    if self.clock.time >= self.nextPing then
        self.nextPing = self.clock.time + 0.25
        self.peer:send(self.server, 'P' .. string.pack('<d', self.clock.time), {channel = 'unreliable'})
    end
end

function PredictionPlayer:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.server = event.player
            self.state = net.newStateReplicator({types = PredictionServer.types, localPlayer = self.peer.localPlayer})
            self.state:addPlayer(event.player)
        elseif event.kind == 'received' and event.data:sub(1, 1) == 'P' then
            self.clock:addSample(string.unpack('<dd', event.data, 2))
        elseif event.kind == 'received' and event.data:sub(1, 1) == 'M' then
            self.clock:addArrival((string.unpack('<b', event.data, 2)))
        elseif event.kind == 'received' then
            self.state:read(event.player, event.data:sub(2))
        end
    end
end

-- Runs the commands of the steps that begin now, so each one reaches the server before the server runs its step. The steps beyond the time of the frame, which a late command adds, glide in like a correction.
function PredictionPlayer:predict(dt, buttons)
    local target = self.clock.inputStep + PredictionPlayer.margin
    local owed = math.ceil(dt * self.clock.stepRate) + 1
    self.step = math.max(self.step, target - 60)
    while self.step < target do
        self.step = self.step + 1
        self.commands[self.step] = buttons
        if self.place then
            local x, y = self.place.x, self.place.y
            PredictionServer.walk(self.place, buttons)
            if target - self.step >= owed then
                self.offset.x, self.offset.y = self.offset.x + x - self.place.x, self.offset.y + y - self.place.y
            end
        end
    end
end

-- Takes the newest state of the server and runs the commands again that the server had not run in it. The disc keeps the place that the screen shows and glides from there.
function PredictionPlayer:correct()
    for _, event in ipairs(self.state:update(self.clock.preciseStep)) do
        if event.kind == 'created' then
            self.object = event.object
        end
    end
    local confirmed = self.object and self.state:newestStep(self.object)
    if not confirmed or confirmed <= self.confirmed then
        return
    end

    self.confirmed = confirmed
    self.ghost = {x = self.state:newestValue(self.object, 'x'), y = self.state:newestValue(self.object, 'y')}
    local place = {x = self.ghost.x, y = self.ghost.y}
    for step = confirmed + 1, self.step do
        PredictionServer.walk(place, self.commands[step] or 0)
    end
    for step in pairs(self.commands) do
        if step <= confirmed then
            self.commands[step] = nil
        end
    end

    local guessed = self.place or place
    local x, y = guessed.x - place.x, guessed.y - place.y
    if x ~= 0 or y ~= 0 then
        self.corrections, self.correction = self.corrections + 1, math.max(math.abs(x), math.abs(y))
        self.offset.x, self.offset.y = self.offset.x + x, self.offset.y + y
    end
    self.place = place
end

-- Sends the last commands with the new one, so one lost packet loses none of them.
function PredictionPlayer:send()
    if self.step == self.sent then
        return
    end

    self.sent = self.step
    local first, bytes = math.max(1, self.step - PredictionPlayer.repeated + 1), {}
    for step = first, self.step do
        bytes[#bytes + 1] = string.char(self.commands[step] or 0)
    end
    self.peer:send(self.server, 'C' .. string.pack('<I4s1', first, table.concat(bytes)), {channel = 'unreliable'})

    self.state:capture(self.step)
    local packet = self.state:write(self.server)
    while packet do
        self.peer:send(self.server, 'S' .. packet, {channel = 'unreliable'})
        packet = self.state:write(self.server)
    end
end

-- Where the screen shows the disc: where the own commands bring it, or, without prediction, where the server last confirmed it.
function PredictionPlayer:shown(predicts)
    if not predicts then
        return self.ghost
    end
    return self.place and {x = self.place.x + self.offset.x, y = self.place.y + self.offset.y}
end

return PredictionPlayer
