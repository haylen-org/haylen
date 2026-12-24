-- The weather over the city: clear spells and showers that come and go, weaker with every relay that works again, and the lightning of the heavy ones.
local haylen = require('haylen')
local m = require('haylen.math')

local Weather = haylen.class('Weather')

-- The seconds of a clear spell and of a shower, and how fast one turns into the other.
Weather.clear = 100
Weather.shower = 75
Weather.turn = 0.12

-- The strength of the storm from which lightning strikes, and the seconds between two strikes.
Weather.electric = 0.55
Weather.pauseLeast = 6
Weather.pauseMost = 15

-- The seconds that the light of a strike lasts.
Weather.flashTime = 0.35

function Weather:init()
    self:reset(0)
end

-- Starts with a clear spell. The number `repaired` is the share of the relays that work.
function Weather:reset(repaired)
    self.repaired = repaired
    self.time = 0
    self.storm = 0
    self.flash = 0
    self.untilStrike = Weather.pauseLeast
    self.held = false
end

function Weather:setRepaired(share)
    self.repaired = share
end

-- Keeps the storm at its full strength while `held` is on, as during the repair of the last relay.
function Weather:hold(held)
    self.held = held
end

function Weather:wanted()
    if self.held then
        return 1
    end
    local raining = self.time % (Weather.clear + Weather.shower) > Weather.clear
    return raining and 1 - self.repaired * 0.8 or 0
end

-- Moves the weather on and returns whether lightning strikes now.
function Weather:update(dt)
    self.time = self.time + dt
    if self.repaired >= 1 then
        self.time = 0
    end
    self.storm = m.moveToward(self.storm, self:wanted(), Weather.turn * dt)
    self.flash = math.max(0, self.flash - dt / Weather.flashTime)
    if self.storm < Weather.electric then
        return false
    end
    self.untilStrike = self.untilStrike - dt
    if self.untilStrike > 0 then
        return false
    end
    self.untilStrike = m.lerp(Weather.pauseLeast, Weather.pauseMost, math.random())
    self.flash = 1
    return true
end

return Weather
