-- Antialiasing: a fence of thin posts, a row of wires and a turning frame of thin bars in front of a bright sky, drawn with one sample or four, at half, native or twice the resolution, with or without fast approximate, subpixel morphological with or without its diagonal search or temporal antialiasing, whose steps and crawling edges smooth, and a ball that jumps across the view without motion, which temporal antialiasing takes as new where it lands.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Antialiasing = haylen.class('Antialiasing', Test)

local kMethods = {{id = 'temporal', text = 'Temporal'}, {id = 'fxaa', text = 'Fast approximate'}, {id = 'smaa', text = 'Subpixel morphological'}, {id = 'stairs', text = 'Morphological without diagonals'}, {id = 'none', text = 'None'}}
local kSamples = {{id = '1', text = 'One sample'}, {id = '4', text = 'Four samples'}}
local kScales = {{id = '0.5', text = 'Half'}, {id = '1', text = 'Native'}, {id = '2', text = 'Twice'}}
local kJumps = {{id = 'teleport', text = 'Teleport'}, {id = 'move', text = 'Move with motion'}}

local kCode = [[
camera.antialiasing = 'temporal'
camera.samples = 1
camera.resolutionScale = 2
world:teleport(ball, m.compose({x, 0.4, 0}))
camera:cut()]]

function Antialiasing:enter()
    self.time = 0
    self.jumps = 0
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.42, g = 0.5, b = 0.36, a = 1}, roughness = 0.9})
    local wood = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.38, b = 0.24, a = 1}, roughness = 0.7})
    local wire = graphics3d.newMaterial({baseColor = {r = 0.12, g = 0.12, b = 0.14, a = 1}, metallic = 1, roughness = 0.35})
    local brass = graphics3d.newMaterial({baseColor = {r = 0.95, g = 0.75, b = 0.4, a = 1}, metallic = 1, roughness = 0.25})
    local paint = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.2, b = 0.18, a = 1}, roughness = 0.4})
    self.world:add({mesh = shapes.floor(16), materials = {ground}})
    local post = shapes.box(1)
    for index = 0, 23 do
        local x = -6 + index * 0.5
        self.world:add({mesh = post, materials = {wood}, transform = m.compose({x, 0.5, -2.5 - index * 0.25}, nil, {0.05, 1, 0.05})})
    end
    for row = 0, 3 do
        self.world:add({mesh = post, materials = {wire}, transform = m.compose({0, 1.6 + row * 0.18, -3}, m.fromAxisAngle(m.up(), 0.35), {14, 0.012, 0.012})})
    end
    self.bars = {}
    for _ = 1, 4 do
        self.bars[#self.bars + 1] = self.world:add({mesh = post, materials = {brass}})
    end
    self.ball = self.world:add({mesh = shapes.sphere(0.35), materials = {paint}, transform = m.compose({-1.5, 0.35, 0.6})})
    self.world:addLight({type = 'hemisphere', color = {r = 0.75, g = 0.85, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.3, b = 0.25, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 3, direction = m.vec3(-0.5, -0.8, -0.4), castsShadows = true})
    self.teleports = true
    graphics3d.addAntialiasing('stairs', graphics3d.newSmaa({diagonalSteps = 0}), {owner = self})
    self.eye = graphics3d.newCamera({position = m.vec3(0.5, 1.4, 3.6), clearColor = {r = 0.62, g = 0.76, b = 0.94, a = 1}, antialiasing = 'temporal', samples = 1})
    self.eye:lookAt(m.vec3(0, 0.9, -1.5))
    self:frame({
        hint = 'With one sample and no antialiasing the posts, the wires and the turning frame show hard steps that crawl as the frame turns. Temporal antialiasing smooths them over the frames, fast approximate antialiasing smooths the steps of each frame, and subpixel morphological antialiasing turns the long steps of each frame into ramps while the upright posts stay sharp, and follows the bars that lean close to the diagonal as straight lines, which bend at every step without its diagonal search. Twice the resolution draws four pixels for each pixel and averages them, and half the resolution stretches a softer image. The ball jumps every second: teleported, it lands clean, and moved with motion, temporal antialiasing takes the jump as motion.',
        code = kCode,
        controls = {
            ui.formField{label = 'Method', ui.stepper{id = 'method', items = kMethods, selected = 'temporal', onChange = function(event) self.eye.antialiasing = event.value ~= 'none' and event.value or nil end}},
            ui.formField{label = 'Samples', ui.stepper{id = 'samples', items = kSamples, selected = '1', onChange = function(event) self.eye.samples = tonumber(event.value) end}},
            ui.formField{label = 'Resolution', ui.stepper{id = 'scale', items = kScales, selected = '1', onChange = function(event) self.eye.resolutionScale = tonumber(event.value) end}},
            ui.formField{label = 'Jump', ui.stepper{id = 'jump', items = kJumps, selected = 'teleport', onChange = function(event) self.teleports = event.value == 'teleport' end}},
        },
        focus = 'method',
    })
end

-- The four bars of a square frame that turns around its middle above the ground.
function Antialiasing:placeFrame()
    local turn = m.fromAxisAngle(m.vec3(0.2, 1, 0.1):normalized(), self.time * 0.4)
    local middle = m.vec3(1.4, 1.1, -0.6)
    local bars = {{m.vec3(0, 0.45, 0), {0.9, 0.025, 0.025}}, {m.vec3(0, -0.45, 0), {0.9, 0.025, 0.025}}, {m.vec3(0.45, 0, 0), {0.025, 0.9, 0.025}}, {m.vec3(-0.45, 0, 0), {0.025, 0.9, 0.025}}}
    for index, bar in ipairs(bars) do
        self.bars[index].transform = m.compose(middle + turn:rotate(bar[1]), turn, bar[2])
    end
end

function Antialiasing:update(dt)
    Antialiasing.super.update(self, dt)
    self.time = self.time + dt
    self:placeFrame()
    local jumps = math.floor(self.time)
    if jumps ~= self.jumps then
        self.jumps = jumps
        local place = m.compose({jumps % 2 == 0 and -1.5 or 0.2, 0.35, 0.6})
        if self.teleports then
            self.world:teleport(self.ball, place)
        else
            self.ball.transform = place
        end
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Passes %d, samples %d, scale %.1f, antialiasing %s', rendering.passes or 0, self.eye.samples or 0, self.eye.resolutionScale, self.eye.antialiasing or 'none'))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Antialiasing:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return Antialiasing
