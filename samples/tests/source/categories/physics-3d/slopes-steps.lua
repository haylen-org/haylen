-- A body and a character walk the same course of a slope and stairs: on the left a dynamic capsule with its rotation locked, pushed at a walking speed, slides back down the slope when it stops and stalls at the first stair, on the right a `Character3D` stands still on the slope and steps up the stairs.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local SlopesSteps = haylen.class('SlopesSteps3D', PhysicsView3D)

SlopesSteps.code = [[
local standing = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
-- A character stands on slopes up to its max angle and steps onto stairs.
local hero = world:addCharacter({shape = standing, stepHeight = 0.35, maxSlopeAngle = math.rad(40)})
hero.velocity = {2, hero.velocity.y, 0}]]

SlopesSteps.speed = 1.5
SlopesSteps.loop = 9
SlopesSteps.halfOffset = 8.5

function SlopesSteps:enter()
    self:frame{
        code = SlopesSteps.code,
        hint = 'Both walkers move right at a walking speed for four seconds, wait two seconds on the slope and go on to the stairs, then start over. The status shows where each one stands.',
    }
    local standing = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.newWorld({owner = self})
        local statics = {
            world:addBody({type = 'static', shape = physics3d.newBox({14, 0.2, 4}), position = {0, -0.1, 0}}),
            world:addBody({type = 'static', shape = physics3d.newBox({3, 0.2, 4}), position = {-2, 0.45, 0}, rotation = m.fromAxisAngle({0, 0, 1}, math.rad(20))}),
        }
        for stair = 1, 4 do
            statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({0.5, stair * 0.3, 4}), position = {1.5 + stair * 0.5, stair * 0.15, 0}})
        end
        local half = {world = world, statics = statics, offset = (index - 1.5) * 2 * self.halfOffset}
        if index == 1 then
            half.walker = world:addBody({shape = standing, position = {-6, 0, 0}, locks = {rotationX = true, rotationY = true, rotationZ = true}, friction = 0.2})
        else
            half.character = world:addCharacter({shape = standing, position = {-6, 0, 0}, stepHeight = 0.35, maxSlopeAngle = math.rad(40)})
            half.walker = half.character.body
        end
        self:showAll(statics, {offset = half.offset})
        self:show(half.walker, {shape = standing, offset = half.offset, color = 'hot'})
        self.halves[index] = half
    end
    self.clock = 0
    self:look({pitch = math.rad(18)})
end

-- The walkers move for four seconds, wait two on the slope, move again and start over after nine seconds.
function SlopesSteps:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= SlopesSteps.loop then
        self.clock = 0
        self.halves[1].walker.position = {-6, 0, 0}
        self.halves[1].walker.linearVelocity = {0, 0, 0}
        self.halves[2].character.position = {-6, 0, 0}
    end
    local walking = self.clock < 2.5 or self.clock > 4.5
    local speed = walking and SlopesSteps.speed or 0
    local body = self.halves[1].walker
    body.linearVelocity = {walking and speed or body.linearVelocity.x, body.linearVelocity.y, 0}
    local character = self.halves[2].character
    character.velocity = {speed, character.velocity.y, 0}
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

function SlopesSteps:update(dt)
    SlopesSteps.super.update(self, dt)
    local body, character = self.halves[1].walker, self.halves[2].character
    self:status(string.format('The body stands at %.1f m along and %.2f m up. The character stands at %.1f m along and %.2f m up.', body.x, body.y, character.position.x, character.position.y))
end

function SlopesSteps:draw()
    self:compare('A pushed body', 'A character', 3.4)
end

return SlopesSteps
