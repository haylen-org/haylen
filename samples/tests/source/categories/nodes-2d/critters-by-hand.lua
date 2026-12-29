-- Critters by hand: ladybugs that lie over each other and follow a drag, a stag beetle that walks its path in steps of a cell, a bee that a click spins and two fingers turn and size, and an ant under a bush that lets the pointer through. Each one is a node with a component `pointer2d`, which hears the mouse and the fingers by itself and the cursor of the keys, a gamepad or a remote through `graphics2d.point`. An outline tells what lies under the pointer, and a press brings a critter over the others. The automatic run does the same with aims of its own and checks what each critter made of it.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Terrain = require('categories.sprites.terrain')
local Test = require('harness.test')
local runner = require('harness.runner')

local CrittersByHand = haylen.class('CrittersByHand', Test)

CrittersByHand.view = {960, 540}
CrittersByHand.cell = 60

-- The grid of the ground, which reaches past the view on every screen, and the row of its corners that the path follows.
CrittersByHand.columns, CrittersByHand.rows = 48, 24
CrittersByHand.pathRow = 15

-- Where the middle of a critter may go, and how far the stag walks to each side of the middle of its path.
CrittersByHand.field = m.rect2d(-420, -210, 840, 420)
CrittersByHand.walk = 360

-- The area of each critter in the image of the critters and the share of its painted size that it shows at.
CrittersByHand.kinds = {
    ladybug = {source = {216, 0, 211, 184}, scale = 0.6},
    yellow = {source = {0, 0, 211, 185}, scale = 0.6},
    beetle = {source = {432, 0, 259, 177}, scale = 0.6},
    stag = {source = {696, 176, 252, 160}, scale = 0.62},
    ant = {source = {432, 181, 256, 129}, scale = 0.55},
    bee = {source = {696, 0, 218, 172}, scale = 0.75},
}
CrittersByHand.bush = {source = {6, 546, 267, 246}, scale = 0.8}
CrittersByHand.textures = {critters = 'procedural-2d/critters.png', props = 'camera-2d/props.png'}

-- The outlines of a critter under the pointer and of one that a press holds, in pixels of its image.
CrittersByHand.hovered = {outlineWidth = 6, outlineColor = '#FFFFFFFF'}
CrittersByHand.held = {outlineWidth = 9, outlineColor = '#FFFFC93C'}

CrittersByHand.smallest, CrittersByHand.largest = 0.6, 1.4

-- The turns in a second that a click gives the bee, and the share of them that is left a second later.
CrittersByHand.spin = 1.5
CrittersByHand.spinLeft = 0.35

-- The numbers of the aims of the cursor and of the automatic run, beside those of the mouse and the fingers.
CrittersByHand.cursorId = 9
CrittersByHand.runId = 10

-- The frames that the automatic run takes for a drag, and those that it waits between its steps.
CrittersByHand.dragFrames = 20
CrittersByHand.restFrames = 12

CrittersByHand.code = [[
local bug = graphics2d.pointer(ladybug:addComponent('pointer2d', {drag = 'view'}))
bug:on('enter', function() self:outline(ladybug) end, {owner = self})
graphics2d.pointer(stag:addComponent('pointer2d', {drag = 'axis', direction = {1, 0}, snap = 60}))

local pinch = graphics2d.pointer(bee:addComponent('pointer2d', {pinch = true}))
pinch:on('pinch', function(event) bee.scale = {self.size * event.scale, self.size * event.scale} end, {owner = self})

graphics2d.point(tree, cursor, input.pressed('press') and 'down' or 'move', {id = 9})  -- A gamepad.]]

assets.defineGroups({groups = {crittersByHand = {
    {path = 'procedural-2d/critters.png', options = Terrain.textureOptions},
    {path = 'camera-2d/props.png', options = Terrain.textureOptions},
    {path = 'tiled/tiles/terrain.png', options = Terrain.textureOptions},
    {path = 'tiled/tiles/transitions.png', options = Terrain.textureOptions},
}}})

