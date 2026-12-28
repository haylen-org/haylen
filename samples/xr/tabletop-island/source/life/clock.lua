-- The hour of the island, which runs through a day by itself and which a hand on the sun or the moon sets.
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local Clock = haylen.class('Clock')

-- The seconds that the hour rests after a hand set it, so the person sees the light that they chose.
Clock.rest = 25

function Clock:init()
    self.hour = config.day.start
    self.resting = 0
end

function Clock:update(dt)
    if self.resting > 0 then
        self.resting = self.resting - dt
        return
    end
    self.hour = (self.hour + dt * 24 / config.day.seconds) % 24
end

function Clock:set(hour)
    self.hour = hour % 24
    self.resting = Clock.rest
end

-- Whether the sun stands over the horizon.
function Clock:isDay()
    return self.hour >= config.day.sunrise and self.hour < config.day.sunset
end

-- How far the sun or the moon went from its rise to its set, from 0 to 1.
function Clock:course()
    if self:isDay() then
        return (self.hour - config.day.sunrise) / (config.day.sunset - config.day.sunrise)
    end
    return ((self.hour - config.day.sunset) % 24) / (24 - config.day.sunset + config.day.sunrise)
end

-- How dark it is, from 0 by day to 1 at night, with an hour of dusk and of dawn.
function Clock:darkness()
    local rise = m.smoothstep(config.day.sunrise - 0.7, config.day.sunrise + 0.9, self.hour)
    local set = m.smoothstep(config.day.sunset - 0.9, config.day.sunset + 0.7, self.hour)
    return 1 - rise * (1 - set)
end

return Clock
