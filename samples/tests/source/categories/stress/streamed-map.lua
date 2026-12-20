-- Streamed map: a map of 16,384 by 16,384 tiles made from a seed and streamed in chunks of 64 by 64 tiles around a camera that flies over it by itself until the player takes it. Chunks build in the background as the camera nears them, bake into static batches that draw with one call each, and unload once the camera leaves them far behind, and the chunks that build show in amber at the edge of the view. The test sets the time the jobs may take each frame and restores the one it found when it ends.
local assets = require('haylen.assets')
local haylen = require('haylen')
local input = require('haylen.input')
local jobs = require('haylen.jobs')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Chunks = require('categories.stress.chunks')
local Readout = require('categories.stress.readout')
local Terrain = require('categories.stress.terrain')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')

local StreamedMap = haylen.class('StreamedMap', Test)

StreamedMap.code = [[
local points = procedural2d.scatterAsync({region = region, method = 'poisson', spacing = 34, densityMap = density}):await()
local fields = jobs.spawn(function() return terrain:build(chunkX, chunkY, points) end, {owner = self}).promise:await()
buffer:set(1, fields.tiles)
batch:writeFields(buffer, {'x', 'y', 'sourceX', 'rotation', 'red', 'green', 'blue'})
chunk.tiles = batch:bake()  -- A static batch uploads its sprites once.
graphics2d.drawStatic(chunk.tiles, 0, 0, {layer = 0})]]

StreamedMap.startZoom = 0.5
StreamedMap.minimumZoom = 0.03
StreamedMap.maximumZoom = 2
StreamedMap.zoomRate = 6
StreamedMap.zoomSpeed = 1.4
StreamedMap.flySpeed = 360
StreamedMap.moveSpeed = 900
StreamedMap.turnRate = 0.7
StreamedMap.startBudget = 4
StreamedMap.budgets = {{id = '2', text = '2 ms'}, {id = '4', text = '4 ms'}, {id = '8', text = '8 ms'}, {id = '16', text = '16 ms'}}
StreamedMap.firstSeed = 2024
StreamedMap.actions = {actions = {
    {name = 'move', type = 'vector', up = {'key:up', 'key:w'}, down = {'key:down', 'key:s'}, left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left'}},
    {name = 'zoom', type = 'axis', positive = {'key:e', 'key:equal', 'key:keypadAdd', 'axis:rightTrigger+'}, negative = {'key:q', 'key:minus', 'key:keypadSubtract', 'axis:leftTrigger+'}},
}}

function StreamedMap:enter()
    self:hearInput({'mouseScroll'}, StreamedMap.zoomWithWheel)
    self.atlas = assets.texture('stress/terrain/terrain.png', {filter = 'linear'})
    self.startedBudget = jobs.budget()
    jobs.setBudget(StreamedMap.startBudget)
    self.chunks = Chunks.new(self, self.atlas, StreamedMap.firstSeed)
    self.seed = StreamedMap.firstSeed
    local half = Chunks.extent * Terrain.chunkSize
    self.camera.anchor = 'center'
    self.camera.limits = {-half, -half, half * 2, half * 2}
    self.camera.minZoom = StreamedMap.minimumZoom
    self.camera.maxZoom = StreamedMap.maximumZoom
    self.camera.zoom = {StreamedMap.startZoom, StreamedMap.startZoom}
    self.zoomTarget = StreamedMap.startZoom
    self.heading = 0.4
    self.time = 0
    self.autopilot = true
    self.outlines = true
    self.pinchScale = 1
    self.mouseDrag = false
    self.tilesDrawn, self.decorationsDrawn = 0, 0
    self.turns = m.noise2d(5)
    self.readout = Readout(self, {
        {id = 'loaded', label = 'Loaded chunks'},
        {id = 'building', label = 'Chunks building and waiting'},
        {id = 'tiles', label = 'Tiles drawn'},
        {id = 'decorations', label = 'Trees and rocks drawn'},
        {id = 'baked', label = 'Baked sprites'},
        {id = 'memory', label = 'Lua memory'},
        {id = 'zoom', label = 'Zoom'},
    })
    self:frame{
        hint = 'The arrows, WASD, the left stick or a drag fly the camera, and the wheel, a pinch, the triggers, Q and E or plus and minus zoom. Any of them takes the camera from the autopilot until the panel turns it on again.',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.toggle{id = 'autopilot', text = 'Autopilot', checked = true, onChange = function(event) self.autopilot = event.checked end},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'zoomOut', text = 'Zoom out', grow = 1, onClick = function() self:zoomBy(0.5) end},
                ui.button{id = 'zoomIn', text = 'Zoom in', grow = 1, onClick = function() self:zoomBy(2) end},
            },
            ui.label{text = 'Build time per frame', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'budget', items = StreamedMap.budgets, selected = tostring(StreamedMap.startBudget), onChange = function(event) self:setBudget(tonumber(event.value)) end},
            ui.toggle{id = 'outlines', text = 'Chunk outlines', checked = true, onChange = function(event) self.outlines = event.checked end},
            ui.button{id = 'newWorld', text = 'New world', onClick = function() self:newWorld() end},
        },
        play = true,
    }
    self:loadActions(StreamedMap.actions)
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

