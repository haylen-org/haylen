-- The two characters of 3D physics on the same course, driven by the same input: on the left a `Character3D`, which the world moves by the collision of its shape, so it stands on the slope, steps up the stairs, rides the lift and pushes the crate by its strength, and on the right a `RigidCharacter3D`, a dynamic body that the solver moves, which slides on the slope, stops at the stairs and pushes the crate by its mass.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Characters = haylen.class('Characters3D', PhysicsView3D)

Characters.code = [[
local feet = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
local hero = world:addCharacter({shape = feet, stepHeight = 0.35, maxSlopeAngle = math.rad(45)})
local move = input.vector('move')
hero.velocity = {move.x * 3, hero.velocity.y, 0}
if hero.onGround and jump then hero.velocity = {move.x * 3, 5, 0} end]]

Characters.actions = {
    {name = 'move', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left', 'virtualStick:move'}},
    {name = 'jump', type = 'button', bindings = {'key:space', 'key:k', 'button:south', 'virtual:jump'}},
    {name = 'reset', type = 'button', bindings = {'key:r', 'button:west'}},
}

Characters.speed = 3
Characters.jumpSpeed = 5
Characters.start = {-6, 0, 0}
Characters.liftSpeed = 1
Characters.halfOffset = 9

function Characters:enter()
    self:frame{
        code = Characters.code,
        hint = 'Walk with A and D, the arrows or the left stick and jump with Space, K or the south button. R or the west button starts over. Without input both walk the course by themselves. Drag or use the right stick to turn the view, and the wheel, a pinch, Z and X or the triggers to move it.',
        controls = {
            ui.checkbox{id = 'autopilot', text = 'Walk without input', checked = true, onChange = function(event) self.autopilot = event.checked end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:place() end},
        },
        actions = Characters.actions,
        overlay = {
            ui.touchStick{action = 'move', radius = 110, mode = 'floating', touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}, width = 360, height = 300},
            ui.touchButton{action = 'jump', text = 'Jump', size = 150, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
        },
    }
    self.autopilot = true
    local standing = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.newWorld({owner = self})
        local statics = {
            world:addBody({type = 'static', shape = physics3d.newBox({16, 0.2, 4}), position = {0, -0.1, 0}}),
            world:addBody({type = 'static', shape = physics3d.newBox({3, 0.2, 4}), position = {-3, 0.5, 0}, rotation = m.fromAxisAngle({0, 0, 1}, math.rad(25))}),
            world:addBody({type = 'static', shape = physics3d.newBox({0.2, 6, 4}), position = {-7.9, 3, 0}}),
            world:addBody({type = 'static', shape = physics3d.newBox({0.2, 6, 4}), position = {7.9, 3, 0}}),
        }
        for stair = 1, 3 do
            statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({0.5, stair * 0.3, 4}), position = {0 + stair * 0.5, stair * 0.15, 0}})
        end
        local lift = world:addBody({type = 'kinematic', shape = physics3d.newBox({1.6, 0.2, 2}), position = {3.2, 0.8, 0}})
        local crate = world:addBody({shape = physics3d.newBox({0.8, 0.8, 0.8}, {density = 150}), position = {6, 0.4, 0}, friction = 0.4})
        local half = {world = world, statics = statics, lift = lift, crate = crate, offset = (index - 1.5) * 2 * self.halfOffset}
        if index == 1 then
            half.character = world:addCharacter({shape = standing, position = Characters.start, stepHeight = 0.35, maxSlopeAngle = math.rad(45)})
        else
            half.character = world:addRigidCharacter({shape = standing, position = Characters.start, maxSlopeAngle = math.rad(45)})
        end
        self:showAll(statics, {offset = half.offset})
        self:show(lift, {offset = half.offset, color = 'good'})
        self:show(crate, {offset = half.offset})
        self:show(half.character, {shape = standing, offset = half.offset, color = 'hot'})
        self.halves[index] = half
    end
    self.jump = false
    self.clock = 0
    self:look({pitch = math.rad(20)})
end

function Characters:exit()
    Characters.super.exit(self)
    input.clearVirtual()
end

-- Puts both characters and both crates back at the start of the course.
function Characters:place()
    for _, half in ipairs(self.halves) do
        half.character.position = Characters.start
        half.character.velocity = {0, 0, 0}
        half.crate.position = {6, 0.4, 0}
        half.crate.rotation = m.quat()
        half.crate.linearVelocity = {0, 0, 0}
    end
    self.clock = 0
end

function Characters:update(dt)
    Characters.super.update(self, dt)
    if input.pressed('reset') then
        self:place()
    end
    if input.pressed('jump') then
        self.jump = true
    end
    local left, right = self.halves[1].character, self.halves[2].character
    self:status(string.format('The character stands at %.1f m along and %.2f m up. The rigid character stands at %.1f m along and %.2f m up.', left.position.x, left.position.y, right.position.x, right.position.y))
end

-- The direction the characters walk: the input, or without input a walk to the far wall and back that jumps onto the lift.
function Characters:direction()
    local moveX = input.vector('move')
    if moveX ~= 0 or not self.autopilot then
        return moveX
    end
    local phase = self.clock % 16
    if phase > 2.6 and phase < 2.7 then
        self.jump = true
    end
    return phase < 8 and 1 or -1
end

function Characters:fixedUpdate(step)
    self.clock = self.clock + step
    local moveX = self:direction()
    local liftVelocity = math.sin(self.clock * Characters.liftSpeed) * 1.2
    for _, half in ipairs(self.halves) do
        local character = half.character
        local vertical = character.velocity.y
        if self.jump and character.onGround then
            vertical = Characters.jumpSpeed
        end
        character.velocity = {moveX * Characters.speed, vertical, 0}
        half.lift.linearVelocity = {0, liftVelocity, 0}
        half.world:step(step)
    end
    self.jump = false
end

function Characters:draw()
    self:compare('Character3D', 'RigidCharacter3D', 6.6)
end

return Characters
