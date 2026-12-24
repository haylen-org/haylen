-- A player of the arena. Its own rider answers at once, since it runs the rules ahead of the server, and every state of the server corrects it.
local Mirror = require('matches.mirror')
local Replica = require('matches.replica')
local Rider = require('rules.rider')
local Smoothing = require('matches.smoothing')

local Prediction = setmetatable({mode = 'arena', margin = 2}, {__index = Mirror})
Prediction.__index = Prediction

function Prediction.new(peer, profile)
    local self = setmetatable(Mirror.newState(peer, profile, Prediction.mode), Prediction)
    self.smoothing, self.commands, self.confirmed = Smoothing.new(), {}, 0
    return self
end

-- A command leaves so early that it reaches the server before the server runs its step, with a margin for the frame that it waits for on both sides. A step that the newest state of the server already holds moves nothing here, as in the first moments of a match, and a step beyond the time of the frame, which a late command adds, glides in like a correction.
function Prediction:play(dt, command)
    local target = self.time.clock.inputStep + self.margin
    local owed = math.ceil(dt * self.time.clock.stepRate) + 1
    self:show()
    self.smoothing:update(dt)
    self:correct()

    local from = self.step
    self.step = math.max(self.step, target - 30)
    while self.step < target do
        self.step = self.step + 1
        self.commands[self.step] = command
        if self.own and self.step > self.confirmed then
            local x, y = self.own.x, self.own.y
            self:move(command)
            if target - self.step >= owed then
                self.smoothing:note(self.own.slot, x, y, self.own)
            end
            if self.watcher then
                self.watcher:predicted(self)
            end
        end
    end

    self.alpha = self.time.clock.alpha
    if self.step > from and self.host then
        self:sendCommands()
        self:send()
    end
end

-- Runs one step of the own rider alone. What the others do to it only the server knows.
function Prediction:move(command)
    Rider.step(self.own, command)
    Rider.fall(self.own, self.world.radius)
end

-- Takes the newest state of the server for the own rider, and runs the commands again that the server has not run yet.
function Prediction:correct()
    local confirmed = self.own and self.state:newestStep(self.ownObject)
    if not confirmed or confirmed <= self.confirmed then
        return
    end

    local own, x, y = self.own, self.own.x, self.own.y
    self.confirmed = confirmed
    for _, field in ipairs(Rider.moving) do
        own[field] = self.state:newestValue(self.ownObject, field)
    end
    for step in pairs(self.commands) do
        if step <= confirmed then
            self.commands[step] = nil
        end
    end
    for step = confirmed + 1, self.step do
        self:move(self.commands[step] or 0)
    end
    self.smoothing:note(own.slot, x, y, own)
end

-- Sends the last commands again with the new one, so one lost packet loses none of them.
function Prediction:sendCommands()
    local first, bytes = math.max(1, self.step - 9), {}
    for step = first, self.step do
        bytes[#bytes + 1] = string.char(self.commands[step] or 0)
    end
    self.peer:send(self.host, string.pack('<c1I4s1', 'C', first, table.concat(bytes)), {channel = 'unreliable'})
end

function Prediction:record(object, type)
    local record = Mirror.record(self, object, type)
    if type == 'rider' and self.state:owner(object) == self.player then
        for _, field in ipairs(Replica.prediction) do
            record[field.name] = self.state:value(object, field.name)
        end
    end
    return record
end

-- The replicator moves everything but the own rider, whose movement this player predicts.
function Prediction:bind(object, record)
    if record ~= self.own then
        self.state:bind(object, record)
        return
    end

    local predicted, fields = {step = true}, {}
    for _, field in ipairs(Rider.moving) do
        predicted[field] = true
    end
    for _, field in ipairs(Replica.rider) do
        if not predicted[field.name] then
            fields[#fields + 1] = field.name
        end
    end
    self.state:bind(object, record, fields)
end

return Prediction
