-- Antialiasing: a fence of thin posts, a row of wires and a turning frame of thin bars in front of a bright sky, seen twice side by side, on the left with one sample and no antialiasing, on the right with the method, the samples and the resolution that the person picks. The person drags the frame, sets how fast it turns, so its edges crawl, and sends the ball across the view with a jump that temporal antialiasing takes as new where it lands or as motion. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Antialiasing = haylen.class('Antialiasing', Stage3D)

Antialiasing.panes = 2

Antialiasing.methods = {{id = 'temporal', text = 'Temporal'}, {id = 'fxaa', text = 'Fast approximate'}, {id = 'smaa', text = 'Subpixel morphological'}, {id = 'stairs', text = 'Morphological without diagonals'}, {id = 'gather', text = 'A shader of the app'}, {id = 'none', text = 'None'}}
Antialiasing.samples = {{id = '1', text = 'One sample'}, {id = '4', text = 'Four samples'}}
Antialiasing.scales = {{id = '0.5', text = 'Half'}, {id = '1', text = 'Native'}, {id = '2', text = 'Twice'}}
Antialiasing.jumps = {{id = 'teleport', text = 'Teleport'}, {id = 'move', text = 'Move with motion'}}

-- The words of the caption of the right pane for each method and resolution.
Antialiasing.methodNames = {temporal = 'Temporal', fxaa = 'Fast approximate', smaa = 'Subpixel morphological', stairs = 'Morphological without diagonals', gather = 'A shader of the app', none = 'No antialiasing'}
Antialiasing.scaleNames = {[0.5] = 'half resolution', [1] = 'native resolution', [2] = 'twice the resolution'}

-- The sky behind the fence, bright so that every edge against it shows its steps.
Antialiasing.sky = {r = 0.62, g = 0.76, b = 0.94, a = 1}

-- The offsets in pixels that the shader of the app gathers its samples at.
Antialiasing.jitter = {m.vec2(-0.375, -0.125), m.vec2(0.125, -0.375), m.vec2(0.375, 0.125), m.vec2(-0.125, 0.375)}

-- The height the frame turns at, the part of the ground it stays over, and the radius of the ball.
Antialiasing.frameHeight = 1.3
Antialiasing.frameBox = m.box3d({-3, Antialiasing.frameHeight, -2}, {3, Antialiasing.frameHeight, 2})
Antialiasing.ballRadius = 0.35

Antialiasing.code = [[
camera.antialiasing = 'temporal'
camera.samples = 1
camera.resolutionScale = 1.0
world:teleport(ball, m.compose({0.20, 0.35, 0.60}))]]

function Antialiasing:enter()
    self.turn = 0
    self.speed = 0.4
    self.teleports = true
    self.method = 'temporal'
    self.framePoint = m.vec3(1.4, Antialiasing.frameHeight, -0.6)
    self.ballPoint = m.vec3(-1.5, Antialiasing.ballRadius, 0.6)
    self:look({bounds = m.box3d({-3.5, 0, -4.5}, {3.5, 1.8, 1.2}), yaw = Antialiasing.yaw, pitch = Antialiasing.pitch})
    self.scenes = {self:build(self:renderWorld(1)), self:build(self:renderWorld(2))}
    graphics3d.addAntialiasing('stairs', graphics3d.newSmaa({diagonalSteps = 0}), {owner = self})
    graphics3d.addAntialiasing('gather', graphics3d.newAntialiasingMaterial(assets.shader('shaders/antialiasing-gather.shader'), {jitter = Antialiasing.jitter, feedback = 0.85}), {owner = self})
    for index = 1, 2 do
        local eye = self:eye(index)
        eye.clear = 'color'
        eye.clearColor = Antialiasing.sky
        eye.samples = 1
    end
    self:eye(2).antialiasing = 'temporal'

    self:addHandle({id = 'frame', text = 'Frame', pane = 2, box = Antialiasing.frameBox, color = Test.warm, get = function() return self.framePoint end, set = function(point) self.framePoint = point end})
    self:frame({
        hint = 'On the left the posts, the wires and the turning frame show hard steps that crawl as the frame turns. Temporal antialiasing smooths them over the frames, fast approximate antialiasing smooths the steps of each frame, and subpixel morphological antialiasing turns the long steps of each frame into ramps and follows the bars that lean close to the diagonal as straight lines, which bend at every step without its diagonal search. The shader of the app gathers four samples of each pixel over four frames, so its edges are smooth where the view holds still and leave a soft trail where the frame turns. Twice the resolution averages four pixels into each one, and half the resolution stretches a softer image. A teleported ball lands clean, and a ball moved with motion leaves a short trail under temporal antialiasing.',
        act = 'Send the ball where you point',
        controls = {
            ui.formField{label = 'Method', ui.stepper{id = 'method', items = Antialiasing.methods, selected = 'temporal', loop = true, onChange = function(event) self:choose(event.selected) end}},
            ui.formField{label = 'Samples', ui.stepper{id = 'samples', items = Antialiasing.samples, selected = '1', loop = true, onChange = function(event) self:eye(2).samples = tonumber(event.selected) end}},
            ui.formField{label = 'Resolution', ui.stepper{id = 'scale', items = Antialiasing.scales, selected = '1', loop = true, onChange = function(event) self:eye(2).resolutionScale = tonumber(event.selected) end}},
            ui.formField{label = 'Turn of the frame', ui.slider{id = 'speed', min = 0, max = 1.5, value = self.speed, showValue = true, onChange = function(event) self.speed = event.value end}},
            ui.formField{label = 'Jump of the ball', ui.stepper{id = 'jump', items = Antialiasing.jumps, selected = 'teleport', loop = true, onChange = function(event) self.teleports = event.selected == 'teleport' end}},
        },
    })
