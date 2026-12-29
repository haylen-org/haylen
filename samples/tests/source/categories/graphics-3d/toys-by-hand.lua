-- Toys by hand: three blocks that a drag slides over the floor in steps, a drawer that slides on its rails until it stops and a ball that a click spins and two fingers blow up. Each one is a node with a component `pointer3d`, which hears the mouse, the fingers and the aim cursor by itself, and an outline tells what lies under the pointer and what the person picked, by a click or by a rectangle drawn over the scene. Blocks that are picked together move together. The automatic run slides a block, pulls the drawer past its stop, clicks and pinches the ball and draws a rectangle around the blocks through rays of its own.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local runner = require('harness.runner')

local ToysByHand = haylen.class('ToysByHand', Stage3D)

ToysByHand.bounds = m.box3d({-1.65, 0, -0.65}, {1.65, 0.85, 0.75})
ToysByHand.yaw = math.rad(-18)
ToysByHand.pitch = math.rad(24)

-- The outline of what lies under the pointer and of what the person picked.
ToysByHand.hovered = {color = '#FFFFFFFF', width = 2, hiddenOpacity = 0}
ToysByHand.picked = {color = '#FFFFC93C', width = 4, hiddenOpacity = 0.6}

-- The steps of a slide and how far from the middle of the floor a block may go, in meters.
ToysByHand.step = 0.25
ToysByHand.reach = m.vec2(2, 1.25)

-- Where the chest stands, the size of its body, the height of the middle of its drawer and how far the drawer opens, in meters.
ToysByHand.chestPoint = m.vec3(-1.1, 0, -0.3)
ToysByHand.chestSize = m.vec3(0.95, 0.62, 0.6)
ToysByHand.drawerHeight = 0.33
ToysByHand.opening = 0.42

-- The ball on its ring: the point where they stand, the radius of the ball, the radius of the ring and of its tube in meters, and the smallest and the largest size of the ball.
ToysByHand.ballPoint = m.vec3(1.15, 0, -0.25)
ToysByHand.ballRadius = 0.28
ToysByHand.ringRadius = 0.17
ToysByHand.ringTube = 0.05
ToysByHand.smallest = 0.6
ToysByHand.largest = 1.4

-- The turns in a second that a click gives the ball, and the share of them that is left a second later.
ToysByHand.spin = 1.5
ToysByHand.spinLeft = 0.35

-- The numbers of the pointers that the aim cursor and the automatic run cast, beside the mouse and the fingers of the person.
ToysByHand.cursorId = 9
ToysByHand.runId = 10

-- The frames that the automatic run takes for a drag, and those that it waits for the camera and between its steps.
ToysByHand.dragFrames = 20
ToysByHand.settleFrames = 40
ToysByHand.restFrames = 15

ToysByHand.floorItems = {{id = 'turn', text = 'Turns the view'}, {id = 'select', text = 'Draws a rectangle'}}

ToysByHand.code = [[
local block = graphics3d.pointer(cube:addComponent('pointer3d', {drag = 'plane', direction = m.up(), snap = 0.25}))
block:on('enter', function() graphics3d.setOutline(cube, true) end, {owner = self})

local pinch = graphics3d.pointer(ball:addComponent('pointer3d', {pinch = true}))
pinch:on('click', function() self:spinBall() end, {owner = self})
pinch:on('pinch', function(event) ball.scale = self.size * event.scale end, {owner = self})

local picked = tree:pickRect(camera, m.rect2d(200, 100, 300, 240), {whole = true})]]

