-- Upscaling: a chart of lines of print that shrink from row to row and a wheel of thin spokes that turns, seen twice side by side, on the left at the whole size of the view, on the right with fewer pixels that the upscaling the person picks brings back to that size. The person picks the size, a fixed height for pixel art or the size that the time of the GPU allows, the upscaling, its sharpness, the budget of the GPU and the speed of the wheel. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Upscaling = haylen.class('Upscaling', Stage3D)

Upscaling.panes = 2

Upscaling.sizes = {{id = '0.5', text = 'Half'}, {id = '0.33', text = 'A third'}, {id = 'pixels', text = 'Pixel art'}, {id = 'dynamic', text = 'By the GPU time'}, {id = '1', text = 'Whole'}, {id = '0.67', text = 'Two thirds'}}
Upscaling.filters = {{id = 'temporal', text = 'Temporal'}, {id = 'linear', text = 'Linear'}, {id = 'sharp', text = 'Sharp'}, {id = 'nearest', text = 'Nearest'}}

-- The words of the title of the right pane for each size.
Upscaling.sizeNames = {['0.5'] = 'Half the size', ['0.33'] = 'A third of the size', ['0.67'] = 'Two thirds of the size', ['1'] = 'The whole size', pixels = '144 pixels tall', dynamic = 'The size of the GPU time'}

-- The height in pixels of the view of pixel art.
Upscaling.pixelHeight = 144

-- The board of the chart, the width that every line of print fills, and the room between two lines, in meters.
Upscaling.boardAt = m.vec3(-0.85, 1, 0)
Upscaling.boardSize = m.vec3(1.2, 1.15, 0.04)
Upscaling.printWidth = 1
Upscaling.printGap = 0.06
Upscaling.print = {'PIXELS', 'SHOW DETAIL', 'THAT A SMALL VIEW', 'GATHERS OVER MANY FRAMES', 'UNTIL EVEN THE SMALL PRINT READS', 'AND THE LAST LINE OF ALL IS THE HARDEST ONE'}

-- The wheel: where its hub stands, the radius of its tire and of its rim, and how many spokes hold the rim.
Upscaling.hub = m.vec3(0.85, 0.74, 0)
Upscaling.tireRadius = 0.6
Upscaling.rimRadius = 0.555
Upscaling.spokes = 28

Upscaling.bounds = m.box3d({-1.45, 0, -0.2}, {1.48, 1.58, 0.2})
Upscaling.yaw = math.rad(-10)
Upscaling.pitch = math.rad(12)

Upscaling.code = [[
camera.resolutionScale = 0.50
camera.antialiasing = 'temporal'
camera.upscaling = 'temporal'
camera.sharpness = 0.50]]

function Upscaling:enter()
    self.turn = 0
    self.speed = 0.5
    self.size = '0.5'
    self.filter = 'temporal'
    self.sharpness = 0.5
    self.budget = 4
    self:look({bounds = Upscaling.bounds, yaw = Upscaling.yaw, pitch = Upscaling.pitch})
    self:ground()
    self.wheels = {}
    self.adaptation = graphics3d.quality().adaptive
    local parts = self:makeParts()
    for index = 1, 2 do
        self:build(self:renderWorld(index), parts)
        local eye = self:eye(index)
        eye.samples = 1
        eye.antialiasing = 'temporal'
    end
    self:eye(1).dynamicResolution = false
    self:title(1, 'The whole size')
    self:frame({
        hint = 'Both sides show one scene, and the right one draws fewer pixels. Read the chart from the top: a linear enlargement blurs the small print, a sharp one cleans its edges and cannot bring lost letters back, and a temporal one gathers them over a few frames. The spokes show how each one follows what moves. Pixel art takes one height for every window, and the nearest enlargement shows its pixels as squares. By the time of the GPU, the view shrinks as far as a small budget asks for and grows back once the budget leaves room.',
        controls = {
            ui.formField{label = 'Size of the right view', ui.stepper{id = 'size', items = Upscaling.sizes, selected = self.size, wrap = true, onChange = function(event) self:pick('size', event.value) end}},
            ui.formField{label = 'Upscaling', ui.stepper{id = 'filter', items = Upscaling.filters, selected = self.filter, wrap = true, onChange = function(event) self:pick('filter', event.value) end}},
            ui.formField{label = 'Sharpness', ui.slider{id = 'sharpness', min = 0, max = 1, step = 0.05, value = self.sharpness, showValue = true, onChange = function(event) self:pick('sharpness', event.value) end}},
            ui.formField{label = 'Budget of the GPU in milliseconds', ui.slider{id = 'budget', min = 0.5, max = 16, step = 0.5, value = self.budget, showValue = true, onChange = function(event) self:pick('budget', event.value) end}},
            ui.formField{label = 'Turn of the wheel', ui.slider{id = 'speed', min = 0, max = 2, step = 0.1, value = self.speed, showValue = true, onChange = function(event) self.speed = event.value end}},
        },
    })
    self:apply()
