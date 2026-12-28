-- A plane that the machine flies: it hunts the closest plane in sight with some lead, breaks away when it comes too close or loses strength, gathers what fell and pops balloons in quiet moments.
local m = require('haylen.math')

local Command = require('rules.command')
local Guns = require('rules.guns')
local Modes = require('rules.modes')
local Plane = require('rules.plane')
local Sky = require('rules.sky')
local World = require('rules.world')

-- A bot looks around every `beat` steps, up to `sight` units far, and fires from closer than `range`.
local Bot = {
    beat = 8, sight = 1500, range = 820,
    names = {
        'Coral', 'Pearl', 'Sandy', 'Reef', 'Marina', 'Finn', 'Kelp', 'Bubbles', 'Skipper', 'Drift', 'Tide', 'Shelly', 'Gull', 'Breeze', 'Cirrus', 'Pepper',
        'Biscuit', 'Comet', 'Clover', 'Domino', 'Echo', 'Fizz', 'Ginger', 'Hazel', 'Indigo', 'Juniper', 'Koa', 'Lemon', 'Mango', 'Nimbus', 'Olive', 'Poppy',
        'Quill', 'Rocket', 'Sorrel', 'Tango', 'Umber', 'Vega', 'Willow', 'Ziggy', 'Almond', 'Bamboo', 'Cricket', 'Dusty', 'Ember', 'Fern', 'Gizmo', 'Honey',
    },
}
Bot.__index = Bot

function Bot.new(slot)
    return setmetatable({slot = slot, seed = slot * 7919 + 17, command = Command.none, count = slot, away = 0, course = 0, sway = 0}, Bot)
end

function Bot:random()
    self.seed = (self.seed * 1103515245 + 12345) & 0x7FFFFFFF
    return (self.seed >> 8) / 0x800000
end

-- Returns the command of this step. A bot decides again every few steps, each bot in a step of its own.
function Bot:think(state)
    self.away = math.max(0, self.away - 1)
    self.count = self.count + 1
    if self.count % Bot.beat == 0 then
        self.command = self:decide(state, state.planes[self.slot])
    end
    return self.command
end

function Bot:decide(state, plane)
    if state.phase ~= 'play' or plane.fallen > 0 then
        return Command.none
    end

    local prey, distance = self:findPlane(state, plane)
    if self.away > 0 then
        return self:turnTo(self.course, false, distance < 500)
    elseif prey and distance < 190 then
        return self:breakAway(plane, prey)
    elseif plane.health < 40 and distance > 500 and state.mode ~= 'duel' then
        return self:goTo(plane, self:nearestBase(state, plane))
    end

    local piece = self:findLoot(state, plane)
    if piece and (not prey or distance > 420) then
        return self:goTo(plane, piece.x, piece.y)
    elseif prey then
        return self:hunt(plane, prey, distance)
    end
    return self:wander(state, plane)
end

-- Flies past a plane that came too close and turns back a moment later, each bot to a side of its own.
function Bot:breakAway(plane, prey)
    self.away = 50 + math.floor(self:random() * 50)
    self.course = m.atan2(plane.y - prey.y, plane.x - prey.x) + (self:random() - 0.5) * 1.8
    return self:turnTo(self.course, false, true)
end

-- Aims ahead of a plane by the time that a shot needs. The aim sways, so a bot misses as a person does.
function Bot:hunt(plane, prey, distance)
    local time = distance / (Guns.speed + plane.speed)
    local x = prey.x + m.cos(prey.angle) * prey.speed * time - plane.x
    local y = prey.y + m.sin(prey.angle) * prey.speed * time - plane.y
    self.sway = self.sway * 0.8 + (self:random() - 0.5) * 0.26
    local angle = m.atan2(y, x) + self.sway
    local off = math.abs(Plane.wrap(angle - plane.angle))
    return self:turnTo(angle, distance < Bot.range and off < 0.2 and self:random() < 0.55, distance > 900 and off < 0.4)
end

function Bot:wander(state, plane)
    local balloon = self:closest(state.balloons, plane, 1100, function(balloon)
        return balloon.health > 0
    end)
    if balloon then
        local x, y = balloon.x - plane.x, balloon.y - plane.y
        local angle = m.atan2(y, x)
        return self:turnTo(angle, x * x + y * y < 640000 and math.abs(Plane.wrap(angle - plane.angle)) < 0.12, false)
    end

    if not self.goal or (self.goal.x - plane.x) ^ 2 + (self.goal.y - plane.y) ^ 2 < 90000 then
        local angle, reach = self:random() * m.tau, math.sqrt(self:random()) * state.radius * World.busy
        self.goal = {x = m.cos(angle) * reach, y = m.sin(angle) * reach}
    end
    return self:goTo(plane, self.goal.x, self.goal.y)
end

function Bot:goTo(plane, x, y)
    return self:turnTo(m.atan2(y - plane.y, x - plane.x), false, false)
end

function Bot:turnTo(angle, fire, boost)
    return Command.heading(angle) | (fire and Command.fireBit or 0) | (boost and Command.boostBit or 0)
end

function Bot:nearestBase(state, plane)
    local rules, bestX, bestY, best = Modes[state.mode], 0, 0, math.huge
    for index = 1, rules.bases do
        local x, y = Sky.base(rules, index)
        local distance = (x - plane.x) ^ 2 + (y - plane.y) ^ 2
        if distance < best then
            bestX, bestY, best = x, y, distance
        end
    end
    return bestX, bestY
end

function Bot:findPlane(state, plane)
    local found, distance = self:closest(state.planes, plane, Bot.sight, function(other)
        return other ~= plane and other.fallen == 0 and other.safe == 0
    end)
    return found, distance or Bot.sight
end

function Bot:findLoot(state, plane)
    return (self:closest(state.loot, plane, 620, function()
        return true
    end))
end

-- Returns the closest thing of a table within a reach that a test lets through, and how far it is.
function Bot:closest(things, plane, reach, suits)
    local found, best = nil, reach * reach
    for _, thing in pairs(things) do
        local x, y = thing.x - plane.x, thing.y - plane.y
        local away = x * x + y * y
        if away < best and suits(thing) then
            found, best = thing, away
        end
    end
    return found, found and math.sqrt(best)
end

return Bot
