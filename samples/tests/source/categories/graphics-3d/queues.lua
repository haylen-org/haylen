-- Queues and backgrounds: a pedestal with a clay box, a glass ball and a wall in front of a painted sunset that the camera shows behind its surfaces. The person picks how the background image fits the view and how bright it is, drags the gold marker behind the wall, where it shows through in the overlay queue and hides with the world, and turns the depth prepass on and off, which changes the passes and the draw calls but nothing that shows. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Queues = haylen.class('Queues', Stage3D)

Queues.fits = {{id = 'cover', text = 'Cover'}, {id = 'contain', text = 'Contain'}, {id = 'stretch', text = 'Stretch'}, {id = 'color', text = 'Clear color only'}}

Queues.yaw = math.rad(-20)
Queues.pitch = math.rad(16)

-- The height the marker floats at over the pedestal and the part of the pedestal it stays over.
Queues.markerHeight = 0.75
Queues.markerBox = m.box3d({-1.9, Queues.markerHeight, -1.1}, {1.9, Queues.markerHeight, 1.1})

Queues.code = [[
camera.clear = 'image'
camera.background = {image = sunset, fit = 'cover', intensity = 1.00}
local gold = graphics3d.newMaterial({model = 'unlit', overlay = true})
marker.transform = m.compose({1.60, 0.75, 0.30})
camera.depthPrepass = false]]

function Queues:enter()
    self:look({bounds = m.box3d({-2.1, -0.3, -1.3}, {2.1, 1.2, 1.3}), yaw = Queues.yaw, pitch = Queues.pitch})
    self.time = 0
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local stone = self:material('stone')
    local clay = self:material('wood')
    local primitives = graphics3d.primitives
    local block = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    local glass = graphics3d.newMaterial({baseColor = {r = 0.7, g = 0.88, b = 1, a = 0.35}, roughness = 0.1, alphaMode = 'blend'})
    self.gold = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1, g = 0.78, b = 0.2, a = 1}, overlay = true})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(4.2, 0.3, 2.6), radius = 0.05, segments = 3})), materials = {stone}, transform = m.compose({0, -0.15, 0})})
    world:add({mesh = block, materials = {clay}, transform = m.compose({-1, 0.3, 0.2}, m.fromAxisAngle(m.up(), 0.5), {0.6, 0.6, 0.6})})
    world:add({mesh = shapes.sphere(0.4), materials = {glass}, transform = m.compose({0, 0.4, 0.5})})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.15, 1.1, 1.4), radius = 0.03, segments = 2})), materials = {self:material('scenery')}, transform = m.compose({1.1, 0.55, 0.3})})
    world:add({mesh = block, materials = {clay}, transform = m.compose({1.6, 0.2, 0.3}, nil, {0.4, 0.4, 0.4})})
    self.markerPoint = m.vec3(1.6, Queues.markerHeight, 0.3)
    self.marker = world:add({mesh = shapes.box(0.22), materials = {self.gold}})

    -- The sunset lights the pedestal warm from the side the painting shows it.
    pane.sky.color = {r = 1, g = 0.78, b = 0.6, a = 1}
    pane.sky.groundColor = {r = 0.3, g = 0.25, b = 0.3, a = 1}
    pane.sky.intensity = 0.8
    pane.sun.color = {r = 1, g = 0.82, b = 0.62, a = 1}
    pane.sun.direction = m.vec3(-0.6, -0.5, -0.8)
    self.sunset = assets.texture('safe-area/sunset-sea.png', {filter = 'linear'})
    local eye = self:eye()
    eye.clear = 'image'
    eye.clearColor = {r = 0.09, g = 0.11, b = 0.15, a = 1}
    eye.background = {image = self.sunset, fit = 'cover', intensity = 1}

    self:addHandle({id = 'marker', text = 'Marker', box = Queues.markerBox, color = Test.warm, get = function() return self.markerPoint end, set = function(point) self.markerPoint = point end})
    self:frame({
        hint = 'The sunset shows behind the pedestal and through the glass ball. Cover fills the view and cuts the edges of the painting, contain shows all of it with bars of the clear color, and stretch fills the view out of shape. Behind the wall the gold marker still shows in the overlay queue and hides with the world. The prepass adds a pass and draw calls and changes nothing that you see.',
        act = 'Put the marker where you point',
        controls = {
            ui.formField{label = 'Background', ui.stepper{id = 'fit', items = Queues.fits, selected = 'cover', wrap = true, onChange = function(event) self:fit(event.selected) end}},
            ui.formField{label = 'Brightness of the background', ui.slider{id = 'intensity', min = 0, max = 2, value = 1, showValue = true, onChange = function(event) self:brighten(event.value) end}},
            ui.toggle{id = 'overlay', text = 'Marker in the overlay queue', checked = true, onChange = function(event) self.gold.overlay = event.checked end},
            ui.toggle{id = 'prepass', text = 'Depth prepass', checked = false, onChange = function(event) self:eye().depthPrepass = event.checked end},
        },
    })
end

function Queues:fit(value)
    local eye = self:eye()
    if value == 'color' then
        eye.clear = 'color'
        return
    end
    eye.clear = 'image'
    eye.background = {image = self.sunset, fit = value, intensity = eye.background.intensity}
end

function Queues:brighten(value)
    local eye = self:eye()
    eye.background = {image = self.sunset, fit = eye.background.fit, intensity = value}
end

-- A tap or the action button puts the marker over the point of the pedestal that the ray meets at the height it floats at.
function Queues:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), self.markerPoint))
    if hit then
        local box = Queues.markerBox
        self.markerPoint = m.vec3(m.clamp(hit.point.x, box.min.x, box.max.x), Queues.markerHeight, m.clamp(hit.point.z, box.min.z, box.max.z))
    end
end

-- The card follows the background, the marker and the prepass on screen, written again only when a value it shows changes.
function Queues:showCode()
    local eye = self:eye()
    local point = self.markerPoint
    local lines = {}
    if eye.clear == 'image' then
        lines[1] = "camera.clear = 'image'"
        lines[2] = string.format("camera.background = {image = sunset, fit = '%s', intensity = %.2f}", eye.background.fit, eye.background.intensity)
    else
        lines[1] = "camera.clear = 'color'"
    end
    lines[#lines + 1] = string.format("local gold = graphics3d.newMaterial({model = 'unlit', overlay = %s})", tostring(self.gold.overlay))
    lines[#lines + 1] = string.format('marker.transform = m.compose({%.2f, %.2f, %.2f})', point.x, point.y, point.z)
    lines[#lines + 1] = string.format('camera.depthPrepass = %s', tostring(eye.depthPrepass))
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Queues:update(dt)
    Queues.super.update(self, dt)
    self.time = self.time + dt
    self.marker.transform = m.compose(self.markerPoint, m.fromAxisAngle(m.vec3(0.4, 1, 0.3):normalized(), self.time * 1.5))
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Passes %d, draw calls %d, depth prepass %s', rendering.passes or 0, rendering.drawCalls or 0, self:eye().depthPrepass and 'on' or 'off'))
end

return Queues