function ToysByHand:enter()
    self.toys = {}
    self.floor = 'turn'
    self.whole = true
    self.turns, self.angle, self.size = 0, 0, 1
    self.results = Results(self.entry.code)
    self:look({bounds = ToysByHand.bounds, yaw = ToysByHand.yaw, pitch = ToysByHand.pitch})
    self:ground()
    self.world = self:renderWorld()
    self.tree = nodes3d.tree(self:nodesWorld())
    self:buildBlocks()
    self:buildChest()
    self:buildBall()

    self:label({node = self.drum.node, text = 'Blocks slide in steps', box = m.box3d({-0.2, 0, -0.2}, {0.2, 0.36, 0.2}), side = 'above'})
    self:label({at = ToysByHand.chestPoint + m.vec3(0, ToysByHand.chestSize.y, 0), text = 'The drawer stops at its end', size = 0.1, side = 'above'})
    self:label({at = ToysByHand.ballPoint + m.vec3(0, 0.55, 0), text = 'Click to spin, pinch to blow up', size = 0.15, side = 'above'})
    self:legend({{ToysByHand.hovered.color, 'Under the pointer'}, {ToysByHand.picked.color, 'Picked'}})
    self:frame({
        hint = 'Drag a block over the floor, pull the drawer and click or pinch the ball. A click picks a toy, and with Shift it adds one, while a rectangle picks several at once. Blocks that are picked together move together. Hold the action button to drag from the aim cursor.',
        act = 'Click a toy',
        code = ToysByHand.code,
        controls = {
            ui.formField{label = 'A drag over the floor', ui.stepper{id = 'floor', items = ToysByHand.floorItems, selected = self.floor, loop = true, onChange = function(event) self.floor = event.selected end}},
            ui.toggle{id = 'whole', text = 'Pick only what fits in the rectangle', checked = self.whole, onChange = function(event) self.whole = event.checked end},
            ui.formField{label = 'Size of the ball', ui.slider{id = 'size', min = ToysByHand.smallest, max = ToysByHand.largest, value = 1, showValue = true, decimals = 2, onChange = function(event) self:sizeBall(event.value) end}},
            ui.button{id = 'tidy', text = 'Put the toys back', onClick = function() self:tidy() end},
        },
    })
    if runner.current == self then
        self.run = coroutine.wrap(function() return self:playRun() end)
    end
end

-- Shows a mesh of one material at a node.
function ToysByHand:show(node, data, material)
    graphics3d.setMesh(node:addComponent('mesh3d'), graphics3d.newMesh(data, {pickable = true}), {self:material(material)})
end

