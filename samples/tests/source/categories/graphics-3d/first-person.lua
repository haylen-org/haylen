-- First-person view: the person walks a closed room under two ceiling lamps with a screwdriver held in front of the camera, up to the walls and away from them. A second camera with a field of view of its own, which clears only the depth, draws the tool over the world, so it never sinks into a wall, or the tool draws with the world, where it sinks into the wall as the camera comes close. The person switches between the two, sets the field of view of the tool, and walks and looks around with the keys, the sticks, the remote, the mouse or a finger. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')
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
FirstPerson.walkArea = m.box3d({-2.15, FirstPerson.eyeHeight, -2.65}, {2.8, FirstPerson.eyeHeight, 4.5})

-- Where the back of the tool sits in front of the eyes, and how the tool turns toward the middle of the view and up.
FirstPerson.toolAt = m.vec3(0.17, -0.115, -0.3)
FirstPerson.toolTurn = m.fromEuler(m.vec3(0.12, 0.3, 0))

-- The parts of the screwdriver along its length from its back: a yellow handle between two rubber bands, a metal ferrule, the shaft and its flat tip, each with its material, its radius or its size in meters and where its middle lies ahead of the back.
FirstPerson.toolParts = {
    {material = 'accent', radius = 0.024, length = 0.13, ahead = 0.075},
    {material = 'rubber', radius = 0.026, length = 0.018, ahead = 0.016},
    {material = 'rubber', radius = 0.026, length = 0.018, ahead = 0.13},
    {material = 'metal', radius = 0.013, length = 0.03, ahead = 0.155},
    {material = 'metal', radius = 0.0065, length = 0.2, ahead = 0.27},
    {material = 'metal', size = m.vec3(0.016, 0.004, 0.03), ahead = 0.38},
}

-- The room: its walls, as boxes of their middle and size, the height of its ceiling and the two lamps under it, each at its place.
FirstPerson.ceiling = 3
FirstPerson.lamps = {m.vec3(0.33, 2.85, -1.6), m.vec3(0.33, 2.85, 2.8)}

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
tool.transform = eye.worldMatrix * m.compose({0.17, -0.115, -0.30})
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
    self:buildRoom(world, layer)
    self:light(world, layer)
    self:buildTool(world)
    self.headCamera = OrbitView.newEye({fieldOfView = 1.2, layers = FirstPerson.worldLayer})
    self.toolCamera = graphics3d.newCamera({fieldOfView = 0.8, nearPlane = 0.05, farPlane = 5, clear = 'depth', exposure = OrbitView.exposure, post = {toneMapping = OrbitView.toneMapping}, layers = FirstPerson.toolLayer})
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

-- The closed room: a floor, four walls of stone and a ceiling, two wooden crates with a yellow one stacked on the larger.
function FirstPerson:buildRoom(world, layer)
    local wall = self:material('stone')
    local wood = self:material('wood')
    local primitives = graphics3d.primitives
    local slab = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.02, segments = 2}))
    local crate = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.06, segments = 3}))
    local height = FirstPerson.ceiling
    world:add({mesh = shapes.floor(20), materials = {self:material('ground')}, layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({0.33, height / 2, -3}, nil, {6, height, 0.4}), layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({-2.5, height / 2, 0.95}, nil, {0.4, height, 8.3}), layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({3.15, height / 2, 0.95}, nil, {0.4, height, 8.3}), layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({0.33, height / 2, 4.9}, nil, {6, height, 0.4}), layers = layer})
    world:add({mesh = slab, materials = {wall}, transform = m.compose({0.33, height + 0.15, 0.95}, nil, {6.1, 0.3, 8.3}), layers = layer})
    world:add({mesh = crate, materials = {wood}, transform = m.compose({1.6, 0.4, -1.8}, m.fromAxisAngle(m.up(), 0.3), {0.8, 0.8, 0.8}), layers = layer})
    world:add({mesh = crate, materials = {wood}, transform = m.compose({-1.5, 0.3, 1.2}, m.fromAxisAngle(m.up(), -0.4), {0.6, 0.6, 0.6}), layers = layer})
    world:add({mesh = crate, materials = {self:material('accent')}, transform = m.compose({1.75, 1.05, -1.75}, m.fromAxisAngle(m.up(), -0.2), {0.5, 0.5, 0.5}), layers = layer})
end

-- The ceiling closes the room to the sun of the stage, so two lamps under it light the room and cast the shadows of the crates, each a warm point light in a metal cup with a glowing bulb, over a dim fill of the light that the walls throw back.
function FirstPerson:light(world, layer)
    local rig = self:rig()
    rig.sun.visible = false
    rig.sky.intensity = 1.2
    local primitives = graphics3d.primitives
    local cup = graphics3d.newMesh(primitives.cylinder({topRadius = 0.12, bottomRadius = 0.2, height = 0.12, radialSegments = 32}))
    local bulb = graphics3d.newMesh(primitives.sphere({radius = 0.07}))
    local glow = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.9, b = 0.72, a = 1}, emissiveStrength = 12})
    for _, at in ipairs(FirstPerson.lamps) do
        world:add({mesh = cup, materials = {self:material('metal')}, transform = m.compose(at + m.vec3(0, 0.08, 0)), castsShadows = false, layers = layer})
        world:add({mesh = bulb, materials = {glow}, transform = m.compose(at), castsShadows = false, layers = layer})
        world:addLight({type = 'point', color = {r = 1, g = 0.93, b = 0.82, a = 1}, intensity = 26, range = 10, position = at - m.vec3(0, 0.1, 0), castsShadows = true})
    end
end

-- The screwdriver, whose parts the eyes place in front of them every frame, drawn in the layer of the tool.
function FirstPerson:buildTool(world)
    local primitives = graphics3d.primitives
    local round = graphics3d.newMesh(primitives.cylinder({topRadius = 1, bottomRadius = 1, height = 1, radialSegments = 32}))
    local flat = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.2, segments = 2}))
    local along = m.fromAxisAngle(m.right(), math.pi / 2)
    local turn = m.compose({0, 0, 0}, FirstPerson.toolTurn)
    self.toolParts = {}
    for index, part in ipairs(FirstPerson.toolParts) do
        local shape = part.size and m.compose({0, 0, -part.ahead}, nil, part.size) or m.compose({0, 0, -part.ahead}, along, {part.radius, part.length, part.radius})
        local mesh = part.size and flat or round
        self.toolParts[index] = {item = world:add({mesh = mesh, materials = {self:material(part.material)}, castsShadows = false, layers = FirstPerson.toolLayer}), shape = turn * shape}
    end
end

-- The hint of the test alone, since the walk and the look take the place of the turn of the orbit view.
function FirstPerson:hint(options)
    return options.hint
end

-- Draws the tool with its own camera, or with the world through the camera of the eyes.
function FirstPerson:show(mode)
    self.mode = mode
    local layer = mode == 'apart' and FirstPerson.toolLayer or FirstPerson.worldLayer
    for _, part in ipairs(self.toolParts) do
        part.item.layers = layer
    end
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
    local placement = head.worldMatrix * m.compose(FirstPerson.toolAt + sway)
    for _, part in ipairs(self.toolParts) do
        part.item.transform = placement * part.shape
    end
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
    lines[#lines + 1] = 'tool.transform = eye.worldMatrix * m.compose({0.17, -0.115, -0.30})'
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
