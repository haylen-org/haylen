-- Queues and backgrounds: a pedestal with a clay box, a glass ball and a wall, in front of a painted sunset that the camera shows behind its surfaces by each fit of its background image, a gold marker in the overlay queue that floats over a box hidden behind the wall, and a depth prepass that draws the depth of the opaque surfaces before the view lights them.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Queues = haylen.class('Queues', Test)

local kFits = {{id = 'cover', text = 'Cover'}, {id = 'contain', text = 'Contain'}, {id = 'stretch', text = 'Stretch'}, {id = 'color', text = 'Clear color only'}}
local kMarkers = {{id = 'overlay', text = 'Overlay queue'}, {id = 'world', text = 'With the world'}}
local kPrepass = {{id = 'off', text = 'Prepass off'}, {id = 'on', text = 'Prepass on'}}

local kCode = [[
camera.clear = 'image'
camera.background = {image = assets.texture('safe-area/sunset-sea.png'), fit = 'cover'}
local marker = graphics3d.newMaterial({model = 'unlit', baseColor = gold, overlay = true})
camera.depthPrepass = true]]

function Queues:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local stone = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.58, b = 0.52, a = 1}, roughness = 0.85})
    local clay = graphics3d.newMaterial({baseColor = {r = 0.8, g = 0.46, b = 0.3, a = 1}, roughness = 0.7})
    local glass = graphics3d.newMaterial({baseColor = {r = 0.7, g = 0.88, b = 1, a = 0.35}, roughness = 0.1, alphaMode = 'blend'})
    self.marker = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1, g = 0.78, b = 0.2, a = 1}, overlay = true})
    self.world:add({mesh = shapes.box(1), materials = {stone}, transform = m.compose({0, -0.35, 0}, nil, {4, 0.3, 2.4})})
    self.world:add({mesh = shapes.box(0.6), materials = {clay}, transform = m.compose({-0.9, 0.1, 0.2}, m.fromAxisAngle(m.up(), 0.5))})
    self.world:add({mesh = shapes.sphere(0.4), materials = {glass}, transform = m.compose({0.1, 0.2, 0.5})})
    self.world:add({mesh = shapes.box(1), materials = {stone}, transform = m.compose({1.1, 0.35, 0.3}, nil, {0.15, 1.1, 1.2})})
    self.world:add({mesh = shapes.box(0.4), materials = {clay}, transform = m.compose({1.6, 0, 0.3})})
    self.diamond = self.world:add({mesh = shapes.box(0.22), materials = {self.marker}})
    self.world:addLight({type = 'hemisphere', color = {r = 1, g = 0.78, b = 0.6, a = 1}, groundColor = {r = 0.3, g = 0.25, b = 0.3, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.82, b = 0.62, a = 1}, intensity = 2.5, direction = m.vec3(-0.6, -0.5, -0.8), castsShadows = true})
    self.sunset = assets.texture('safe-area/sunset-sea.png', {filter = 'linear'})
    self.eye = graphics3d.newCamera({position = m.vec3(-0.6, 1.1, 4.4), clear = 'image', clearColor = Test.stageColor, background = {image = self.sunset}})
    self.eye:lookAt(m.vec3(0.2, 0.1, 0))
    self:frame({
        hint = 'The sunset fills the view behind the pedestal and shows through the glass ball. Cover fills the view and cuts the edges of the painting, contain shows all of it with bars of the clear color, and stretch fills the view out of shape. The gold marker over the box behind the wall shows through the wall in the overlay queue and hides behind it with the world. The prepass changes nothing that you see.',
        code = kCode,
        controls = {
            ui.formField{label = 'Background', ui.stepper{id = 'fit', items = kFits, selected = 'cover', onChange = function(event) self:fit(event.value) end}},
            ui.formField{label = 'Marker', ui.stepper{id = 'marker', items = kMarkers, selected = 'overlay', onChange = function(event) self.marker.overlay = event.value == 'overlay' end}},
            ui.formField{label = 'Depth', ui.stepper{id = 'prepass', items = kPrepass, selected = 'off', onChange = function(event) self.eye.depthPrepass = event.value == 'on' end}},
        },
        focus = 'fit',
    })
end

function Queues:fit(value)
    if value == 'color' then
        self.eye.clear = 'color'
        return
    end
    self.eye.clear = 'image'
    self.eye.background = {image = self.sunset, fit = value}
end

function Queues:update(dt)
    Queues.super.update(self, dt)
    self.time = self.time + dt
    local bob = 0.62 + math.sin(self.time * 2) * 0.06
    self.diamond.transform = m.compose({1.6, bob, 0.3}, m.fromAxisAngle(m.vec3(0.4, 1, 0.3):normalized(), self.time * 1.5))
    local rendering = debugging.stats().rendering
    self:status(string.format('Passes %d, draw calls %d, depth prepass %s', rendering.passes or 0, rendering.drawCalls or 0, self.eye.depthPrepass and 'on' or 'off'))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Queues:render()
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

return Queues
