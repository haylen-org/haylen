-- The two characters of 3D physics on the same course, driven by the same input: in the first pane a `Character3D`, which the world moves by the collision of its shape, so it stands on the slope, steps up the stairs, rides the lift and pushes the crate by its strength, and in the second a `RigidCharacter3D`, a dynamic body that the solver moves, which slides on the slope, stops at the stairs and pushes the crate by its mass. The person walks both around the course with the keyboard, a gamepad, the touch controls or a remote, the way the camera faces, jumps, changes the speed, the highest step and the steepest slope, grabs the crates and the rigid character and throws balls at them. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Characters = haylen.class('Characters3D', PhysicsView3D)

Characters.panes = 2

Characters.actions = {
    {name = 'move', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {{binding = 'stick:left', angularDeadZone = 0.26}, {binding = 'virtualStick:move', angularDeadZone = 0.26}}},
    {name = 'jump', type = 'button', bindings = {'key:space', 'key:k', 'button:south', 'virtual:jump'}},
    {name = 'reset', type = 'button', bindings = {'key:r', 'button:west'}},
}

Characters.jumpSpeed = 5
Characters.start = m.vec3(-6, 0, 0)
Characters.liftStart = m.vec3(3.2, 0.8, 0)
Characters.liftSpeed = 1

-- A character that falls this far below the floor, such as over a wall from the top of the lift, starts over.
Characters.lowest = -5

-- What the status says of each state of the ground under a character.
Characters.grounds = {onGround = 'on the ground', onSteepGround = 'on a steep slope', notSupported = 'over an edge', inAir = 'in the air'}

function Characters:enter()
    self.autopilot = true
    self.speed = 3
    self.stepHeight = 0.35
    self.slope = 45
    self.facing = m.vec3(1, 0, 0)
    self.jump = false
    self.clock = 0
    local standing = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
    local visor = physics3d.newBox({0.36, 0.14, 0.14})
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.world(self:nodesWorld(index))
        local floor, statics = Characters.course(world)
        local half = {world = world, floor = floor, statics = statics, pane = index}
        half.lift = world:addBody({type = 'kinematic', shape = physics3d.newBox({1.6, 0.2, 2}), position = Characters.liftStart})
        half.crate = world:addBody({shape = physics3d.newBox({0.8, 0.8, 0.8}, {density = 150}), position = {6, 0.4, 0}, friction = 0.4})
        if index == 1 then
            half.character = world:addCharacter({shape = standing, position = Characters.start, stepHeight = self.stepHeight, maxSlopeAngle = math.rad(self.slope)})
        else
            half.character = world:addRigidCharacter({shape = standing, position = Characters.start, maxSlopeAngle = math.rad(self.slope)})
        end
        self:show(half.floor, {pane = index, color = 'ground'})
        self:showAll(half.statics, {pane = index})
        self:show(half.lift, {pane = index, color = 'good'})
        self:show(half.crate, {pane = index})
        self:show(half.character, {shape = standing, pane = index, color = 'accent'})
        -- A visor at the height of the head shows which way the character faces.
        self:showPart(function()
            local character = half.character
            return character.position + m.vec3(0, 1.5, 0) + self.facing * 0.27, m.lookRotation(self.facing, m.vec3(0, 1, 0))
        end, {shape = visor, pane = index, color = 'rubber'})
        self:reach(world, {pane = index})
        self.halves[index] = half
    end
    self:look({yaw = math.rad(-20), bounds = m.box3d({-8.1, 0, -3.1}, {8.1, 2.6, 3.1})})
    self:label({text = 'Slope', at = m.vec3(-3, 0.6, 0), around = m.box3d({-4.4, 0, -2}, {-1.6, 1.2, 2})})
    self:label({text = 'Stairs', at = m.vec3(1, 0.9, 0), around = m.box3d({0.25, 0, -2}, {1.75, 0.9, 2})})
    self.liftLabel = self:label({text = 'Lift', at = self.halves[1].lift.position, box = m.box3d({-0.8, -0.1, -1}, {0.8, 0.1, 1})})
    self:label({text = 'Crate', at = m.vec3(6, 0.8, 0), around = m.box3d({5.6, 0, -0.4}, {6.4, 0.8, 0.4})})
    self:title(1, 'Character3D, moved by its shape')
    self:title(2, 'RigidCharacter3D, moved by the solver')

    self:frame({
        code = self:codeText(),
        hint = 'Walk with WASD, the arrows, the left stick, the touch stick or the remote, the way the camera faces, and jump with Space, K, the south button or the touch button. R or the west button starts over. Without input both walk the course by themselves. Press a crate or the rigid character and drag it to grab and throw it.',
        move = false,
        act = 'Throw a ball',
        actions = Characters.actions,
        controls = {
            ui.toggle{id = 'autopilot', text = 'Walk without input', checked = self.autopilot, onChange = function(event) self.autopilot = event.checked end},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', value = self.speed, min = 1, max = 6, step = 0.5, showValue = true, decimals = 1, onChange = function(event) self.speed = event.value end}},
            ui.formField{label = 'Highest step of the character', ui.slider{id = 'stepHeight', value = self.stepHeight, min = 0, max = 0.6, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:setStepHeight(event.value) end}},
            ui.formField{label = 'Steepest slope in degrees', ui.slider{id = 'slope', value = self.slope, min = 10, max = 70, step = 5, showValue = true, decimals = 0, onChange = function(event) self:setSlope(event.value) end}},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:startOver() end},
        },
        overlay = {
            ui.touchStick{id = 'moveStick', action = 'move', radius = 110, mode = 'floating', touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}, width = 360, height = 300},
            ui.touchButton{id = 'jumpButton', action = 'jump', text = 'Jump', size = 150, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
        },
    })