function StreamedMap:exit()
    StreamedMap.super.exit(self)
    jobs.setBudget(self.startedBudget)
end

-- The steps of the tour of the automatic run: the flight at several zooms, every budget and a new world.
function StreamedMap:tourSteps()
    local function step(change)
        return function()
            change()
            return string.format('zoom %.2f with %d chunks loaded and %d building', self.zoomTarget, self.chunks.loadedCount, self.chunks.buildCount)
        end
    end
    return {
        step(function() end),
        step(function() self:zoomBy(0.25) end),
        step(function() self:setBudget(8) end),
        step(function() self:zoomBy(0.5) end),
        step(function() self:setOutlines(false) end),
        step(function() self:zoomBy(8) end),
        step(function() self:newWorld() end),
        step(function() self:setBudget(2) end),
        step(function() self:setAutopilot(false) end),
    }
end

function StreamedMap:zoomBy(factor)
    self.zoomTarget = m.clamp(self.zoomTarget * factor, StreamedMap.minimumZoom, StreamedMap.maximumZoom)
end

function StreamedMap:setBudget(milliseconds)
    jobs.setBudget(milliseconds)
    self.readout:set('budget', 'selected', tostring(milliseconds))
end

function StreamedMap:setOutlines(shown)
    self.outlines = shown
    self.readout:set('outlines', 'checked', shown)
end

function StreamedMap:setAutopilot(flying)
    self.autopilot = flying
    self.readout:set('autopilot', 'checked', flying)
end

function StreamedMap:newWorld()
    self.seed = self.seed + 1
    self.chunks:reseed(self.seed)
end

-- The autopilot flies ahead and turns by a slow noise, and back toward the middle of the world once it nears an edge.
function StreamedMap:fly(dt)
    local camera = self.camera
    local half = Chunks.extent * Terrain.chunkSize
    local turn = self.turns:simplex(self.time * 0.07, 3) * StreamedMap.turnRate
    local x, y = camera.x, camera.y
    if math.abs(x) > half * 0.8 or math.abs(y) > half * 0.8 then
        local home = math.atan(-y, -x)
        turn = turn + m.wrapAngle(home - self.heading) * 0.8
    end
    self.heading = self.heading + turn * dt
    local speed = StreamedMap.flySpeed / camera.zoom.x * dt
    camera.x, camera.y = x + math.cos(self.heading) * speed, y + math.sin(self.heading) * speed
end

