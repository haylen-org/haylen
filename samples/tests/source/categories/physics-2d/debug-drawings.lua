-- Debug drawings: crates drawn as sprites fall on the ground next to a barrel that swings from a wooden post and a pair of coins on a spring, while the drawings of "haylen.debug" switch on and off. The test opens with the drawing "physics2d", which outlines every body, shape, joint and contact of the world, and the drawer of the test, which marks the center of every body, switched on. The drawing "bounds2d" outlines every sprite with the path of its texture, all over the canvas they belong to, and the full statistics show the debug overlay with the scenes of the stack and a checkbox for every drawing.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Results = require('harness.results')
local Scenery = require('categories.physics-2d.scenery')

local DebugDrawings = haylen.class('DebugDrawings', PhysicsTest)

DebugDrawings.drawer = 'centers'
DebugDrawings.crates = 14
DebugDrawings.crate = 60
DebugDrawings.ground = 360
DebugDrawings.pivot = {520, -300}
-- The barrel hangs from the arm of a wooden post that stands on the ground at this place.
DebugDrawings.post = 770
DebugDrawings.modes = {{id = 'off', text = 'Off'}, {id = 'compact', text = 'Compact'}, {id = 'full', text = 'Full'}}
DebugDrawings.names = {physics2d = 'the physics shapes', bounds2d = 'the sprite bounds', centers = 'the centers'}
DebugDrawings.code = [[
debugging.setDrawing('physics2d', true)  -- Or press F4, or list it in "debug.drawings" of "haylen.json".
debugging.addDrawer('centers', function(kind) graphics2d.drawCircle(x, y, 6, '#FFFF4080') end, {owner = self})
debugging.setStatsMode('full')  -- The overlay lists the scenes and the drawings.]]