end

function Characters:exit()
    Characters.super.exit(self)
    input.clearVirtual()
end

-- The course of a world: a floor inside low walls with a slope, three stairs, a lift and a crate along its middle. Returns the floor and the other bodies that never move.
function Characters.course(world)
    local floor = world:addBody({type = 'static', shape = physics3d.newBox({16, 0.2, 6}), position = {0, -0.1, 0}})
    local statics = {
        world:addBody({type = 'static', shape = physics3d.newBox({3, 0.2, 4}), position = {-3, 0.5, 0}, rotation = m.fromAxisAngle({0, 0, 1}, math.rad(25))}),
        world:addBody({type = 'static', shape = physics3d.newBox({0.2, 1.5, 6}), position = {-8, 0.75, 0}}),
        world:addBody({type = 'static', shape = physics3d.newBox({0.2, 1.5, 6}), position = {8, 0.75, 0}}),
        world:addBody({type = 'static', shape = physics3d.newBox({16, 1.5, 0.2}), position = {0, 0.75, -3}}),
        world:addBody({type = 'static', shape = physics3d.newBox({16, 1.5, 0.2}), position = {0, 0.75, 3}}),
    }
    for stair = 1, 3 do
        statics[#statics + 1] = world:addBody({type = 'static', shape = physics3d.newBox({0.5, stair * 0.3, 4}), position = {stair * 0.5, stair * 0.15, 0}})
    end
    return floor, statics
end

-- Only the character walks stairs, so only its highest step changes.
function Characters:setStepHeight(value)
    self.stepHeight = value
    self.halves[1].character.stepHeight = value
end

function Characters:setSlope(value)
    self.slope = value
    for _, half in ipairs(self.halves) do
        half.character.maxSlopeAngle = math.rad(value)
    end
end

-- Puts both characters, both crates and both lifts back at the start of the course.
function Characters:startOver()
    for _, half in ipairs(self.halves) do
        Characters.restart(half)
        half.lift.position = Characters.liftStart
    end
    self.clock = 0
end

function Characters.restart(half)
    half.character.position = Characters.start
    half.character.velocity = m.vec3(0, 0, 0)
    half.crate.position = m.vec3(6, 0.4, 0)
    half.crate.rotation = m.quat()
    half.crate.linearVelocity = m.vec3(0, 0, 0)
end

function Characters:update(dt)
    Characters.super.update(self, dt)
    if input.pressed('reset') then
        self:startOver()
    end
    if input.pressed('jump') then
        self.jump = true
    end
    self:setCode(self:codeText())
    Characters.moveLabel(self.liftLabel, self.halves[1].lift.position)
    local first, second = self.halves[1].character, self.halves[2].character
    self:status(string.format('Character %s, %.2f m up. Rigid character %s, %.2f m up.', Characters.grounds[first:ground().state], Characters.centimeters(first.position.y), Characters.grounds[second:ground().state], Characters.centimeters(second.position.y)))
end

-- The direction both walk in the world: the input along the ground the way the camera faces, or without input a walk to the far wall and back that jumps onto the lift.
function Characters:walk()
    local x, y = input.vector('move')
    if x ~= 0 or y ~= 0 or not self.autopilot then
        local eye = self:eye(1)
        local ahead = m.vec3(eye.forward.x, 0, eye.forward.z):normalized()
        return eye.right * x - ahead * y
    end
    local phase = self.clock % 16
    if phase > 2.6 and phase < 2.7 then
        self.jump = true
    end
    return m.vec3(phase < 8 and 1 or -1, 0, 0)
end

function Characters:fixedUpdate(step)
    self.clock = self.clock + step
    local walk = self:walk() * self.speed
    if walk:length() > 0.1 then
        self.facing = m.vec3(walk.x, 0, walk.z):normalized()
    end
    local liftVelocity = math.sin(self.clock * Characters.liftSpeed) * 1.2
    for _, half in ipairs(self.halves) do
        local character = half.character
        local vertical = character.velocity.y
        if self.jump and character.onGround then
            vertical = Characters.jumpSpeed
        end
        character.velocity = m.vec3(walk.x, vertical, walk.z)
        half.lift.linearVelocity = m.vec3(0, liftVelocity, 0)
        half.world:step(step)
        if character.position.y < Characters.lowest then
            Characters.restart(half)
        end
    end
    self.jump = false
end

-- A height in meters rounded to whole centimeters, so a character that rests a hair under the floor reads as 0.00 and never as -0.00.
function Characters.centimeters(meters)
    return math.floor(meters * 100 + 0.5) / 100
end

-- The card shows how the input walks the character the way the camera faces, with the speed, the step and the slope on screen.
function Characters:codeText()
    return table.concat({
        string.format('local hero = world:addCharacter({shape = standing, stepHeight = %.2f, maxSlopeAngle = math.rad(%d)})', self.stepHeight, math.floor(self.slope + 0.5)),
        "local x, y = input.vector('move')",
        'local ahead = m.vec3(eye.forward.x, 0, eye.forward.z):normalized()',
        string.format('local walk = (eye.right * x - ahead * y) * %.1f', self.speed),
        'hero.velocity = m.vec3(walk.x, hero.velocity.y, walk.z)',
        string.format("if hero.onGround and input.pressed('jump') then hero.velocity = m.vec3(walk.x, %d, walk.z) end", Characters.jumpSpeed),
    }, '\n')
end

return Characters
