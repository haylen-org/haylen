-- Many sprites: a pond where a school of tens to hundreds of thousands of fish swims around a bait. Every fish is a sprite with its own position, heading and animation frame, all of them move every frame, and the whole school draws in one call. The panel adds and removes fish ten thousand at a time and switches how many fish move each frame and how their sprites reach the renderer, so the cost of each part shows in the readout. A switch shows how many draws cover each pixel.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Readout = require('categories.stress.readout')
local Swarm = require('categories.stress.swarm')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')

local ManySprites = haylen.class('ManySprites', Test)

ManySprites.code = [[
sprites[slot], sprites[slot + 1] = x + dx * follow, y + dy * follow  -- Four numbers for each fish.
sprites[slot + 2] = math.atan(dy, dx)
sprites[slot + 3] = column + phase // 1 % 6 * 128
buffer:set(1, sprites)  -- One copy hands the school to the renderer.
graphics2d.drawBatch(texture, buffer, {fields = {'x', 'y', 'rotation', 'sourceX'}, width = 26, height = 16, source = {0, 0, 128, 80}}, {layer = 2})
print(debug.stats().rendering.sprites, debug.frame().gpuMilliseconds)]]

-- The code of the other hand-overs, which the card shows while they draw the school.
ManySprites.handOverCode = {
    buffer = ManySprites.code,
    batch = [[
local batch = graphics2d.newSpriteBatch(texture)
batch:resize(count, {width = 26, height = 16, source = {0, 0, 128, 80}})
buffer:set(1, sprites)
batch:writeFields(buffer, {'x', 'y', 'rotation', 'sourceX'})  -- The size and source stay in C++.
batch:draw({layer = 2})
print(debug.stats().rendering.sprites, debug.frame().gpuMilliseconds)]],
    tables = [[
for index, fish in ipairs(school) do  -- One Lua table for each fish.
    fish.x, fish.y, fish.rotation = sprites[slot], sprites[slot + 1], sprites[slot + 2]
    fish.source = sources[sprites[slot + 3] // 128]
end
graphics2d.drawBatch(texture, school, {layer = 2})  -- Reads every table key by key.
print(debug.stats().rendering.sprites, debug.frame().gpuMilliseconds)]],
}

ManySprites.start = 20000
ManySprites.step = 10000
ManySprites.leadSpeed = 900
ManySprites.manualTime = 2.5
ManySprites.returnRate = 1.2
-- Below the fish of the pond atlas sit a lily pad of 256 pixels and a blossom of 128.
ManySprites.padSource = {0, 84, 256, 256}
ManySprites.blossomSource = {260, 84, 128, 128}
-- Lily pads as fractions of the play area, with their size, their turn and whether a blossom sits on them.
ManySprites.pads = {
    {x = 0.08, y = 0.12, size = 210, turn = 0.4, blossom = true},
    {x = 0.22, y = 0.06, size = 130, turn = 2.1},
    {x = 0.9, y = 0.2, size = 170, turn = 4.0},
    {x = 0.78, y = 0.9, size = 240, turn = 1.2, blossom = true},
    {x = 0.64, y = 0.98, size = 140, turn = 3.1},
    {x = 0.06, y = 0.84, size = 180, turn = 5.2},
}
-- The two ways to change the load besides the count: how many fish move each frame, and how their sprites reach the renderer.
ManySprites.simulations = {{id = 'full', text = 'Every frame'}, {id = 'staggered', text = 'Staggered'}, {id = 'frozen', text = 'Frozen'}}
ManySprites.handOvers = {{id = 'buffer', text = 'Buffer'}, {id = 'batch', text = 'Batch'}, {id = 'tables', text = 'Tables'}}
ManySprites.names = {full = 'every fish every frame', staggered = 'half the fish every frame', frozen = 'frozen', buffer = 'a float buffer', batch = 'a sprite batch', tables = 'one table each'}
ManySprites.help = {
    full = 'Every fish moves every frame, which costs the Lua work of the whole school.',
    staggered = 'Half the school moves each frame by the time of two frames, which halves the Lua work and keeps the motion smooth.',
    frozen = 'Nothing moves and nothing is handed over, which leaves only what drawing costs.',
    buffer = 'One copy hands the Lua arrays to a float buffer, and one "drawBatch" call draws the school from it.',
    batch = 'The same copy moves a sprite batch with "writeFields", and the batch keeps the other fields of its sprites in C++.',
    tables = 'Every fish is a Lua table that the renderer reads key by key, the slow way.',
}
ManySprites.actions = {actions = {
    {name = 'more', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'axis:rightTrigger+', 'button:rightShoulder'}},
    {name = 'fewer', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'axis:leftTrigger+', 'button:leftShoulder'}},
    {name = 'handOver', type = 'button', bindings = {'key:m', 'button:north'}},
    {name = 'simulation', type = 'button', bindings = {'key:n', 'button:rightStick'}},
    {name = 'lead', type = 'vector', up = {'key:up', 'key:w'}, down = {'key:down', 'key:s'}, left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left', 'stick:right'}},
}}

