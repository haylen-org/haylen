-- A rider that the machine plays: it chases stars or the closest rider, dashes when one is in reach, guards now and then and stays away from the rope.
local Command = require('rules.command')

local Bot = {names = {'Coral', 'Pearl', 'Sandy', 'Reef', 'Marina', 'Finn', 'Kelp', 'Bubbles', 'Skipper', 'Drift', 'Tide', 'Shelly'}}
Bot.__index = Bot

function Bot.new(slot)
    return setmetatable({slot = slot, seed = slot * 7919, guard = 0, wait = 0}, Bot)
end

function Bot:random()
    self.seed = (self.seed * 1103515245 + 12345) & 0x7FFFFFFF
    return self.seed / 0x80000000
end

function Bot:think(state)
    local rider = state.riders[self.slot]
    if state.phase ~= 'play' or rider.fallen > 0 or rider.stun > 0 then
        return Command.none
    end

    local target, distance = self:findRider(state, rider)
    self.guard, self.wait = math.max(0, self.guard - 1), math.max(0, self.wait - 1)
    if target and self.guard == 0 and target.dash > 0 and distance < 190 and self:random() < 0.12 then
        self.guard = 24
    end
    if self.guard > 0 then
        return Command.pack(0, 0, false, true)
    end

    local edge = math.sqrt(rider.x * rider.x + rider.y * rider.y)
    if edge > state.radius * 0.78 then
        return Command.pack(-rider.x, -rider.y, false, false)
    end

    local star = self:findStar(state, rider)
    if star and (not target or distance > 150) then
        return Command.pack(star.x - rider.x, star.y - rider.y, false, false)
    end
    if not target then
        return Command.pack(-rider.x, -rider.y, false, false)
    end

    local dash = distance < 170 and rider.pause == 0 and self.wait == 0
    if dash then
        self.wait = 30 + math.floor(self:random() * 70)
    end
    return Command.pack(target.x - rider.x, target.y - rider.y, dash, false)
end

function Bot:findRider(state, rider)
    local closest, distance
    for slot, other in pairs(state.riders) do
        if slot ~= self.slot and other.fallen == 0 and other.safe == 0 then
            local x, y = other.x - rider.x, other.y - rider.y
            local away = math.sqrt(x * x + y * y)
            if not closest or away < distance then
                closest, distance = other, away
            end
        end
    end
    return closest, distance
end

function Bot:findStar(state, rider)
    local closest, distance
    for _, star in ipairs(state.stars) do
        if star.present then
            local x, y = star.x - rider.x, star.y - rider.y
            local away = x * x + y * y
            if not closest or away < distance then
                closest, distance = star, away
            end
        end
    end
    return closest
end

return Bot