end

-- The quality belongs to the renderer, which the other tests share, so its adaptation comes back as it was.
function Upscaling:exit()
    graphics3d.setQualityAsync({adaptive = self.adaptation})
    Upscaling.super.exit(self)
end

-- Makes the meshes that both worlds share.
function Upscaling:makeParts()
    local primitives, tools = graphics3d.primitives, graphics3d.meshTools
    local board, hub = Upscaling.boardAt, Upscaling.hub
    local propHeight = hub.y + 0.06
    local post = primitives.roundedBox({size = m.vec3(0.05, 1.1, 0.04), radius = 0.012, segments = 3})
    local prop = primitives.roundedBox({size = m.vec3(0.035, propHeight, 0.02), radius = 0.008, segments = 3})
    local foot = primitives.roundedBox({size = m.vec3(0.5, 0.03, 0.26), radius = 0.012, segments = 3})
    local stand = tools.merge({
        {mesh = post, transform = m.compose({board.x - 0.4, 0.55, -0.04})},
        {mesh = post, transform = m.compose({board.x + 0.4, 0.55, -0.04})},
        {mesh = prop, transform = m.compose({hub.x, propHeight / 2, -0.09})},
        {mesh = prop, transform = m.compose({hub.x, propHeight / 2, 0.09})},
        {mesh = foot, transform = m.compose({hub.x, 0.015, 0})},
    })
    return {
        board = graphics3d.newMesh(primitives.roundedBox({size = Upscaling.boardSize, radius = 0.015, segments = 3})),
        print = graphics3d.newMesh(self:makePrint()),
        stand = graphics3d.newMesh(stand),
        tire = graphics3d.newMesh(primitives.torus({radius = Upscaling.tireRadius, tube = 0.026, radialSegments = 20, tubularSegments = 96})),
        metal = graphics3d.newMesh(self:makeSpokes()),
        reflector = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.05, 0.09, 0.02), radius = 0.008, segments = 3})),
    }
end

-- The lines of print of the chart in one mesh around the middle of the board. Each line fills the same width, so a longer line takes smaller letters.
function Upscaling:makePrint()
    local font = graphics2d.defaultFont()
    local lines, sizes, height = {}, {}, -Upscaling.printGap
    for index, text in ipairs(Upscaling.print) do
        lines[index] = graphics3d.primitives.text(font, text, {size = 1, depth = 0.004})
        local box = lines[index].box
        sizes[index] = Upscaling.printWidth / (box.max.x - box.min.x)
        height = height + (box.max.y - box.min.y) * sizes[index] + Upscaling.printGap
    end
    local parts, top = {}, height / 2
    for index, line in ipairs(lines) do
        local box, size = line.box, sizes[index]
        local place = m.compose({-(box.min.x + box.max.x) / 2 * size, top - box.max.y * size, Upscaling.boardSize.z / 2}, nil, {size, size, 1})
        parts[index] = {mesh = line, transform = place}
        top = top - (box.max.y - box.min.y) * size - Upscaling.printGap
    end
    return graphics3d.meshTools.merge(parts)
end

-- The metal of the wheel in one mesh that faces along `z`: the rim, the hub and the spokes, which run from the two ends of the hub to the rim and lean one way and the other, as those of a bicycle do.
function Upscaling:makeSpokes()
    local primitives = graphics3d.primitives
    local upright = m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2)
    local rim = primitives.torus({radius = Upscaling.rimRadius, tube = 0.014, radialSegments = 12, tubularSegments = 96})
    local hub = primitives.cylinder({topRadius = 0.035, bottomRadius = 0.035, height = 0.15})
    local spoke = primitives.cylinder({topRadius = 0.0035, bottomRadius = 0.0035, height = 1, radialSegments = 8})
    local parts = {{mesh = rim, transform = m.compose({0, 0, 0}, upright)}, {mesh = hub, transform = m.compose({0, 0, 0}, upright)}}
    for index = 0, Upscaling.spokes - 1 do
        local angle = index / Upscaling.spokes * math.pi * 2
        local lean = index % 4 < 2 and 1 or -1
        local side = index % 2 == 0 and 1 or -1
        local from = m.vec3(math.cos(angle + lean) * 0.035, math.sin(angle + lean) * 0.035, side * 0.05)
        local to = m.vec3(math.cos(angle) * Upscaling.rimRadius, math.sin(angle) * Upscaling.rimRadius, 0)
        local along = to - from
        local place = m.compose((from + to) * 0.5, m.rotationBetween(m.up(), along:normalized()), {1, along:length(), 1})
        parts[#parts + 1] = {mesh = spoke, transform = place}
    end
    return graphics3d.meshTools.merge(parts)
end

-- Places the chart, the stands and the wheel in a world, and keeps the parts of the wheel that turn.
function Upscaling:build(world, parts)
    local rubber = self:material('rubber')
    world:add({mesh = parts.stand, materials = {self:material('scenery')}})
    world:add({mesh = parts.board, materials = {self:material('stone')}, transform = m.compose(Upscaling.boardAt)})
    world:add({mesh = parts.print, materials = {rubber}, transform = m.compose(Upscaling.boardAt), castsShadows = false})
    world:add({mesh = parts.tire, materials = {rubber}, transform = m.compose(Upscaling.hub, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2))})
    self.wheels[#self.wheels + 1] = {
        metal = world:add({mesh = parts.metal, materials = {self:material('metal')}}),
        reflector = world:add({mesh = parts.reflector, materials = {self:material('accent')}}),
    }
