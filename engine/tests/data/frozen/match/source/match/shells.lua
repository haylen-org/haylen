local physics2d = require('haylen.physics2d')

-- The shells that the waves roll over the beach. Each side runs its own, since they only decorate the match.
local Shells = {}
Shells.__index = Shells

function Shells.new(world, width, height)
    local self = setmetatable({world = physics2d.world(world, {gravity = {0, 0}}), list = {}}, Shells)
    self.world:addBody({type = 'static', shape = physics2d.newChain({{0, 0}, {0, height}, {width, height}, {width, 0}}, {loop = true})})
    local shape = physics2d.newCircle(9)
    for index = 1, 12 do
        self.list[index] = self.world:addBody({position = {width * index / 13, height / 2}, shape = shape, density = 1, friction = 0.4, restitution = 0.6, linearDamping = 0.8})
    end

    return self
end

function Shells:wave(strength)
    for index, body in ipairs(self.list) do
        body:applyImpulse({math.cos(index) * strength, math.sin(index) * strength})
    end
end

function Shells:step(seconds)
    self.world:step(seconds)
end

return Shells
