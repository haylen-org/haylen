-- First-person view: the person walks a room with a tool held in front of the camera, up to the walls and away from them. A second camera with a field of view of its own, which clears only the depth, draws the tool over the world, so it never sinks into a wall, or the tool draws with the world, where it sinks into the wall as the camera comes close. The person switches between the two, sets the field of view of the tool, and walks and looks around with the keys, the sticks, the remote, the mouse or a finger. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local FirstPerson = haylen.class('FirstPerson', Stage3D)

FirstPerson.modes = {{id = 'apart', text = 'Own view'}, {id = 'world', text = 'With the world'}}

-- The layer of the room and the layer of the tool while it draws in its own view.
FirstPerson.worldLayer = 1
FirstPerson.toolLayer = 2

-- The height of the eyes, the speed of a walk in meters each second, the turn of a full stick in radians each second, the turn for each point the pointer travels, and how far a finger drags to walk at full speed, in points.
FirstPerson.eyeHeight = 1.6
FirstPerson.walkSpeed = 2.2
FirstPerson.stickTurn = 1.8
FirstPerson.pointerTurn = 0.005
FirstPerson.touchReach = 90

-- The camera never looks farther up or down than this, in radians.
FirstPerson.lookLimit = 1.2

-- The floor the walker keeps to, as close to the walls as the near plane lets the eyes come.
FirstPerson.walkArea = m.box({-2.15, FirstPerson.eyeHeight, -2.65}, {2.8, FirstPerson.eyeHeight, 4.5})

-- Where the tool sits in front of the eyes: the blade and the grip, each with its place and its size.
FirstPerson.bladeAt = m.vec3(0.22, -0.16, -0.5)
FirstPerson.gripAt = m.vec3(0.22, -0.18, -0.2)

-- The keys, the sticks, the directional pad and the remote walk and turn while the play area has the focus. The arrows and the directional pad walk ahead and back and turn, as a remote does, and WASD and the left stick walk in every direction.
FirstPerson.walkActions = {
    {name = 'firstPersonWalk', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a'}, right = {'key:d'}, bindings = {'stick:left'}},
    {name = 'firstPersonTurn', type = 'axis', positive = {'key:right', 'button:dpadRight'}, negative = {'key:left', 'button:dpadLeft'}},
    {name = 'firstPersonLook', type = 'vector', bindings = {'stick:right'}},
}

FirstPerson.code = [[
eye.position = m.vec3(0.30, 1.60, 1.50)
local held = graphics3d.newCamera({fieldOfView = 0.80, clear = 'depth', layers = 2})
tool.layers = 2
tool.transform = eye.worldMatrix * m.compose({0.22, -0.16, -0.50})
graphics3d.render(world, eye)
graphics3d.render(world, held, {order = 1})]]

function FirstPerson:enter()
    local world = self:renderWorld()
    self.mode = 'apart'
    self.walker = m.vec3(0.3, FirstPerson.eyeHeight, 1.5)
    self.lookYaw = 0.15
    self.lookPitch = -0.05
    self.stride = 0
    self.touchPress = nil
    local layer = FirstPerson.worldLayer
    local wall = self:material('stone')
    local wood = self:material('wood')
    local primitives = graphics3d.primitives
    local slab = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.02, segments = 2}))
    local crate = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.06, segments = 3}))
    world:add({mesh = shapes.floor(20), materials = {self:material('ground')}, layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({0.33, 1.5, -3}, nil, {6, 3, 0.4}), layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({-2.5, 1.5, 0.95}, nil, {0.4, 3, 8.3}), layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({3.15, 1.5, 0.95}, nil, {0.4, 3, 8.3}), layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({0.33, 1.5, 4.9}, nil, {6, 3, 0.4}), layers = layer})
    world:add({mesh = crate, materials = {wood}, transform = m.compose({1.6, 0.4, -1.8}, m.fromAxisAngle(m.up(), 0.3), {0.8, 0.8, 0.8}), layers = layer})
    world:add({mesh = crate, materials = {wood}, transform = m.compose({-1.5, 0.3, 1.2}, m.fromAxisAngle(m.up(), -0.4), {0.6, 0.6, 0.6}), layers = layer})
    world:add({mesh = crate, materials = {self:material('accent')}, transform = m.compose({1.75, 1.05, -1.75}, m.fromAxisAngle(m.up(), -0.2), {0.5, 0.5, 0.5}), layers = layer})
    -- The tool is a blade on a grip, placed in front of the eyes every frame.
    self.blade = world:add({mesh = crate, materials = {self:material('metal')}, layers = FirstPerson.toolLayer})
    self.grip = world:add({mesh = crate, materials = {self:material('rubber')}, layers = FirstPerson.toolLayer})
    self.headCamera = graphics3d.newCamera({fieldOfView = 1.2, clear = 'depth', layers = FirstPerson.worldLayer})
    self.toolCamera = graphics3d.newCamera({fieldOfView = 0.8, nearPlane = 0.05, farPlane = 5, clear = 'depth', layers = FirstPerson.toolLayer})
    self:place(0)
    self:frame({
        hint = 'Walk up to a wall: in its own view the tool keeps its shape and stays in front of the wall, while with the world it sinks into the wall. WASD, the arrows, the left stick, the directional pad or the remote walk and turn, and the right stick or a drag looks around. A finger that drags in the left third of the view walks.',
        move = false,
        orbit = {stick = false, triggers = false},
        actions = FirstPerson.walkActions,
        controls = {
            ui.formField{label = 'Tool', ui.stepper{id = 'mode', items = FirstPerson.modes, selected = 'apart', wrap = true, onChange = function(event) self:show(event.value) end}},
            ui.formField{label = 'Tool field of view', ui.slider{id = 'toolFov', min = 0.5, max = 1.4, value = 0.8, showValue = true, onChange = function(event) self.toolCamera.fieldOfView = event.value end}},
        },
    })