-- Makes a node a toy that hears the pointers with the options of its component `pointer3d`, and which the pointer outlines and a click picks.
function ToysByHand:toy(name, node, options)
    local toy = {name = name, node = node, home = node.position, pointer = graphics3d.pointer(node:addComponent('pointer3d', options))}
    self.toys[#self.toys + 1] = toy
    toy.pointer:on('enter', function() self:outline() end, {owner = self})
    toy.pointer:on('leave', function() self:outline() end, {owner = self})
    toy.pointer:on('click', function(event) self:pick({toy}, event.modifiers.shift) end, {owner = self})
    return toy
end

-- Three wooden blocks with round edges, each with its origin on the floor.
function ToysByHand:buildBlocks()
    local cube = graphics3d.primitives.roundedBox({size = m.vec3(0.36, 0.36, 0.36), radius = 0.04, segments = 5})
    local drum = graphics3d.primitives.lathe({m.vec2(0, 0), m.vec2(0.17, 0), m.vec2(0.195, 0.025), m.vec2(0.195, 0.335), m.vec2(0.17, 0.36), m.vec2(0, 0.36)}, {segments = 64})
    local cone = graphics3d.primitives.lathe({m.vec2(0, 0), m.vec2(0.2, 0), m.vec2(0.215, 0.03), m.vec2(0.035, 0.44), m.vec2(0, 0.46)}, {segments = 64})
    self.cube = self:block('the cube', graphics3d.meshTools.merge({{mesh = cube, transform = m.compose({0, 0.18, 0})}}), 'body', m.vec3(-0.25, 0, 0.5))
    self.drum = self:block('the drum', drum, 'bad', m.vec3(0.25, 0, 0))
    self.cone = self:block('the cone', cone, 'good', m.vec3(0.5, 0, 0.5))
end

-- A block slides on the plane of the floor, and the other picked blocks go with it by the same way. The press notes where they stand, so a drag that ends as cancelled puts every one of them back.
function ToysByHand:block(name, data, material, place)
    local node = self.tree:add({name = name, position = place})
    self:show(node, data, material)
    local toy = self:toy(name, node, {drag = 'plane', direction = m.up(), snap = ToysByHand.step})
    toy.slides = true
    toy.pointer:on('press', function() self:grab(toy) end, {owner = self})
    toy.pointer:on('drag', function(event) self:slide(event.travel) end, {owner = self})
    toy.pointer:on('dragEnd', function(event)
        if event.cancelled then
            self:slide(m.vec3(0, 0, 0))
        end
    end, {owner = self})
    return toy
end

function ToysByHand:grab(toy)
    self.grabbed = {}
    for _, each in ipairs(self.toys) do
        if each == toy or toy.picked and each.picked and each.slides then
            self.grabbed[#self.grabbed + 1] = {node = each.node, from = each.node.position}
        end
    end
end

function ToysByHand:slide(travel)
    local reach = ToysByHand.reach
    for _, each in ipairs(self.grabbed) do
        local at = each.from + travel
        each.node.position = m.vec3(m.clamp(at.x, -reach.x, reach.x), at.y, m.clamp(at.z, -reach.y, reach.y))
    end
end

-- A chest of wood that is open at its front, and the drawer in it, whose component tells how far the person pulls while the test moves the node, so the drawer stops at its end.
function ToysByHand:buildChest()
    local size, wall = ToysByHand.chestSize, 0.05
    local side = graphics3d.primitives.roundedBox({size = m.vec3(wall, size.y, size.z), radius = 0.015, segments = 3})
    local shelf = graphics3d.primitives.roundedBox({size = m.vec3(size.x - wall, wall, size.z - 0.02), radius = 0.012, segments = 3})
    local back = graphics3d.primitives.box({size = m.vec3(size.x - wall, size.y - wall, 0.03)})
    local lid = graphics3d.primitives.roundedBox({size = m.vec3(size.x + 0.08, 0.06, size.z + 0.06), radius = 0.025, segments = 4})
    local bottom = 0.09
    local body = graphics3d.meshTools.merge({
        {mesh = side, transform = m.compose({-(size.x - wall) / 2, size.y / 2, 0})},
        {mesh = side, transform = m.compose({(size.x - wall) / 2, size.y / 2, 0})},
        {mesh = shelf, transform = m.compose({0, bottom, 0})},
        {mesh = back, transform = m.compose({0, size.y / 2, -size.z / 2 + 0.03})},
        {mesh = lid, transform = m.compose({0, size.y, 0})},
    })
    local chest = self.tree:add({name = 'the chest', position = ToysByHand.chestPoint})
    self:show(chest, body, 'wood')

    local width, height, depth = size.x - wall * 2 - 0.03, 0.4, size.z - 0.08
    local front = graphics3d.primitives.roundedBox({size = m.vec3(width, height, 0.05), radius = 0.02, segments = 4})
    local rail = graphics3d.primitives.box({size = m.vec3(0.03, height - 0.12, depth)})
    local floor = graphics3d.primitives.box({size = m.vec3(width - 0.04, 0.03, depth)})
    local rear = graphics3d.primitives.box({size = m.vec3(width - 0.04, height - 0.12, 0.03)})
    local tray = graphics3d.meshTools.merge({
        {mesh = front, transform = m.compose({0, 0, depth / 2})},
        {mesh = rail, transform = m.compose({-width / 2 + 0.035, -0.03, 0})},
        {mesh = rail, transform = m.compose({width / 2 - 0.035, -0.03, 0})},
        {mesh = floor, transform = m.compose({0, -height / 2 + 0.045, 0})},
        {mesh = rear, transform = m.compose({0, -0.03, -depth / 2 + 0.015})},
    })
    local node = chest:add({name = 'the drawer', position = m.vec3(0, ToysByHand.drawerHeight, 0.03)})
    self:show(node, tray, 'stone')
    self.knob = node:add({name = 'Knob', position = m.vec3(0, 0, depth / 2 + 0.06)})
    self:show(self.knob, graphics3d.primitives.sphere({radius = 0.05, widthSegments = 32, heightSegments = 16}), 'accent')

    self.drawer = self:toy('the drawer', node, {drag = 'axis', direction = m.vec3(0, 0, 1), space = 'local', moves = false})
    self.drawer.pointer:on('press', function() self.openFrom = self:opened() end, {owner = self})
    self.drawer.pointer:on('drag', function(event) self:open(self.openFrom + event.travel.z) end, {owner = self})
end

-- How far the drawer stands open, in meters.
function ToysByHand:opened()
    return self.drawer.node.position.z - self.drawer.home.z
end

function ToysByHand:open(meters)
    self.drawer.node.position = self.drawer.home + m.vec3(0, 0, m.clamp(meters, 0, ToysByHand.opening))
end

-- A striped ball on a wooden ring, whose component keeps the pointer, so the camera rests while two fingers pinch it.
function ToysByHand:buildBall()
    local at = ToysByHand.ballPoint
    local ring = self.tree:add({name = 'the ring', position = at + m.vec3(0, ToysByHand.ringTube, 0)})
    self:show(ring, graphics3d.primitives.torus({radius = ToysByHand.ringRadius, tube = ToysByHand.ringTube, radialSegments = 24, tubularSegments = 64}), 'wood')
    local node = self.tree:add({name = 'the ball', position = at})
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = ToysByHand.ballRadius, widthSegments = 64, heightSegments = 32}), {pickable = true})
    graphics3d.setMesh(node:addComponent('mesh3d'), ball, {graphics3d.newMaterial({baseColorTexture = ToysByHand.stripes(), roughness = 0.45})})
    self.ball = self:toy('the ball', node, {pinch = true, capture = true})
    self.ball.pointer:on('click', function() self.turns = ToysByHand.spin end, {owner = self})
    self.ball.pointer:on('pinchStart', function() self.pinchFrom = self.size end, {owner = self})
    self.ball.pointer:on('pinch', function(event)
        self:sizeBall(self.pinchFrom * event.scale)
        self:set('size', {value = self.size})
    end, {owner = self})
    self:sizeBall(1)
