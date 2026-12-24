-- The hour of the city, from 0 to 24, and how dark it makes the streets.
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local Clock = haylen.class('Clock')

function Clock:init()
    self.hour = config.clock.start
end

function Clock:update(dt)
    self.hour = (self.hour + dt * 24 / config.clock.day) % 24
end

-- How dark the hour is, from 0 in the day to 1 at night.
function Clock:darkness()
    if self.hour < 12 then
        return 1 - m.smoothstep(5, 7, self.hour)
    end
    return m.smoothstep(18.4, 20.2, self.hour)
end

-- The hour as a clock on a wall shows it, in steps of ten minutes.
function Clock:text()
    local minutes = math.floor(self.hour * 6) * 10
    return string.format('%02d:%02d', minutes // 60, minutes % 60)
end

return Clock