end

-- The hint of the test alone, since the walk and the look take the place of the turn of the orbit view.
function FirstPerson:hint(options)
    return options.hint
end

-- Draws the tool with its own camera, or with the world through the camera of the eyes.
function FirstPerson:show(mode)
    self.mode = mode
    local layer = mode == 'apart' and FirstPerson.toolLayer or FirstPerson.worldLayer
    self.blade.layers = layer
    self.grip.layers = layer
end

-- Every press of the mouse or a finger belongs to the walk and the look: a finger in the left third of the view walks like a stick, and any other press looks around.
function FirstPerson:press(ray, pane, phase)
    local x, y, touch = FirstPerson.pointer()
    if phase == 'began' then
        local walks = touch and x < self.stage.x + self.stage.width / 3
        self.touchPress = {x = x, y = y, lastX = x, lastY = y, walks = walks}
        return true
    end
    local press = self.touchPress
    if not press then
        return false
    end
    if phase == 'ended' then
        self.touchPress = nil
        return true
    end
    if not press.walks then
        self:turnHead((x - press.lastX) * FirstPerson.pointerTurn, (y - press.lastY) * FirstPerson.pointerTurn)
    end
    press.lastX, press.lastY = x, y
    return true
end

-- Where the pointer is, the first finger on the screen or else the mouse, and whether it is a finger.
function FirstPerson.pointer()
    local touches = input.touches()
    if #touches > 0 then
        return touches[1].x, touches[1].y, true
    end
    local x, y = input.mousePosition()
    return x, y, false
end

-- Turns the eyes by the amounts in radians, to the right and down.
function FirstPerson:turnHead(right, down)
    self.lookYaw = self.lookYaw - right
    self.lookPitch = m.clamp(self.lookPitch - down, -FirstPerson.lookLimit, FirstPerson.lookLimit)
end