function ManySprites:enter()
    self.atlas = assets.texture('stress/pond/pond.png', {filter = 'linear', mipmaps = true})
    self.floorTexture = assets.texture('stress/pond/pond-floor.png', {filter = 'linear'})
    self.lightTexture = assets.texture('stress/pond/caustics.png', {filter = 'linear'})
    self.floor = graphics2d.newParallax(self.floorTexture, {size = {256, 256}, repeatX = true, repeatY = true})
    self.lights = {
        graphics2d.newParallax(self.lightTexture, {size = {320, 320}, repeatX = true, repeatY = true, autoscroll = {16, 9}, color = '#24FFFFFF'}),
        graphics2d.newParallax(self.lightTexture, {size = {460, 460}, position = {90, 40}, repeatX = true, repeatY = true, autoscroll = {-12, 14}, color = '#1AFFFFFF'}),
    }
    self.swarm = Swarm.new(self.atlas, m.random(7))
    self.time = 0
    self.manual = 0
    self.readout = Readout(self, {
        {id = 'fish', label = 'Fish'},
        {id = 'sprites', label = 'Sprites drawn'},
        {id = 'simulationTime', label = 'Lua simulation'},
        {id = 'handOverTime', label = 'Hand-over'},
    })
    self:frame{
        hint = 'Plus and minus or the triggers add and remove fish, N or a click of the right stick changes the simulation, and M or the north button changes the hand-over. Click or touch the pond, or steer with a stick or the arrows while the pond has the focus, to lead the school.',
        controls = {
            self.readout.node,
            ui.divider{},
            ui.row{wrap = true, gap = 12,
                ui.button{id = 'add', text = 'Add ' .. Readout.count(ManySprites.step), variant = 'primary', grow = 1, onClick = function() self:addFish() end},
                ui.button{id = 'remove', text = 'Remove ' .. Readout.count(ManySprites.step), grow = 1, onClick = function() self:removeFish() end},
            },
            ui.label{text = 'Simulation', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'simulation', accessibilityLabel = 'Simulation', items = ManySprites.simulations, selected = 'full', onChange = function(event) self:setSimulation(event.value) end},
            ui.label{id = 'simulationHelp', text = ManySprites.help.full, font = 'caption'},
            ui.label{text = 'Hand-over to the renderer', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'handOverMode', accessibilityLabel = 'Hand-over to the renderer', items = ManySprites.handOvers, selected = 'buffer', onChange = function(event) self:setHandOver(event.value) end},
            ui.label{id = 'handOverHelp', text = ManySprites.help.buffer, font = 'caption'},
            ui.toggle{id = 'overdraw', text = 'Show the overdraw', onChange = function(event) graphics2d.setDebugView(event.checked and 'overdraw' or 'none') end},
            ui.label{text = 'A pixel under one draw is pale yellow, under four orange, under eight red and under sixteen nearly black.', font = 'caption'},
        },
        focus = 'add',
    }
    self:loadActions(ManySprites.actions)
    if Tour.wanted(self) then
        Tour(self, self:tourSteps())
    end
end

function ManySprites:exit()
    graphics2d.setDebugView('none')
    ManySprites.super.exit(self)
end

-- The steps of the tour of the automatic run: every mode, more fish, fewer fish and none at all.
function ManySprites:tourSteps()
    local function step(change)
        return function()
            change()
            local swarm = self.swarm
            return string.format('%s fish, %s, handed over through %s', Readout.count(swarm.count), ManySprites.names[swarm.simulation], ManySprites.names[swarm.handOverMode])
        end
    end
    return {
        step(function() end),
        step(function() self:addFish() end),
        step(function() self:setHandOver('batch') end),
        step(function() self:setHandOver('tables') end),
        step(function() graphics2d.setDebugView('overdraw') end),
        step(function() graphics2d.setDebugView('none') end),
        step(function() self:nextHandOver() end),
        step(function() self:setSimulation('staggered') end),
        step(function() self:nextSimulation() end),
        step(function() self:nextSimulation() end),
        step(function() self.swarm:remove(self.swarm.count) end),
        step(function() self:addFish() end),
    }
end

function ManySprites:reach()
    return math.min(self.area.width, self.area.height) * 0.42
end

-- The school waits for the play area, whose size places the bait and the first fish.
function ManySprites:addFish()
    if self.baitX then
        self.swarm:add(ManySprites.step, self.baitX, self.baitY, self:reach())
    end
end

function ManySprites:removeFish()
    self.swarm:remove(ManySprites.step)
end

function ManySprites:setSimulation(mode)
    self.swarm:setSimulation(mode)
    self.readout:set('simulation', 'selected', mode)
    self.readout:show('simulationHelp', ManySprites.help[mode])
end

function ManySprites:setHandOver(mode)
    self.swarm:setHandOver(mode)
    self.readout:set('handOverMode', 'selected', mode)
    self.readout:show('handOverHelp', ManySprites.help[mode])
    self:setCode(ManySprites.handOverCode[mode])