function DebugDrawings:enter()
    self.crate = assets.texture('physics-2d/crate.png', {filter = 'linear'})
    self.barrel = assets.texture('physics-2d/barrel.png', {filter = 'linear'})
    self.coin = assets.texture('physics-2d/coin.png', {filter = 'linear'})
    self.results = Results(self.entry.code)
    self.drawings = debugging.drawings()
    self.mode = debugging.statsMode()
    debugging.addDrawer(DebugDrawings.drawer, function(kind)
        if kind ~= 'world' then
            return
        end
        for _, body in ipairs(self.bodies) do
            graphics2d.drawCircle(body.x, body.y, 6, '#FFFF4080', {layer = 30})
        end
    end, {owner = self})
    debugging.setDrawing('physics2d', true)
    debugging.setDrawing(DebugDrawings.drawer, true)
    self:frame{
        code = DebugDrawings.code,
        hint = 'Drag any body. F4 switches every drawing on desktops, and F3 cycles the statistics.',
        controls = {
            ui.checkbox{id = 'physics', text = 'Physics shapes', checked = true, onChange = function(event) debugging.setDrawing('physics2d', event.checked) end},
            ui.checkbox{id = 'bounds', text = 'Sprite bounds', checked = debugging.drawing('bounds2d'), onChange = function(event) debugging.setDrawing('bounds2d', event.checked) end},
            ui.checkbox{id = 'centers', text = 'Centers, drawn by the test', checked = true, onChange = function(event) debugging.setDrawing(DebugDrawings.drawer, event.checked) end},
            ui.formField{label = 'Statistics', ui.segmentedControl{id = 'stats', items = DebugDrawings.modes, selected = self.mode, onChange = function(event) debugging.setStatsMode(event.value) end}},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        focus = 'physics',
    }
    self.rope = {0, 0, 0, 0}
    self:build()
    self:check()
end

-- The drawings the test switched stay as the app had them once it leaves.
function DebugDrawings:exit()
    for _, name in ipairs(debugging.drawingNames()) do
        local wanted = false
        for _, kept in ipairs(self.drawings) do
            wanted = wanted or kept == name
        end
        debugging.setDrawing(name, wanted)
    end
    debugging.setStatsMode(self.mode)
    DebugDrawings.super.exit(self)
end

function DebugDrawings:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.newWorld({owner = self})
    self.grab = Grab(self.world)
    self.bodies = {}
    local random = m.random(5)

    local pivot = DebugDrawings.pivot
    local ground = self.world:addBody({type = 'static', x = 0, y = DebugDrawings.ground + 30})
    ground:addChild(physics2d.newBox({8000, 60}))
    ground:addChild(physics2d.newBox({24, DebugDrawings.ground - pivot[2] + 30}), {position = {DebugDrawings.post, (pivot[2] - 30 - DebugDrawings.ground) / 2 - 30}})
    local crate = physics2d.newBox({DebugDrawings.crate, DebugDrawings.crate})
    for _ = 1, DebugDrawings.crates do
        local body = self.world:addBody({shape = crate, density = 1, friction = 0.6, x = random:range(-560, 260), y = random:range(-380, 100), rotation = random:range(0, math.pi)})
        self.bodies[#self.bodies + 1] = body
    end

    local anchor = self.world:addBody({type = 'static', x = pivot[1], y = pivot[2]})
    self.bob = self.world:addBody({shape = physics2d.newBox({52, 62}), density = 2, x = pivot[1] + 180, y = pivot[2] + 120})
    self.world:addJoint('revolute', anchor, self.bob, {ax = pivot[1], ay = pivot[2]})

    local coin = physics2d.newCircle(30)
    local left = self.world:addBody({shape = coin, x = 460, y = 120})
    local right = self.world:addBody({shape = coin, x = 640, y = 120})
    self.world:addJoint('distance', left, right, {ax = 460, ay = 120, bx = 640, by = 120, enableSpring = true, hertz = 2, dampingRatio = 0.2})
    self.coins = {left, right}
    self.bodies[#self.bodies + 1] = self.bob
    self.bodies[#self.bodies + 1] = left
    self.bodies[#self.bodies + 1] = right
end

-- Checks the names of the drawings and that switching one on and off reads back.
function DebugDrawings:check()
    local names = '"' .. table.concat(debugging.drawingNames(), '", "') .. '"'
    local listed = names:find('physics2d', 1, true) and names:find('bounds2d', 1, true) and names:find(DebugDrawings.drawer, 1, true)
    self.results:set('names', listed and 'pass' or 'fail', 'Drawing names', string.format('The engine and the test name the drawings %s.', names))
    local before = debugging.drawing(DebugDrawings.drawer)
    debugging.setDrawing(DebugDrawings.drawer, true)
    local on = debugging.drawing(DebugDrawings.drawer)
    debugging.setDrawing(DebugDrawings.drawer, before)
    self.results:set('switch', on and debugging.drawing(DebugDrawings.drawer) == before and 'pass' or 'fail', 'Switching a drawing', 'The drawing of the test turns on and back off.')
end

function DebugDrawings:update(dt)
    DebugDrawings.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    self.grab:update(self.pointer, self.camera)
    local shown = {}
    for _, name in ipairs(debugging.drawings()) do
        shown[#shown + 1] = DebugDrawings.names[name] or name
    end
    local drawings = 'No drawing is on'
    if #shown > 0 then
        local last = table.remove(shown)
        drawings = 'The drawings show ' .. (#shown > 0 and table.concat(shown, ', ') .. ' and ' .. last or last)
    end
    self:status(string.format('%s, and the statistics are %s.', drawings, debugging.statsMode() == 'off' and 'hidden' or debugging.statsMode()))
end

function DebugDrawings:fixedUpdate(step)
    self:simulate(self.world, step)
end

-- The post stands on the ground with an arm that reaches out over the barrel and a brace under the arm.
function DebugDrawings:drawPost()
    local pivot, x, ground = DebugDrawings.pivot, DebugDrawings.post, DebugDrawings.ground
    local top = pivot[2] - 30
    Look.block(x, (top + ground) / 2, 24, ground - top, 'darkWood', 0)
    Look.block((pivot[1] - 30 + x + 12) / 2, pivot[2] - 16, x + 42 - pivot[1], 22, 'darkWood', 2)
    local fromX, fromY, toX, toY = x, pivot[2] + 90, x - 100, pivot[2] - 6
    Look.block((fromX + toX) / 2, (fromY + toY) / 2, math.sqrt((toX - fromX) ^ 2 + (toY - fromY) ^ 2), 14, 'darkWood', 0, math.atan(toY - fromY, toX - fromX))
end

function DebugDrawings:draw(area)
    Scenery.sky(self.camera, DebugDrawings.ground)
    Scenery.ground(DebugDrawings.ground)
    local size = DebugDrawings.crate * 160 / 152
    for index = 1, DebugDrawings.crates do
        local body = self.bodies[index]
        graphics2d.draw(self.crate, body.x, body.y, {width = size, height = size, rotation = body.rotation, layer = 1})
    end
    local pivot = DebugDrawings.pivot
    local unit = Look.pixel
    local bob = self.bob
    self.rope[1], self.rope[2], self.rope[3], self.rope[4] = pivot[1], pivot[2], bob.x, bob.y
    Look.rope(self.rope, 10, 1)
    self:drawPost()
    Look.pin(pivot[1], pivot[2], 8 * unit, 3)
    graphics2d.draw(self.barrel, bob.x, bob.y, {width = 52 * 164 / 156, height = 62 * 192 / 184, rotation = bob.rotation, layer = 2})
    local a, b = self.coins[1], self.coins[2]
    Look.spring(a.x, a.y, b.x, b.y, 24, 8, '#FFA9BCD3', 1)
    for _, coin in ipairs(self.coins) do
        graphics2d.draw(self.coin, coin.x, coin.y, {width = 60 * 96 / 88, height = 60 * 96 / 88, rotation = coin.rotation, layer = 2})
    end
    self.grab:draw()
end

return DebugDrawings