-- The arrows, a stick and a drag move the camera, and the wheel, a pinch and the zoom action zoom it. Any of them takes the camera from the autopilot.
function StreamedMap:steer(stage, dt)
    local camera = self.camera
    local zoom = camera.zoom.x
    local dx, dy = input.vector('move')
    if dx ~= 0 or dy ~= 0 then
        self:setAutopilot(false)
        camera.x, camera.y = camera.x + dx * StreamedMap.moveSpeed / zoom * dt, camera.y + dy * StreamedMap.moveSpeed / zoom * dt
    end

    -- A drag counts only when it started on the map, so a press on the panel never moves the camera.
    local touches = input.touches()
    if input.mousePressed('left') then
        local x, y = input.mousePosition()
        self.mouseDrag = #touches == 0 and stage:contains({x, y}) and not ui.usingPointer()
    elseif not input.mouseDown('left') then
        self.mouseDrag = false
    end
    local dragging = false
    if #touches == 1 and stage:contains({touches[1].startX, touches[1].startY}) then
        dragging, dx, dy = true, touches[1].dx, touches[1].dy
    elseif self.mouseDrag then
        dragging, dx, dy = true, input.mouseDelta()
    end
    if dragging and (dx ~= 0 or dy ~= 0) then
        self:setAutopilot(false)
        camera.x, camera.y = camera.x - dx / zoom, camera.y - dy / zoom
    end

    for _, gesture in ipairs(input.gestures()) do
        if gesture.type == 'pinch' then
            camera:zoomAt(gesture.scale / self.pinchScale, gesture.x, gesture.y)
            self.pinchScale = gesture.scale
            self.zoomTarget = camera.zoom.x
        end
    end
    if #touches < 2 then
        self.pinchScale = 1
    end
    local zoomInput = input.value('zoom')
    if zoomInput ~= 0 then
        self:zoomBy(math.exp(zoomInput * StreamedMap.zoomSpeed * dt))
    end
    camera:clampToLimits()
end

function StreamedMap:zoomWithWheel(event)
    if self.stage and not ui.usingPointer() then
        local x, y = input.mousePosition()
        if self.stage:contains({x, y}) then
            self.camera:zoomAt(event.scrollY > 0 and 1.2 or 1 / 1.2, x, y)
            self.zoomTarget = self.camera.zoom.x
        end
    end
end

function StreamedMap:update(dt)
    StreamedMap.super.update(self, dt)
    local stage = self.stage
    if not stage then
        return
    end
    self.time = self.time + dt
    local camera = self.camera
    self:steer(stage, dt)
    if self.autopilot then
        self:fly(dt)
    end
    local zoom = camera.zoom.x
    if math.abs(zoom - self.zoomTarget) > 1e-4 then
        local eased = math.exp(m.lerp(math.log(zoom), math.log(self.zoomTarget), m.dampFactor(StreamedMap.zoomRate, dt)))
        camera.zoom = {eased, eased}
    end
    camera:clampToLimits()
    self.chunks:stream(camera:visibleBounds())

    if self.readout:update(dt) then
        local chunks = self.chunks
        local readout = self.readout
        readout:show('loaded', Readout.count(chunks.loadedCount))
        readout:show('building', string.format('%s and %s', Readout.count(chunks.buildCount), Readout.count(chunks.waiting)))
        readout:show('tiles', Readout.count(self.tilesDrawn))
        readout:show('decorations', Readout.count(self.decorationsDrawn))
        readout:show('baked', Readout.count(chunks.bakedSprites))
        readout:show('memory', string.format('%.1f MB', readout.stats.memory.lua / 1048576))
        readout:show('zoom', string.format('%.2f', camera.zoom.x))
        self:status(string.format('%s tiles and %s trees and rocks drawn from %s chunks, at %.0f frames per second.', Readout.count(self.tilesDrawn), Readout.count(self.decorationsDrawn), Readout.count(chunks.loadedCount), readout.stats.frame.fps))
    end
end

function StreamedMap:draw(area)
    local bounds = self.camera:visibleBounds()
    self.tilesDrawn, self.decorationsDrawn = self.chunks:draw(bounds)
    if self.outlines then
        self.chunks:drawOutlines(bounds, self.time)
    end
end

return StreamedMap
