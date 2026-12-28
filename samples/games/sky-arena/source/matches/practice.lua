-- A match against bots on this device alone, in any mode, without a network. The menu also plays one behind its buttons.
local Bot = require('rules.bot')
local Profile = require('matches.profile')
local World = require('rules.world')

local Practice = {stepTime = 1 / 60, mostSteps = 8}
Practice.__index = Practice

-- Takes the profile of the player, or none for a match that only bots play.
function Practice.new(mode, profile)
    local self = setmetatable({world = World.new(mode, math.random(1, 0x7FFFFFFF)), bots = {}, owed = 0, alpha = 0}, Practice)
    for slot = 1, World.rules(self.world).planes do
        if profile and slot == 1 then
            self.slot = slot
            World.addPilot(self.world, slot, profile.name, profile.livery)
        else
            self.bots[slot] = Bot.new(slot)
            World.addPilot(self.world, slot, Bot.names[slot], Profile.liveryOf(slot))
        end
    end
    return self
end

function Practice:update(dt, command)
    self.owed = math.min(self.owed + dt, Practice.stepTime * Practice.mostSteps)
    while self.owed >= Practice.stepTime do
        self.owed = self.owed - Practice.stepTime
        for slot, bot in pairs(self.bots) do
            self.world.planes[slot].command = bot:think(self.world)
        end
        if self.slot then
            self.world.planes[self.slot].command = command
        end
        World.step(self.world)
    end
    self.alpha = self.owed / Practice.stepTime
end

function Practice:close()
end

return Practice
