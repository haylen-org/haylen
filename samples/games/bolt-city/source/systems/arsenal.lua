-- The weapons of the mechanic in the order of their keys, the one in the hand, and the light that their shots throw around the muzzle.
local haylen = require('haylen')
local m = require('haylen.math')

local Bolt = require('weapons.bolt')
local Bubble = require('weapons.bubble')
local Frost = require('weapons.frost')
local Rocket = require('weapons.rocket')
local sound = require('systems.sound')

local Arsenal = haylen.class('Arsenal')

-- The light of a shot on what stands around the muzzle, a short accent by day and a strong flash by night, and the seconds that it lasts.
Arsenal.shine = {day = {intensity = 5, range = 3}, night = {intensity = 18, range = 9}, seconds = 0.09}

function Arsenal:init(city)
    self.city = city
    self.brightness = 0
    self.flash = city.world:addLight({type = 'point', color = '#FFFFFFFF', intensity = 0, range = Arsenal.shine.night.range})
    self.weapons = {Bolt(self), Bubble(self), Frost(self), Rocket(self)}
    self.index = 1
end

function Arsenal:current()
    return self.weapons[self.index]
end

-- A bubble around a robot, of the film of those that the horn blows.
function Arsenal:newBubble()
    local look = self.weapons[2].look
    return self.city.world:add({mesh = look.mesh, materials = look.materials, castsShadows = false})
end

-- Changes to the weapon at a place of the list, unless it is in the hand.
function Arsenal:select(index)
    if index == self.index or not self.weapons[index] then
        return
    end
    self:take(index)
    sound.play('swap', self.city.player.position)
end

-- Puts a weapon into the hand without a sound, such as the one of a saved game.
function Arsenal:take(index)
    self:current():release()
    self.index = index
    self.city.player:hold(self:current().name)
end

-- Takes the next weapon for 1 or the one before for -1.
function Arsenal:cycle(step)
    self:select((self.index - 1 + step) % #self.weapons + 1)
end

-- Fills every weapon and clears what their shots left.
function Arsenal:restart()
    for _, weapon in ipairs(self.weapons) do
        weapon:restart()
    end
end

function Arsenal:release()
    self:current():release()
end

-- Lights what stands around the muzzle for a moment, stronger and farther the darker the city is.
function Arsenal:light(place, color, strength)
    local day, night = Arsenal.shine.day, Arsenal.shine.night
    local darkness = self.city.clock:darkness()
    self.brightness = strength * m.lerp(day.intensity, night.intensity, darkness)
    self.flash.color = color
    self.flash.position = place
    self.flash.range = m.lerp(day.range, night.range, darkness)
    self.flash.intensity = self.brightness
end

function Arsenal:update(dt)
    for _, weapon in ipairs(self.weapons) do
        weapon:update(dt)
    end
    self.flash.intensity = math.max(0, self.flash.intensity - self.brightness * dt / Arsenal.shine.seconds)
end

-- Draws the traces of the bolts from the muzzle, which moves with the hand of the mechanic.
function Arsenal:show(muzzle)
    self.weapons[1]:showTraces(muzzle)
end

return Arsenal