function CrittersByHand:load(context)
    context:preloadAsync('crittersByHand'):await()
end

function CrittersByHand:unload()
    assets.unloadGroup('crittersByHand')
end

function CrittersByHand:enter()
    self.tree = nodes2d.tree(scene.world(self))
    self.critters = {}
    self.turns, self.size = 0, 1
    self.results = Results(self.entry.code)
    self:buildGround()
    self:buildCritters()
    self:frame{
        code = CrittersByHand.code,
        view = CrittersByHand.view,
        pointer = true,
        hint = 'Drag the ladybugs over each other, pull the stag along its path, fetch the ant from under the bush and click or pinch the bee.',
        controls = {
            ui.formField{label = 'Size of the bee', ui.slider{id = 'size', min = CrittersByHand.smallest, max = CrittersByHand.largest, value = 1, showValue = true, decimals = 2, onChange = function(event) self:sizeBee(event.value) end}},
            ui.button{id = 'tidy', text = 'Put the critters back', onClick = function() self:tidy() end},
            ui.label{text = 'The bush has no component, so a press goes through it to the ant.', color = 'textMuted'},
        },
    }
    if runner.current == self then
        self.run = coroutine.wrap(function() return self:playRun() end)
    end
end

function CrittersByHand:buildGround()
    local cell, columns, rows = CrittersByHand.cell, CrittersByHand.columns, CrittersByHand.rows
    self.grass, self.edges = Terrain.bake(columns, rows, cell, -columns * cell / 2, -rows * cell / 2, function(_, row)
        return row == CrittersByHand.pathRow and Terrain.path or Terrain.grass
    end)
end

function CrittersByHand:buildCritters()
    self.ladybug = self:critter('ladybug', 'the red ladybug', {-70, -90}, {drag = 'view'})
    self.yellow = self:critter('yellow', 'the yellow ladybug', {-5, -60}, {drag = 'view'})
    self.beetle = self:critter('beetle', 'the beetle', {70, -100}, {drag = 'view'})
    self.ant = self:critter('ant', 'the ant', {-270, -60}, {drag = 'view'})
    local pathY = (CrittersByHand.pathRow - CrittersByHand.rows / 2) * CrittersByHand.cell
    self.stag = self:critter('stag', 'the stag beetle', {-240, pathY}, {drag = 'axis', direction = {1, 0}, snap = CrittersByHand.cell})
    self.bee = self:critter('bee', 'the bee', {300, -70}, {pinch = true, capture = true})
    self.bee.pointer:on('click', function() self.turns = CrittersByHand.spin end, {owner = self})
    self.bee.pointer:on('pinchStart', function() self.pinchFrom, self.turnFrom, self.turns = self.size, self.bee.node.rotation, 0 end, {owner = self})
    self.bee.pointer:on('pinch', function(event)
        self:sizeBee(self.pinchFrom * event.scale)
        self:set('size', {value = self.size})
        self.bee.node.rotation = self.turnFrom + event.rotation
    end, {owner = self})
    self.tree:add({name = 'the bush', x = -330, y = -90, layer = 2, components = {sprite2d = CrittersByHand.sprite('props', CrittersByHand.bush)}})
end

-- The properties of the sprite of a part of an image at the share of its painted size.
function CrittersByHand.sprite(texture, kind)
    return {texture = CrittersByHand.textures[texture], filter = 'linear', source = kind.source, size = {kind.source[3] * kind.scale, kind.source[4] * kind.scale}}
end

