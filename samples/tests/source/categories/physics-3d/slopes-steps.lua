-- A body and a character walk the same course of a slope and stairs: in the first pane a dynamic capsule with its rotation locked, pushed at a walking speed, slides back down the slope when it stops and stalls at the first stair, in the second a `Character3D` stands still on the slope and steps up the stairs. The person tilts the slope, sets the steepest slope that the character climbs and how high a stair it steps onto, grabs the pushed body, throws balls and starts the walk over.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local SlopesSteps = haylen.class('SlopesSteps3D', PhysicsView3D)

SlopesSteps.panes = 2

SlopesSteps.speed = 1.5
SlopesSteps.loop = 9
SlopesSteps.start = {-6, 0, 0}

-- The slope is a board three meters long whose lower end rests on the floor at this point along the course.
SlopesSteps.slopeFoot = -3.45
SlopesSteps.slopeLength = 3
SlopesSteps.slopeThickness = 0.2

-- How each state of the ground of the character reads in the status.
SlopesSteps.grounds = {
    onGround = 'stands on ground it climbs',
    onSteepGround = 'slides on ground too steep for it',
    notSupported = 'hangs over an edge',
    inAir = 'is in the air',
}

function SlopesSteps:enter()
    self.slopeAngle = 20
    self.maxSlope = 40
    self.stepHeight = 0.35
    local standing = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.world(self:nodesWorld(index))
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({12, 0.2, 4}), position = {-1, -0.1, 0}})
        local statics = {world:addBody({type = 'static', shape = physics3d.newBox({SlopesSteps.slopeLength, SlopesSteps.slopeThickness, 4})})}
        for stair = 1, 4 do
            statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({0.5, stair * 0.3, 4}), position = {1.5 + stair * 0.5, stair * 0.15, 0}})
        end
        local half = {world = world, slope = statics[1], pane = index}
        if index == 1 then
            half.walker = world:addBody({shape = standing, position = SlopesSteps.start, locks = {rotationX = true, rotationY = true, rotationZ = true}, friction = 0.2, frictionCombine = 'minimum'})
        else
            half.character = world:addCharacter({shape = standing, position = SlopesSteps.start, stepHeight = self.stepHeight, maxSlopeAngle = math.rad(self.maxSlope)})
            half.walker = half.character.body
        end
        self:show(floor, {pane = index, color = 'ground'})
        self:showAll(statics, {pane = index})
        self:show(half.walker, {shape = standing, pane = index, color = 'accent'})
        self:reach(world, {pane = index})
        self.halves[index] = half
    end
    self:tilt(self.slopeAngle)
    self.clock = 0
    self:look({yaw = math.rad(-20), pitch = math.rad(20), bounds = m.box3d({-7, 0, -2}, {5, 2.2, 2})})
    self:label({text = 'Slope', at = m.vec3(-2.2, 0.5, 0), around = m.box3d({-3.5, 0, -2}, {-0.6, 1.1, 2})})
    self:label({text = 'Stairs of 30 cm', at = m.vec3(3, 1.2, 0), around = m.box3d({1.75, 0, -2}, {3.75, 1.2, 2})})
    self:frame{
        code = self:source(),
        hint = 'Both walkers move right at a walking speed, wait two seconds on the slope and go on to the stairs, then start over. Tilt the slope past the steepest slope of the character to see it slide too, and lower its step height under the stairs of 30 cm to see it stall. Press and drag the body on the left, or hold the action button over it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Slope in degrees', ui.slider{id = 'slope', min = 5, max = 50, step = 5, value = self.slopeAngle, showValue = true, decimals = 0, onChange = function(event) self:tilt(event.value) end}},
            ui.formField{label = 'Steepest slope of the character in degrees', ui.slider{id = 'maxSlope', min = 10, max = 70, step = 5, value = self.maxSlope, showValue = true, decimals = 0, onChange = function(event) self:setMaxSlope(event.value) end}},
            ui.formField{label = 'Step height of the character in meters', ui.slider{id = 'stepHeight', min = 0, max = 0.6, step = 0.05, value = self.stepHeight, showValue = true, decimals = 2, onChange = function(event) self:setStepHeight(event.value) end}},
            ui.button{id = 'restart', text = 'Walk again', onClick = function() self:restart() end},
        },
    }
end

-- Turns the slope of both worlds to the angle in degrees around its lower end, which stays on the floor.
function SlopesSteps:tilt(degrees)
    self.slopeAngle = degrees
    local angle = math.rad(degrees)
    local half = SlopesSteps.slopeLength / 2
    local inset = SlopesSteps.slopeThickness / 2
    local center = m.vec3(SlopesSteps.slopeFoot + half * math.cos(angle) + inset * math.sin(angle), half * math.sin(angle) - inset * math.cos(angle), 0)
    local rotation = m.fromAxisAngle({0, 0, 1}, angle)
    for _, half in ipairs(self.halves) do
        half.slope:setTransform(center, rotation)
    end
    self:setCode(self:source())
end

function SlopesSteps:setMaxSlope(degrees)
    self.maxSlope = degrees
    self.halves[2].character.maxSlopeAngle = math.rad(degrees)
    self:setCode(self:source())
end

function SlopesSteps:setStepHeight(value)
    self.stepHeight = value
    self.halves[2].character.stepHeight = value
    self:setCode(self:source())
end

-- Puts both walkers back at the start of the course.
function SlopesSteps:restart()
    self.clock = 0
    local body = self.halves[1].walker
    body.position = SlopesSteps.start
    body.linearVelocity = {0, 0, 0}
    self.halves[2].character.position = SlopesSteps.start
    self.halves[2].character.velocity = {0, 0, 0}
end

-- The calls of the course with the values of the controls.
function SlopesSteps:source()
    local lines = {
        string.format('slope:setTransform(center, m.fromAxisAngle({0, 0, 1}, math.rad(%d)))', self.slopeAngle),
        '-- A character stands on slopes up to its max angle and steps onto stairs.',
        string.format('local hero = world:addCharacter({shape = standing, stepHeight = %.2f, maxSlopeAngle = math.rad(%d)})', self.stepHeight, self.maxSlope),
        'hero.velocity = {1.5, hero.velocity.y, 0}',
        '-- The body on the left slides back down once nothing pushes it.',
        'body.linearVelocity = {1.5, body.linearVelocity.y, 0}',
    }
    return table.concat(lines, '\n')
end

-- The walkers move for two and a half seconds, wait two on the slope, move again and start over after nine seconds.
function SlopesSteps:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= SlopesSteps.loop then
        self:restart()
    end
    local walking = self.clock < 2.5 or self.clock > 4.5
    local speed = walking and SlopesSteps.speed or 0
    local body = self.halves[1].walker
    local velocity = body.linearVelocity
    body.linearVelocity = {walking and speed or velocity.x, velocity.y, 0}
    local character = self.halves[2].character
    character.velocity = {speed, character.velocity.y, 0}
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

function SlopesSteps:update(dt)
    SlopesSteps.super.update(self, dt)
    local body, character = self.halves[1].walker, self.halves[2].character
    local ground = SlopesSteps.grounds[character:ground().state]
    self:status(string.format('The body stands at %.1f m along and %.2f m up. The character stands at %.1f m along and %.2f m up and %s.', body.x, body.y, character.position.x, character.position.y, ground))
end

function SlopesSteps:draw()
    self:compare('A pushed body', 'A character')
end

return SlopesSteps