end

-- The picture of the ball: eight stripes from pole to pole in colors of the palette.
function ToysByHand.stripes()
    local colors = Stage3D.paletteColors({'accent', 'stone', 'bad', 'stone', 'body', 'stone', 'good', 'stone'})
    local width, height = 512, 8
    local image = graphics.newImage(width, height)
    for column = 0, width - 1 do
        local color = colors[column * #colors // width + 1]
        for row = 0, height - 1 do
            image:setPixel(column, row, color)
        end
    end
    return graphics.newTexture(image, {filter = 'linear', mipmaps = true})
end

-- Sizes the ball and rests it on the tube of the ring, which a larger ball touches farther up its side.
function ToysByHand:sizeBall(size)
    self.size = m.clamp(size, ToysByHand.smallest, ToysByHand.largest)
    self.ball.node.scale = m.vec3(self.size, self.size, self.size)
    local reach = ToysByHand.ballRadius * self.size + ToysByHand.ringTube
    self.ball.node.position = ToysByHand.ballPoint + m.vec3(0, ToysByHand.ringTube + math.sqrt(reach ^ 2 - ToysByHand.ringRadius ^ 2), 0)
end

-- Picks the toys of a list, alone or with those that were picked before.
function ToysByHand:pick(toys, adding)
    for _, toy in ipairs(self.toys) do
        toy.picked = adding and toy.picked or false
    end
    for _, toy in ipairs(toys) do
        toy.picked = true
    end
    self:outline()
end

function ToysByHand:outline()
    for _, toy in ipairs(self.toys) do
        graphics3d.setOutline(toy.node, toy.picked and ToysByHand.picked or toy.pointer.hovered and ToysByHand.hovered or nil)
    end
end

-- Picks the toys that the rectangle of the screen reaches, or lets go of every one with a rectangle that holds none.
function ToysByHand:pickRect(rect)
    local found = {}
    for _, node in ipairs(self.tree:pickRect(self:eye(), rect, {whole = self.whole})) do
        for _, toy in ipairs(self.toys) do
            if toy.node == node then
                found[#found + 1] = toy
            end
        end
    end
    self:pick(found, false)
    return found
end

function ToysByHand:tidy()
    for _, toy in ipairs(self.toys) do
        toy.pointer:cancel()
        toy.node.position = toy.home
    end
    self:sizeBall(1)
    self:set('size', {value = 1})
    self:pick({}, false)
end

-- A tap beside the toys lets go of what is picked, and a short press of the action button clicks what the aim cursor points at.
function ToysByHand:act(ray)
    if self.world:point(ray, 'down', {id = ToysByHand.cursorId}) then
        self.world:point(ray, 'up', {id = ToysByHand.cursorId})
    else
        self:pick({}, false)
    end
end

-- A long press of the action button holds the toy under the aim cursor while the directions drag it, or stretches the rectangle from there.
function ToysByHand:hold(ray, pane, phase)
    local at = self.input:aimPoint()
    if phase == 'began' then
        self.aiming = self.world:point(ray, 'down', {id = ToysByHand.cursorId})
        return self.aiming or self:press(ray, pane, phase, at.x, at.y)
    end
    if self.aiming then
        self.world:point(ray, phase == 'moved' and 'move' or 'up', {id = ToysByHand.cursorId})
    else
        self:press(ray, pane, phase, at.x, at.y)
    end
    return true
end

-- A press beside the toys stretches the rectangle of the selection while the control says so.
function ToysByHand:press(_, _, phase, x, y)
    if phase == 'began' then
        if self.floor ~= 'select' then
            return false
        end
        self.from = m.vec2(x, y)
    end
    self.rect = m.rect2d(self.from.x, self.from.y, x - self.from.x, y - self.from.y)
    if phase == 'ended' then
        self:pickRect(self.rect)
        self.rect = nil
    end
    return true
end

-- The aim cursor hovers over the toys while the keys, a gamepad or a remote move it.
function ToysByHand:followCursor()
    local device = input.lastDevice()
    local shows = device ~= 'mouse' and device ~= 'touch' and runner.current ~= self
    if shows and not self.input.held then
        self.world:point(self.input:aimRay(), 'move', {id = ToysByHand.cursorId})
    elseif self.cursorShows and not shows then
        self.world:point(self.input:aimRay(), 'leave', {id = ToysByHand.cursorId})
    end
    self.cursorShows = shows
end

-- The ray from the camera through a point of the world.
function ToysByHand:rayTo(point)
    local eye = self:eye().position
    return m.ray3d(eye, (point - eye):normalized())
end

function ToysByHand.wait(frames)
    for _ = 1, frames do
        coroutine.yield()
    end
end

-- Clicks a point of the world with a pointer of the run.
function ToysByHand:clickAt(point)
    local aim = {id = ToysByHand.runId}
    self.world:point(self:rayTo(point), 'down', aim)
    coroutine.yield()
    self.world:point(self:rayTo(point), 'up', aim)
    self.world:point(self:rayTo(point), 'leave', aim)
end

-- Drags a pointer of the run from a point of the world by a way, one step in each frame.
function ToysByHand:dragBy(from, way)
    local aim = {id = ToysByHand.runId}
    self.world:point(self:rayTo(from), 'down', aim)
    for frame = 1, ToysByHand.dragFrames do
        coroutine.yield()
        self.world:point(self:rayTo(from + way * (frame / ToysByHand.dragFrames)), 'move', aim)
    end
    self.world:point(self:rayTo(from + way), 'up', aim)
    self.world:point(self:rayTo(from + way), 'leave', aim)
end

-- The run does with rays what a person does with the pointer, checks what each toy made of it and puts the toys back.
function ToysByHand:playRun()
    ToysByHand.wait(ToysByHand.settleFrames)
    self:dragBy(self.cube.node.position + m.vec3(0, 0.36, 0), m.vec3(-0.45, 0, 0.3))
    local way = self.cube.node.position - self.cube.home
    self.results:set('slide', (way - m.vec3(-0.5, 0, 0.25)):length() < 1.0e-3 and 'pass' or 'fail', 'A block slides in steps', string.format('A drag of 0.45 and 0.30 meters slid the cube by %.2f and %.2f meters.', -way.x, way.z))

    ToysByHand.wait(ToysByHand.restFrames)
    self:dragBy(self.knob.worldPosition, m.vec3(0, 0, 0.6))
    self.results:set('drawer', math.abs(self:opened() - ToysByHand.opening) < 1.0e-3 and 'pass' or 'fail', 'The drawer stops at its end', string.format('A pull of 0.60 meters opened the drawer by %.2f of %.2f meters.', self:opened(), ToysByHand.opening))

    ToysByHand.wait(ToysByHand.restFrames)
    self:clickAt(self.ball.node.position)
    self.results:set('click', self.turns > 0 and self.ball.picked and 'pass' or 'fail', 'A click reaches the ball', string.format('The ball turns %.1f times a second and is %s.', self.turns, self.ball.picked and 'picked' or 'not picked'))
    ToysByHand.wait(ToysByHand.restFrames)
    self:pinchBall(0.08, 0.1)
    self.results:set('pinch', math.abs(self.size - 1.25) < 0.02 and 'pass' or 'fail', 'Two fingers blow up the ball', string.format('Fingers that spread to 1.25 times their distance made the ball %.2f times as large.', self.size))

    ToysByHand.wait(ToysByHand.restFrames)
    local found = self:pickRect(self:blocksRect())
    local blocks = 0
    for _, toy in ipairs(found) do
        blocks = blocks + (toy.slides and 1 or 0)
    end
    self.results:set('rect', #found == 3 and blocks == 3 and 'pass' or 'fail', 'A rectangle picks the blocks', string.format('The rectangle around the blocks picked %d toys, %d of them blocks.', #found, blocks))
    ToysByHand.wait(ToysByHand.settleFrames)
    self:tidy()
    return true
end

-- Two fingers of the run land on the ball at a distance from its middle and spread to another one.
function ToysByHand:pinchBall(from, to)
    local middle = self.ball.node.position
    local toward = (self:eye().position - middle):normalized()
    local across = m.up():cross(toward):normalized()
    for frame = 0, ToysByHand.dragFrames do
        for finger, side in ipairs({-1, 1}) do
            local point = middle + toward * ToysByHand.ballRadius + across * (side * m.lerp(from, to, frame / ToysByHand.dragFrames))
            self.world:point(self:rayTo(point), frame == 0 and 'down' or 'move', {id = ToysByHand.runId + finger, device = 'touch'})
        end
        coroutine.yield()
    end
    for finger, side in ipairs({-1, 1}) do
        local point = middle + toward * ToysByHand.ballRadius + across * (side * to)
        self.world:point(self:rayTo(point), 'up', {id = ToysByHand.runId + finger, device = 'touch'})
    end
end

-- The rectangle of the screen around the three blocks with some room.
function ToysByHand:blocksRect()
    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for _, toy in ipairs({self.cube, self.drum, self.cone}) do
        local box = self:screenBox(graphics3d.bounds(toy.node))
        left, top = math.min(left, box.x), math.min(top, box.y)
        right, bottom = math.max(right, box.x + box.width), math.max(bottom, box.y + box.height)
    end
    local room = 8
    return m.rect2d(left - room, top - room, right - left + room * 2, bottom - top + room * 2)
end

function ToysByHand:hasPendingSteps()
    return self.run ~= nil
end

function ToysByHand:update(dt)
    ToysByHand.super.update(self, dt)
    if not self.stage then
        return
    end
    self:followCursor()
    if self.run and self.run() then
        self.run = nil
    end
    self.turns = self.turns * ToysByHand.spinLeft ^ dt
    self.angle = (self.angle + self.turns * dt * math.pi * 2) % (math.pi * 2)
    self.ball.node.rotation = m.fromAxisAngle(m.up(), self.angle)

    local under, picked = 'nothing', {}
    for _, toy in ipairs(self.toys) do
        under = toy.pointer.hovered and toy.name or under
        if toy.picked then
            picked[#picked + 1] = toy.name
        end
    end
    self:status(string.format('The pointer is over %s and %s picked', under, #picked > 0 and table.concat(picked, ', ') .. (#picked > 1 and ' are' or ' is') or 'nothing is'))
end

-- Draws the rectangle of the selection over the scene.
function ToysByHand:draw()
    if self.rect then
        graphics2d.drawRect(self.rect, '#33FFC93C', {layer = 55})
        graphics2d.drawRectOutline(self.rect, 2, ToysByHand.picked.color, {layer = 56})
    end
end

return ToysByHand
