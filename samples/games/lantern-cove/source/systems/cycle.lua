-- The day of the cove: its phases, how far each one went and the count of the days.
local haylen = require('haylen')

local config = require('config')

local Cycle = haylen.class('Cycle')

Cycle.phases = {'dawn', 'day', 'dusk', 'night'}

function Cycle:init()
    self:restart()
end

function Cycle:restart()
    self.day = 1
    self:begin('day')
    self.time = config.day.start
end

function Cycle:begin(phase)
    self.phase = phase
    self.time = 0
end

function Cycle:isNight()
    return self.phase == 'night'
end

-- The share of the phase that went by, from 0 to 1.
function Cycle:progress()
    return self.time / config.day[self.phase]
end

function Cycle:secondsLeft()
    return config.day[self.phase] - self.time
end

function Cycle.after(phase)
    for index, name in ipairs(Cycle.phases) do
        if name == phase then
            return Cycle.phases[index % #Cycle.phases + 1]
        end
    end
end

-- Returns the phase that begins in this update, or `nil`. A new day counts from its dawn.
function Cycle:update(dt)
    self.time = self.time + dt
    if self:progress() < 1 then
        return nil
    end
    self:begin(Cycle.after(self.phase))
    if self.phase == 'dawn' then
        self.day = self.day + 1
    end
    return self.phase
end

-- Sleeps through the rest of the night.
function Cycle:skipToDawn()
    self.day = self.day + 1
    self:begin('dawn')
end

return Cycle
