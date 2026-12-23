-- A match against bots on this device alone, in any mode, without a network. The menu also plays one behind its buttons.
local Bot = require('rules.bot')
local Profile = require('matches.profile')
local World = require('rules.world')

local Practice = {stepTime = 1 / 60}
Practice.__index = Practice

-- Takes the profile of the player, or none for a match that only bots play.
function Practice.new(mode, profile)
    local self = setmetatable({world = World.new(mode, math.random(1, 0x7FFFFFFF)), bots = {}, owed = 0, alpha = 0}, Practice)
    for slot = 1, World.rules(self.world).riders do
        local rider = World.addRider(self.world, slot)
        if profile and slot == 1 then
            self.slot, rider.name, rider.skin = slot, profile.name, profile.skin
        else
            self.bots[slot], rider.name, rider.skin = Bot.new(slot), Bot.names[slot], 1 + slot % Profile.skins
        end
    end
    return self
end

function Practice:update(dt, command)
    self.owed = math.min(self.owed + dt, Practice.stepTime * 8)
    while self.owed >= Practice.stepTime do
        self.owed = self.owed - Practice.stepTime
        for slot, bot in pairs(self.bots) do
            self.world.riders[slot].command = bot:think(self.world)
        end
        if self.slot then
            self.world.riders[self.slot].command = command
        end
        World.step(self.world)
    end
    self.alpha = self.owed / Practice.stepTime
end

function Practice:close()
end

return Practice