end

-- Builds the fence, the wires, the frame and the ball in a world, and returns the instances that move.
function Antialiasing:build(world)
    local ground = graphics3d.newMaterial({baseColor = {r = 0.42, g = 0.5, b = 0.36, a = 1}, roughness = 0.9})
    local wood = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.38, b = 0.24, a = 1}, roughness = 0.7})
    local wire = graphics3d.newMaterial({baseColor = {r = 0.12, g = 0.12, b = 0.14, a = 1}, metallic = 1, roughness = 0.35})
    local yellow = graphics3d.newMaterial({baseColor = m.color('#FFFFC93C'), roughness = 0.45})
    local paint = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.2, b = 0.18, a = 1}, roughness = 0.4})
    world:add({mesh = shapes.floor(16), materials = {ground}})
    local post = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    for index = 0, 23 do
        world:add({mesh = post, materials = {wood}, transform = m.compose({-6 + index * 0.5, 0.5, -2.5 - index * 0.1}, nil, {0.05, 1, 0.05})})
    end
    for row = 0, 3 do
        world:add({mesh = post, materials = {wire}, transform = m.compose({-0.25, 0.75 + row * 0.08, -3.6}, m.fromAxisAngle(m.up(), 0.2), {12.5, 0.012, 0.012})})
    end
    local bars = {}
    for index = 1, 4 do
        bars[index] = world:add({mesh = post, materials = {yellow}})
    end
    local ball = world:add({mesh = shapes.sphere(Antialiasing.ballRadius), materials = {paint}, transform = m.compose(self.ballPoint)})
    return {world = world, bars = bars, ball = ball}
end

function Antialiasing:choose(method)
    self.method = method
    self:eye(2).antialiasing = method ~= 'none' and method or nil
end

-- The four bars of a square frame that turns around its middle above the ground.
function Antialiasing:placeFrame()
    local turn = m.fromAxisAngle(m.vec3(0.2, 1, 0.1):normalized(), self.turn)
    local bars = {{m.vec3(0, 0.7, 0), {1.4, 0.03, 0.03}}, {m.vec3(0, -0.7, 0), {1.4, 0.03, 0.03}}, {m.vec3(0.7, 0, 0), {0.03, 1.4, 0.03}}, {m.vec3(-0.7, 0, 0), {0.03, 1.4, 0.03}}}
    for _, scene in ipairs(self.scenes) do
        for index, bar in ipairs(bars) do
            scene.bars[index].transform = m.compose(self.framePoint + turn:rotate(bar[1]), turn, bar[2])
        end
    end
end

-- A tap or the action button sends the ball to the point of the ground that the ray meets, in both worlds, teleported or moved with motion.
function Antialiasing:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if not hit then
        return
    end
    self.ballPoint = m.vec3(m.clamp(hit.point.x, -5, 5), Antialiasing.ballRadius, m.clamp(hit.point.z, -2, 3))
    local place = m.compose(self.ballPoint)
    for _, scene in ipairs(self.scenes) do
        if self.teleports then
            scene.world:teleport(scene.ball, place)
        else
            scene.ball.transform = place
        end
    end
end

-- The card follows the camera of the right pane and the last jump of the ball, written again only when a value it shows changes.
function Antialiasing:showCode()
    local eye = self:eye(2)
    local point = self.ballPoint
    local lines = {}
    if self.method == 'stairs' then
        lines[1] = "graphics3d.addAntialiasing('stairs', graphics3d.newSmaa({diagonalSteps = 0}), {owner = self})"
    end
    if self.method == 'gather' then
        lines[1] = "graphics3d.addAntialiasing('gather', graphics3d.newAntialiasingMaterial(shader, {jitter = jitter, feedback = 0.85}), {owner = self})"
    end
    lines[#lines + 1] = eye.antialiasing and string.format("camera.antialiasing = '%s'", eye.antialiasing) or 'camera.antialiasing = nil'
    lines[#lines + 1] = string.format('camera.samples = %d', eye.samples)
    lines[#lines + 1] = string.format('camera.resolutionScale = %.1f', eye.resolutionScale)
    if self.teleports then
        lines[#lines + 1] = string.format('world:teleport(ball, m.compose({%.2f, %.2f, %.2f}))', point.x, point.y, point.z)
    else
        lines[#lines + 1] = string.format('ball.transform = m.compose({%.2f, %.2f, %.2f})', point.x, point.y, point.z)
    end
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Antialiasing:update(dt)
    Antialiasing.super.update(self, dt)
    self.turn = self.turn + self.speed * dt
    self:placeFrame()
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Passes %d, draw calls %d, %s', rendering.passes or 0, rendering.drawCalls or 0, self:rightCaption()))
end

-- The caption of the right pane names its method, its samples and its resolution.
function Antialiasing:rightCaption()
    local eye = self:eye(2)
    local samples = eye.samples == 1 and 'one sample' or string.format('%d samples', eye.samples)
    return string.format('%s, %s, %s', Antialiasing.methodNames[self.method], samples, Antialiasing.scaleNames[eye.resolutionScale] or 'native resolution')
end

-- Names what each pane draws with in the caption over it.
function Antialiasing:draw(area)
    local captions = {'One sample, no antialiasing', self:rightCaption()}
    for index, text in ipairs(captions) do
        local rect = self.orbit.panes[index].rect
        if rect then
            Test.caption(text, rect.x + 12, rect.y + self.caption / 2, {color = Test.ink, anchor = {0, 0.5}, wrap = false, maxWidth = rect.width - 24, minScale = 0.5, layer = 40})
        end
    end
end

return Antialiasing
