-- Shadows: spheres and boxes on a floor cast the shadows of a sun that circles the sky through its cascades, of a spot light that sweeps over them and of a lamp that circles among them, with the cascades from one to four, each light alone or all of them, and the tiles of the shadow atlas that the frame drew.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Shadows = haylen.class('Shadows', Test)

local kCascades = {{id = '1', text = '1 cascade'}, {id = '2', text = '2 cascades'}, {id = '3', text = '3 cascades'}, {id = '4', text = '4 cascades'}}
local kShows = {{id = 'all', text = 'All lights'}, {id = 'sun', text = 'Sun'}, {id = 'spot', text = 'Spot'}, {id = 'lamp', text = 'Lamp'}}

local kCode = [[
local sun = world:addLight({type = 'directional', intensity = 3,
    direction = m.vec3(-1, -2, -1), castsShadows = true, shadowCascades = 4})
world:addLight({type = 'point', intensity = 15, range = 6, castsShadows = true})
world:add({mesh = glass, materials = {glassMaterial}, castsShadows = false})]]

function Shadows:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local floor = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})
    local red = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.18, b = 0.16, a = 1}, roughness = 0.4})
    local blue = graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.5, b = 0.8, a = 1}, roughness = 0.6})
    local glass = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.9, b = 1, a = 0.35}, alphaMode = 'blend', roughness = 0.1})
    local sphere = shapes.sphere(0.45)
    local box = shapes.box(0.8)
    self.world:add({mesh = shapes.floor(24), materials = {floor}})
    for index = 1, 5 do
        local x = (index - 3) * 1.1
        self.world:add({mesh = sphere, materials = {red}, transform = m.compose({x, 0.45, 0.7})})
        self.world:add({mesh = box, materials = {blue}, transform = m.compose({x, 0.4 + (index - 1) * 0.3, -0.9})})
    end
    -- A glass box casts no shadow, as a window lets the light through.
    self.world:add({mesh = box, materials = {glass}, transform = m.compose({0, 0.4, 2}), castsShadows = false})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.8})
    self.sun = self.world:addLight({type = 'directional', color = {r = 1, g = 0.96, b = 0.88, a = 1}, intensity = 3, direction = m.vec3(-1, -2, -1), castsShadows = true, shadowCascades = 4})
    self.spot = self.world:addLight({type = 'spot', color = {r = 0.6, g = 0.85, b = 1, a = 1}, intensity = 80, range = 12, innerConeAngle = 0.25, outerConeAngle = 0.5, castsShadows = true})
    self.lamp = self.world:addLight({type = 'point', color = {r = 1, g = 0.62, b = 0.32, a = 1}, intensity = 15, range = 6, castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 3.2, 6.5), clearColor = Test.stageColor})
    self.eye:lookAt(m.vec3(0, 0.3, 0))
    self:place()
    self:frame({
        hint = 'The shadows soften along their edges and hold still while the sun turns, the glass box casts none, and each cascade covers a farther part of the floor at a lower detail.',
        code = kCode,
        controls = {
            ui.formField{label = 'Cascades', ui.stepper{id = 'cascades', items = kCascades, selected = '4', onChange = function(event) self.sun.shadowCascades = tonumber(event.value) end}},
            ui.formField{label = 'Show', ui.stepper{id = 'show', items = kShows, selected = 'all', wrap = true, onChange = function(event)
                self.sun.visible = event.value == 'all' or event.value == 'sun'
                self.spot.visible = event.value == 'all' or event.value == 'spot'
                self.lamp.visible = event.value == 'all' or event.value == 'lamp'
            end}},
        },
        focus = 'cascades',
    })
end

-- The sun circles the sky slowly, the spot sweeps from side to side above the spheres and the lamp circles between the spheres and the boxes.
function Shadows:place()
    local time = self.time
    self.sun.direction = m.vec3(math.cos(time * 0.3), -2, math.sin(time * 0.3))
    self.spot.position = m.vec3(math.sin(time * 0.7) * 2, 4, 2)
    self.spot.direction = m.vec3(0, -4, -1.5)
    self.lamp.position = m.vec3(math.cos(time * 0.5) * 2.5, 0.9, math.sin(time * 0.5) * 0.4 - 0.1)
end

function Shadows:update(dt)
    Shadows.super.update(self, dt)
    self.time = self.time + dt
    self:place()
    local rendering = debugging.stats().rendering
    self:status(string.format('Shadow tiles %d, draw calls %d', rendering.shadowTiles3D or 0, rendering.drawCalls or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Shadows:render()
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

return Shadows
