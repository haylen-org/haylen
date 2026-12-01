-- Lights: rows of spheres of plastic and of gold, from smooth to rough, on a floor lit by a sun, a sky over the ground, a lamp that circles them and a spot that sweeps over them, each one shown alone or all together, with the lights that the view takes and those it cuts.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')

local Lights = haylen.class('Lights', Test)

local kShows = {{id = 'all', text = 'All lights'}, {id = 'sun', text = 'Sun'}, {id = 'sky', text = 'Sky'}, {id = 'lamp', text = 'Lamp'}, {id = 'spot', text = 'Spot'}}

local kCode = [[
world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -2, -1)})
local lamp = world:addLight({type = 'point', intensity = 20, range = 6})
lamp.position = m.vec3(math.cos(time) * 3, 1.2, math.sin(time) * 3)
local gold = graphics3d.newMaterial({baseColor = {r = 1, g = 0.78, b = 0.34, a = 1}, metallic = 1, roughness = 0.3})]]

-- A sphere of the radius with its normals, made of rings from the top to the bottom, whose triangles run counter-clockwise seen from outside.
function Lights.makeSphere(radius)
    local rings, segments = 16, 32
    local positions, normals, indices = {}, {}, {}
    for ring = 0, rings do
        local polar = math.pi * ring / rings
        for segment = 0, segments do
            local azimuth = math.pi * 2 * segment / segments
            local x, y, z = math.sin(polar) * math.sin(azimuth), math.cos(polar), math.sin(polar) * math.cos(azimuth)
            positions[#positions + 1] = m.vec3(x * radius, y * radius, z * radius)
            normals[#normals + 1] = m.vec3(x, y, z)
        end
    end
    for ring = 0, rings - 1 do
        for segment = 0, segments - 1 do
            local top = ring * (segments + 1) + segment + 1
            local bottom = top + segments + 1
            for _, index in ipairs({top, bottom, bottom + 1, top, bottom + 1, top + 1}) do
                indices[#indices + 1] = index
            end
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
end

-- A square floor of the size that faces up.
function Lights.makeFloor(size)
    local half = size * 0.5
    local up = m.vec3(0, 1, 0)
    return graphics3d.newMesh({positions = {m.vec3(-half, 0, half), m.vec3(half, 0, half), m.vec3(half, 0, -half), m.vec3(-half, 0, -half)}, normals = {up, up, up, up}, indices = {1, 2, 3, 1, 3, 4}})
end

function Lights:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local sphere = Lights.makeSphere(0.45)
    local floor = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})
    self.world:add({mesh = Lights.makeFloor(12), materials = {floor}})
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
        hint = 'The smooth spheres on the left show small sharp highlights and the rough ones on the right wide soft ones. The gold spheres tint their highlights, and the smooth ones look dark, since a metal scatters no light and only mirrors the lights.',
        code = kCode,
        controls = {
            ui.formField{label = 'Show', ui.stepper{id = 'show', items = kShows, selected = 'all', wrap = true, onChange = function(event) self:show(event.value) end}},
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