-- Adds a critter that hears the pointers with the options of its component `pointer2d`, that the pointer outlines and that a press brings over the others.
function CrittersByHand:critter(kind, name, home, options)
    local node = self.tree:add({name = name, x = home[1], y = home[2], components = {sprite2d = CrittersByHand.sprite('critters', CrittersByHand.kinds[kind])}})
    local critter = {name = name, node = node, home = home, width = CrittersByHand.kinds[kind].source[3] * CrittersByHand.kinds[kind].scale, sprite = node:component('sprite2d'), pointer = graphics2d.pointer(node:addComponent('pointer2d', options))}
    self.critters[#self.critters + 1] = critter
    for _, event in ipairs({'enter', 'leave', 'release'}) do
        critter.pointer:on(event, function() self:outline(critter) end, {owner = self})
    end
    critter.pointer:on('press', function() self:raise(critter) end, {owner = self})
    critter.pointer:on('drag', function() self:keepInside(critter) end, {owner = self})
    return critter
end

function CrittersByHand:outline(critter)
    local sprite = graphics2d.sprite(critter.sprite)
    sprite.effect = critter.pointer.pressed and CrittersByHand.held or critter.pointer.hovered and CrittersByHand.hovered or {}
    graphics2d.setSprite(critter.sprite, sprite)
end

-- The critter that was pressed last draws over the others, so it is also the one that the next press meets there.
function CrittersByHand:raise(critter)
    for _, each in ipairs(self.critters) do
        each.node.layer = each == critter and 1 or 0
    end
    self.front = critter
    self:outline(critter)
end

-- The engine moves the node before its listener hears of the drag, so the listener has the last word about its place.
function CrittersByHand:keepInside(critter)
    local at, field = critter.node.position, CrittersByHand.field
    local reach = critter == self.stag and CrittersByHand.walk or field:right()
    critter.node.position = {m.clamp(at.x, -reach, reach), m.clamp(at.y, field.y, field:bottom())}
end

function CrittersByHand:sizeBee(size)
    self.size = m.clamp(size, CrittersByHand.smallest, CrittersByHand.largest)
    self.bee.node.scale = {self.size, self.size}
end

function CrittersByHand:tidy()
    for _, critter in ipairs(self.critters) do
        critter.pointer:cancel()
        critter.node.position = critter.home
        critter.node.layer = 0
    end
    self.front, self.turns = nil, 0
    self.bee.node.rotation = 0
    self:sizeBee(1)
    self:set('size', {value = 1})
end

-- The mouse and the fingers reach the critters through the canvas by themselves, so only the cursor of the keys, a gamepad or a remote aims here.
function CrittersByHand:followCursor()
    local cursor, aim = self.pointer, {id = CrittersByHand.cursorId}
    if cursor.steered then
        local kind = cursor.pressed and 'down' or cursor.released and 'up' or 'move'
        graphics2d.point(self.tree, {cursor.worldX, cursor.worldY}, kind, aim)
    elseif self.aims then
        graphics2d.point(self.tree, {cursor.worldX, cursor.worldY}, 'leave', aim)
    end
    self.aims = cursor.steered
end

function CrittersByHand.wait(frames)
    for _ = 1, frames do
        coroutine.yield()
    end
end

-- Presses at a point with an aim of the run, drags it by a way and lets go there, or clicks without a way.
function CrittersByHand:reach(from, way)
    local aim = {id = CrittersByHand.runId}
    graphics2d.point(self.tree, from, 'down', aim)
    coroutine.yield()
    if way then
        for frame = 1, CrittersByHand.dragFrames do
            graphics2d.point(self.tree, from + way * (frame / CrittersByHand.dragFrames), 'move', aim)
            coroutine.yield()
        end
    end
    local last = way and from + way or from
    graphics2d.point(self.tree, last, 'up', aim)
    graphics2d.point(self.tree, last, 'leave', aim)
    CrittersByHand.wait(CrittersByHand.restFrames)
end

-- Two fingers of the run land on both sides of the bee, spread and turn around its middle.
function CrittersByHand:pinchBee(scale, turn)
    local middle, reach = self.bee.node.position, 40
    for frame = 0, CrittersByHand.dragFrames + 1 do
        local share = math.min(1, frame / CrittersByHand.dragFrames)
        local angle = turn * share
        local arm = m.vec2(math.cos(angle), math.sin(angle)) * (reach * m.lerp(1, scale, share))
        local kind = frame == 0 and 'down' or frame > CrittersByHand.dragFrames and 'up' or 'move'
        for finger, side in ipairs({-1, 1}) do
            graphics2d.point(self.tree, middle + arm * side, kind, {id = CrittersByHand.runId + finger, device = 'touch'})
        end
        coroutine.yield()
    end
end

function CrittersByHand:check(key, passed, name, detail, ...)
    self.results:set(key, passed and 'pass' or 'fail', name, string.format(detail, ...))
end

-- The run does with aims of its own what a person does with the pointer, checks what each critter made of it and puts them back.
function CrittersByHand:playRun()
    CrittersByHand.wait(CrittersByHand.restFrames)
    local both = m.vec2(-35, -75)
    self:reach(both)
    self:check('top', self.front == self.yellow, 'The critter on top hears the press', 'A press where both ladybugs lie reached %s.', self.front and self.front.name or 'none')
    self:reach(m.vec2(-110, -100))
    self:reach(both)
    self:check('raised', self.front == self.ladybug, 'A raised critter hears it next', 'The same press reached %s once the red ladybug lay on top.', self.front and self.front.name or 'none')

    self:reach(self.stag.node.position, m.vec2(200, -80))
    local right, up = self.stag.node.position.x - self.stag.home[1], self.stag.home[2] - self.stag.node.position.y
    self:check('steps', math.abs(right - 180) < 0.01 and math.abs(up) < 0.01, 'The stag walks its path in steps', 'A drag of 200 to the right and 80 up moved it by %.0f and %.0f.', right, up)

    self:reach(m.vec2(-290, -60), m.vec2(130, 90))
    local ant = self.ant.node.position
    self:check('through', math.abs(ant.x + 140) < 0.01 and math.abs(ant.y - 30) < 0.01, 'A press goes through the bush', 'The drag brought the ant to %.0f, %.0f.', ant.x, ant.y)

    self:pinchBee(1.25, 0.6)
    self:check('pinch', math.abs(self.size - 1.25) < 0.02 and math.abs(self.bee.node.rotation - 0.6) < 0.02, 'Two fingers turn and size the bee', 'It is %.2f times as large and turned by %.2f radians.', self.size, self.bee.node.rotation)
    CrittersByHand.wait(CrittersByHand.restFrames)
    self:reach(self.bee.node.position)
    self:check('click', self.turns > 0, 'A click spins the bee', 'It turns %.1f times a second.', self.turns)
    CrittersByHand.wait(CrittersByHand.restFrames * 2)
    self:tidy()
    return true
end

-- The run waits for the pictures of the page too, which load before its first step.
function CrittersByHand:isTouring()
    return runner.current == self and not self.toured
end

function CrittersByHand:update(dt)
    CrittersByHand.super.update(self, dt)
    if not self.area then
        return
    end
    self:followCursor()
    if self.run and self.run() then
        self.run, self.toured = nil, true
    end
    self.turns = self.turns * CrittersByHand.spinLeft ^ dt
    if self.turns > 0.01 then
        self.bee.node.rotation = (self.bee.node.rotation + self.turns * dt * math.pi * 2) % (math.pi * 2)
    end

    local under = 'nothing'
    for _, critter in ipairs(self.critters) do
        under = critter.pointer.hovered and critter.name or under
    end
    self:status(string.format('The pointer is over %s, and %s lies on top. The bee is %.2f times as large.', under, self.front and self.front.name or 'no critter that you pressed', self.size))
end

function CrittersByHand:draw()
    graphics2d.drawStatic(self.grass, 0, 0, {layer = -20})
    graphics2d.drawStatic(self.edges, 0, 0, {layer = -19})
    for _, critter in ipairs(self.critters) do
        local at = critter.node.position
        local radius = critter.width * 0.42 * critter.node.scaleX
        graphics2d.drawEllipse(at.x + 6, at.y + 14, radius, radius * 0.78, '#40102008', {layer = -1})
    end
    self.tree:draw()
end

return CrittersByHand