end

-- Takes a choice of the person, by the name of the field that holds it.
function Upscaling:pick(field, value)
    self[field] = value
    self:apply()
end

-- Hands the choices to the camera of the right pane and the budget to the adaptive quality, which moves the size of the views alone here. The squares of the nearest upscaling keep clean edges without antialiasing.
function Upscaling:apply()
    local eye = self:eye(2)
    eye.antialiasing = self.filter ~= 'nearest' and 'temporal' or nil
    eye.upscaling = self.filter
    eye.sharpness = self.sharpness
    eye.renderHeight = self.size == 'pixels' and Upscaling.pixelHeight or nil
    eye.resolutionScale = tonumber(self.size) or 1
    graphics3d.setQualityAsync({adaptive = self.size == 'dynamic' and {budget = self.budget / 1000, shadows = false, probes = false}})
    self:title(2, string.format('%s, %s', Upscaling.sizeNames[self.size], self.filter))
    self:setCode(self:source())
end

-- The calls that the choices on screen take.
function Upscaling:source()
    local lines = {}
    if self.size == 'dynamic' then
        lines[1] = string.format('graphics3d.setQualityAsync({adaptive = {budget = %.4f, shadows = false, probes = false}})', self.budget / 1000)
    elseif self.size == 'pixels' then
        lines[1] = string.format('camera.renderHeight = %d', Upscaling.pixelHeight)
    else
        lines[1] = string.format('camera.resolutionScale = %.2f', tonumber(self.size))
    end
    lines[2] = self.filter ~= 'nearest' and "camera.antialiasing = 'temporal'" or 'camera.antialiasing = nil'
    lines[3] = string.format("camera.upscaling = '%s'", self.filter)
    if self.filter == 'sharp' or self.filter == 'temporal' then
        lines[4] = string.format('camera.sharpness = %.2f', self.sharpness)
    end
    return table.concat(lines, '\n')
end

function Upscaling:update(dt)
    Upscaling.super.update(self, dt)
    self.turn = (self.turn - self.speed * dt) % (math.pi * 2)
    local turn = m.fromAxisAngle(m.vec3(0, 0, 1), self.turn)
    local wheel = m.compose(Upscaling.hub, turn)
    local reflector = m.compose(Upscaling.hub + turn:rotate(m.vec3(0, Upscaling.rimRadius * 0.7, 0)), turn)
    for _, parts in ipairs(self.wheels) do
        parts.metal.transform = wheel
        parts.reflector.transform = reflector
    end
    self:status(self:reading())
end

-- What the right view draws now, and for the size by the time of the GPU also that time, or the reason why the view keeps its size.
function Upscaling:reading()
    if self.size == 'pixels' then
        return string.format('The right view draws %d pixels from its bottom to its top, whatever the size of the window.', Upscaling.pixelHeight)
    end
    local adaptation = self.size == 'dynamic' and graphics3d.qualityAdaptation() or nil
    if adaptation and not adaptation.measured then
        return 'This device does not measure the time of the GPU, so the right view shrinks only while the device is hot or saves power.'
    end
    local scale = adaptation and adaptation.resolutionScale or tonumber(self.size) or 1
    local text = string.format('The right view draws %.0f%% of its size on each side, %.0f%% of the pixels', scale * 100, scale * scale * 100)
    local milliseconds = debugging.frame().gpuMilliseconds
    if adaptation and milliseconds then
        return string.format('%s, and the GPU takes %.1f of %.1f milliseconds', text, milliseconds, self.budget)
    end
    return text
end

return Upscaling