end

function ManySprites.following(items, id)
    for index, item in ipairs(items) do
        if item.id == id then
            return items[index % #items + 1].id
        end
    end
end

function ManySprites:nextSimulation()
    self:setSimulation(ManySprites.following(ManySprites.simulations, self.swarm.simulation))
end

function ManySprites:nextHandOver()
    self:setHandOver(ManySprites.following(ManySprites.handOvers, self.swarm.handOverMode))
end

-- The point the school circles when nobody leads it, a slow loop through the play area.
function ManySprites:wanderPoint()
    local area, time = self.area, self.time
    return area.width * (0.5 + math.sin(time * 0.31) * 0.27 + math.sin(time * 0.83) * 0.06),
        area.height * (0.5 + math.sin(time * 0.47 + 1) * 0.25 + math.cos(time * 1.1) * 0.05)
end

-- Returns the point of the pond that a mouse button or a finger holds down, if any.
function ManySprites:heldPoint()
    for _, touch in ipairs(input.touches()) do
        if touch.phase ~= 'ended' and touch.phase ~= 'cancelled' and self.stage:contains({touch.x, touch.y}) then
            return self:toStage(touch.x, touch.y)
        end
    end
    if input.mouseDown('left') and not ui.usingPointer() then
        local x, y = input.mousePosition()
        if self.stage:contains({x, y}) then
            return self:toStage(x, y)
        end
    end
end

-- The pointer, a finger or a stick leads the bait, and a little after the last input it drifts back to its loop.
function ManySprites:lead(dt)
    local heldX, heldY = self:heldPoint()
    local dx, dy = input.vector('lead')
    if heldX then
        self.baitX, self.baitY = heldX, heldY
        self.manual = ManySprites.manualTime
    elseif dx ~= 0 or dy ~= 0 then
        self.baitX = m.clamp(self.baitX + dx * ManySprites.leadSpeed * dt, 0, self.area.width)
        self.baitY = m.clamp(self.baitY + dy * ManySprites.leadSpeed * dt, 0, self.area.height)
        self.manual = ManySprites.manualTime
    elseif self.manual > 0 then
        self.manual = self.manual - dt
    else
        local x, y = self:wanderPoint()
        local blend = m.dampFactor(ManySprites.returnRate, dt)
        self.baitX, self.baitY = m.lerp(self.baitX, x, blend), m.lerp(self.baitY, y, blend)
    end
end

function ManySprites:update(dt)
    ManySprites.super.update(self, dt)
    if not self.area then
        return
    end
    if not self.baitX then
        self.baitX, self.baitY = self:wanderPoint()
        self.swarm:add(ManySprites.start, self.baitX, self.baitY, self:reach())
    end

    if input.pressed('more') then
        self:addFish()
    end
    if input.pressed('fewer') then
        self:removeFish()
    end
    if input.pressed('simulation') then
        self:nextSimulation()
    end
    if input.pressed('handOver') then
        self:nextHandOver()
    end
    self.time = self.time + dt
    self:lead(dt)
    self.swarm:update(dt, self.baitX, self.baitY)
    for _, light in ipairs(self.lights) do
        light:update(dt)
    end

    if self.readout:update(dt) then
        local readout = self.readout
        readout:show('fish', Readout.count(self.swarm.count))
        readout:show('sprites', Readout.count(readout.stats.rendering.sprites))
        readout:show('simulationTime', Readout.milliseconds(Readout.scope('swarm')))
        readout:show('handOverTime', Readout.milliseconds(Readout.scope('handOver')))
        self:status(string.format('%s fish, %s, handed over through %s, at %.0f frames per second.', Readout.count(self.swarm.count), ManySprites.names[self.swarm.simulation], ManySprites.names[self.swarm.handOverMode], readout.stats.frame.fps))
    end
end

function ManySprites:draw(area)
    self.floor:draw(self.camera, {layer = 0})
    for _, light in ipairs(self.lights) do
        light:draw(self.camera, {layer = 1, blend = 'additive'})
    end
    self.swarm:draw()

    if self.manual > 0 then
        local pulse = (self.time * 1.5) % 1
        graphics2d.drawRing(self.baitX, self.baitY, 18 + pulse * 46, 3, m.color(1, 1, 1, 0.5 * (1 - pulse)), {layer = 3})
    end
    for index, pad in ipairs(ManySprites.pads) do
        local x, y = area.width * pad.x, area.height * pad.y
        local sway = math.sin(self.time * 0.4 + index) * 0.06
        graphics2d.draw(self.atlas, x, y, {source = ManySprites.padSource, width = pad.size, height = pad.size, rotation = pad.turn + sway, layer = 4})
        if pad.blossom then
            graphics2d.draw(self.atlas, x - pad.size * 0.1, y - pad.size * 0.08, {source = ManySprites.blossomSource, width = pad.size * 0.45, height = pad.size * 0.45, rotation = sway * 2, layer = 5})
        end
    end
end

return ManySprites
