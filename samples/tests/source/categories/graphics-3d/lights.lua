-- Lights: rows of spheres of plastic and of gold, from smooth to rough, on a floor lit by a sun, a sky over the ground, a lamp that circles them and a spot that sweeps over them, each one shown alone or all together, through each curve of tone mapping, with the lights that the view takes and those it cuts.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Lights = haylen.class('Lights', Test)

local kShows = {{id = 'all', text = 'All lights'}, {id = 'sun', text = 'Sun'}, {id = 'sky', text = 'Sky'}, {id = 'lamp', text = 'Lamp'}, {id = 'spot', text = 'Spot'}}
local kCurves = {{id = 'agx', text = 'AgX'}, {id = 'aces', text = 'ACES'}, {id = 'reinhard', text = 'Reinhard'}, {id = 'cineon', text = 'Cineon'}, {id = 'neutral', text = 'Neutral'}, {id = 'none', text = 'None'}}

local kCode = [[
world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -2, -1)})
local lamp = world:addLight({type = 'point', intensity = 20, range = 6})
lamp.position = m.vec3(math.cos(time) * 3, 1.2, math.sin(time) * 3)
local gold = graphics3d.newMaterial({baseColor = {r = 1, g = 0.78, b = 0.34, a = 1}, metallic = 1, roughness = 0.3})
camera.toneMapping = 'aces']]

function Lights:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local sphere = shapes.sphere(0.45)
    local floor = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})
    self.world:add({mesh = shapes.floor(12), materials = {floor}})
    -- Each row runs from a smooth surface on the left to a rough one on the right.
    for index = 1, 5 do
        local roughness = (index - 1) / 4 * 0.85 + 0.1
        local plastic = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.18, b = 0.16, a = 1}, roughness = roughness})
        local gold = graphics3d.newMaterial({baseColor = {r = 1, g = 0.78, b = 0.34, a = 1}, metallic = 1, roughness = roughness})
        local x = (index - 3) * 1.1
        self.world:add({mesh = sphere, materials = {plastic}, transform = m.compose({x, 0.45, 0.7})})
        self.world:add({mesh = sphere, materials = {gold}, transform = m.compose({x, 0.45, -0.7})})
    end
    self.lights = {
        sun = self.world:addLight({type = 'directional', color = {r = 1, g = 0.96, b = 0.88, a = 1}, intensity = 3, direction = m.vec3(-1, -2, -1)}),
        sky = self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.8}),
        lamp = self.world:addLight({type = 'point', color = {r = 1, g = 0.62, b = 0.32, a = 1}, intensity = 20, range = 6}),
        spot = self.world:addLight({type = 'spot', color = {r = 0.6, g = 0.85, b = 1, a = 1}, intensity = 60, range = 10, innerConeAngle = 0.25, outerConeAngle = 0.4}),
    }
    self.eye = graphics3d.newCamera({position = m.vec3(0, 3.2, 6.5), clearColor = Test.stageColor})
    self.eye:lookAt(m.vec3(0, 0.3, 0))
    self:show('all')
    self:place()
    self:frame({
        hint = 'The smooth spheres on the left show small sharp highlights and the rough ones on the right wide soft ones. The gold spheres tint their highlights, and the smooth ones mirror the blue sky above and the brown ground below in their gold, since a metal scatters no light and only mirrors the lights and the sky. Without tone mapping the brightest light clips to flat color.',
        code = kCode,
        controls = {
            ui.formField{label = 'Show', ui.stepper{id = 'show', items = kShows, selected = 'all', wrap = true, onChange = function(event) self:show(event.value) end}},
            ui.formField{label = 'Tone mapping', ui.stepper{id = 'curve', items = kCurves, selected = 'agx', wrap = true, onChange = function(event) self.eye.toneMapping = event.value end}},
        },
        focus = 'show',
    })
end

-- Shows every light, or only the one the stepper names.
function Lights:show(name)
    for key, light in pairs(self.lights) do
        light.visible = name == 'all' or name == key
    end
end

-- The lamp circles the spheres and the spot sweeps from side to side over them.
function Lights:place()
    local time = self.time
    self.lights.lamp.position = m.vec3(math.cos(time) * 3, 1.2, math.sin(time) * 3)
    local sweep = math.sin(time * 0.7) * 2
    self.lights.spot.position = m.vec3(sweep, 4, 1.5)
    self.lights.spot.direction = m.vec3(0, -4, -1.5)
end

function Lights:update(dt)
    Lights.super.update(self, dt)
    self.time = self.time + dt
    self:place()
    local rendering = debugging.stats().rendering
    self:status(string.format('Lights %d, cut %d, draw calls %d', rendering.lights3D or 0, rendering.lightsCut3D or 0, rendering.drawCalls or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Lights:render()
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

return Lights