-- Walks by the stick, the keys or the finger that walks, ahead along the turn of the eyes and to their side, and turns by the arrows, the directional pad and the right stick.
function FirstPerson:walk(dt)
    local sideways, back = input.vector('firstPersonWalk')
    local press = self.touchPress
    if press and press.walks then
        sideways = m.clamp((press.lastX - press.x) / FirstPerson.touchReach, -1, 1)
        back = m.clamp((press.lastY - press.y) / FirstPerson.touchReach, -1, 1)
    end
    local turn = input.value('firstPersonTurn')
    local lookX, lookY = input.vector('firstPersonLook')
    self:turnHead((turn + lookX) * FirstPerson.stickTurn * dt, lookY * FirstPerson.stickTurn * dt)

    local ahead = m.vec3(-math.sin(self.lookYaw), 0, -math.cos(self.lookYaw))
    local side = m.vec3(math.cos(self.lookYaw), 0, -math.sin(self.lookYaw))
    local step = (ahead * -back + side * sideways) * (FirstPerson.walkSpeed * dt)
    self.walker = FirstPerson.walkArea:clamp(self.walker + step)
    return step:length()
end

-- Places the eyes where the walker stands and the tool in front of them, swaying a little with each stride, and gives the camera of the tool the place and the turn of the eyes.
function FirstPerson:place(stepped)
    self.stride = self.stride + stepped * 4
    local sway = m.vec3(math.sin(self.stride) * 0.008, math.abs(math.cos(self.stride)) * 0.01, 0)
    local head = self.headCamera
    head.position = self.walker
    head.rotation = m.fromEuler(m.vec3(self.lookPitch, self.lookYaw, 0))
    self.toolCamera.position = head.position
    self.toolCamera.rotation = head.rotation
    local placement = head.worldMatrix
    self.blade.transform = placement * m.compose(FirstPerson.bladeAt + sway, nil, {0.05, 0.05, 0.5})
    self.grip.transform = placement * m.compose(FirstPerson.gripAt + sway, nil, {0.07, 0.09, 0.16})
end

-- How far the eyes stand from the nearer wall.
function FirstPerson:wallDistance()
    local area = FirstPerson.walkArea
    return math.min(self.walker.z - area.min.z, self.walker.x - area.min.x) + 0.15
end

-- The card follows the place of the eyes, the field of view of the tool and the view it draws in, written again only when a value it shows changes.
function FirstPerson:showCode()
    local at = self.walker
    local lines = {string.format('eye.position = m.vec3(%.2f, %.2f, %.2f)', at.x, at.y, at.z)}
    if self.mode == 'apart' then
        lines[#lines + 1] = string.format("local held = graphics3d.newCamera({fieldOfView = %.2f, clear = 'depth', layers = 2})", self.toolCamera.fieldOfView)
        lines[#lines + 1] = 'tool.layers = 2'
    else
        lines[#lines + 1] = 'tool.layers = 1'
    end
    lines[#lines + 1] = 'tool.transform = eye.worldMatrix * m.compose({0.22, -0.16, -0.50})'
    lines[#lines + 1] = 'graphics3d.render(world, eye)'
    if self.mode == 'apart' then
        lines[#lines + 1] = 'graphics3d.render(world, held, {order = 1})'
    end
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function FirstPerson:update(dt)
    FirstPerson.super.update(self, dt)
    if self.stage then
        self:place(self:walk(dt))
    end
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Wall %.2f m away, views %d, draw calls %d', self:wallDistance(), rendering.views3D or 0, rendering.drawCalls or 0))
end

-- Draws the room through the eyes and the tool over it through its own camera, both over the play area, and the stick of a finger that walks, clipped to the play area.
function FirstPerson:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    graphics2d.drawRect(stage, Test.stageColor)
    local area = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    local world = self:renderWorld()
    self.headCamera.viewport = area
    graphics3d.render(world, self.headCamera)
    if self.mode == 'apart' then
        self.toolCamera.viewport = area
        graphics3d.render(world, self.toolCamera, {order = 1})
    end

    local press = self.touchPress
    if press and press.walks then
        graphics2d.beginScreen({order = 2})
        graphics2d.pushClip(stage)
        graphics2d.drawRing(press.x, press.y, FirstPerson.touchReach, 3, '#80FFFFFF')
        graphics2d.drawCircle(press.lastX, press.lastY, 22, '#B0FFFFFF')
    end
end

return FirstPerson
