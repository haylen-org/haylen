-- Water: a sea of Gerstner waves that the water surface moves on the GPU, with ripples, foam on the sharp crests and light that passes through it, and a buoy that rides the same waves on the CPU, in calm, choppy and stormy weather.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')
local shapes = require('categories.graphics-3d.shapes')

local Water = haylen.class('Water', Test)

local kWeathers = {{id = 'calm', text = 'Calm'}, {id = 'choppy', text = 'Choppy'}, {id = 'storm', text = 'Storm'}}
local kLooks = {{id = 'blend', text = 'Blended'}, {id = 'transmission', text = 'Light through it'}}
local kSeas = {
    calm = {{direction = {1, 0.2}, wavelength = 14, amplitude = 0.12, steepness = 0.3}, {direction = {-0.3, 1}, wavelength = 6, amplitude = 0.04}},
    choppy = {{direction = {1, 0.2}, wavelength = 10, amplitude = 0.3, steepness = 0.6}, {direction = {-0.4, 1}, wavelength = 4, amplitude = 0.1, steepness = 0.7}, {direction = {0.7, -0.6}, wavelength = 2.5, amplitude = 0.04}},
    storm = {{direction = {1, 0.3}, wavelength = 16, amplitude = 0.7, steepness = 0.85}, {direction = {-0.2, 1}, wavelength = 7, amplitude = 0.25, steepness = 0.8}, {direction = {0.8, -0.5}, wavelength = 3, amplitude = 0.08, steepness = 0.6}},
}

-- The sharpness of the crests where the foam starts in each weather, so the foam grows from a few crests of the calm sea to many crests of the storm.
local kFoamStart = {calm = 0.38, choppy = 0.33, storm = 0.25}

-- The parts of the buoy, each a mesh with its paint, the glow of the lamp and its place above the waterline in meters: a red float, a white band, a red cone and a lamp on top.
local kBuoyParts = {
    {shape = {bottomRadius = 0.3, topRadius = 0.24, height = 0.36}, paint = '#FFF0473E', at = 0.02},
    {shape = {bottomRadius = 0.245, topRadius = 0.245, height = 0.07}, paint = '#FFF2EEE6', at = 0.22},
    {shape = {bottomRadius = 0.22, topRadius = 0.02, height = 0.42}, paint = '#FFF0473E', at = 0.46},
    {shape = {bottomRadius = 0.05, topRadius = 0.05, height = 0.08}, paint = '#FFFFC93C', glow = 4, at = 0.69},
}

-- Where the camera stands, and how far the sea reaches from it, where its edge meets the sky less than a degree under the horizon.
Water.eyeAt = m.vec3(0, 2.2, 6)
Water.reach = 150

-- The cells around each ring of the sea, so a cell spans 2 pi over this count of its distance from the camera, which the water reads to fade out the waves that its cells are too coarse for.
Water.segments = 384

local kCode = [[
local waves = m.gerstnerWaves3d({{direction = {1, 0.2}, wavelength = 10, amplitude = 0.3}})
local sea = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend'})
local water = world:addWater({material = sea, waves = waves})
local height, normal = waves:sample(m.vec2(x, z), world.time)]]

function Water:enter()
    self.world = graphics3d.renderWorld(scene.world(self))
    self.sea = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend'})
    self.sea:set('water_color', {0.02, 0.12, 0.16, 0.85})
    self.sea:set('water_surface', {0.05, 0.25, 1.5, 0.4})
    self.sea:set('water_transmission', {0.85, 1.5, 4, 0})
    self.sea:set('water_grid', {0, 2 * math.pi / Water.segments, 0, 0})
    local sand = graphics3d.newMaterial({baseColor = {r = 0.76, g = 0.68, b = 0.5, a = 1}, roughness = 0.95})
    -- The sea reaches the sky in every direction from the camera, with its finest cells under the camera, over a sandy floor that its edge hides.
    self.world:add({mesh = shapes.floor(2 * Water.reach), materials = {sand}, transform = m.compose({0, -1.5, 0})})
    self.world:add({mesh = outdoors.disc(Water.eyeAt, Water.reach, Water.segments), materials = {self.sea}})
    self.water = self.world:addWater({material = self.sea})
    self.buoyParts = {}
    for index, part in ipairs(kBuoyParts) do
        local shape = part.shape
        local mesh = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = shape.topRadius, bottomRadius = shape.bottomRadius, height = shape.height, radialSegments = 32}))
        local color = m.color(part.paint)
        local paint = graphics3d.newMaterial({baseColor = color, roughness = 0.5, emissiveColor = part.glow and color, emissiveStrength = part.glow})
        self.buoyParts[index] = {instance = self.world:add({mesh = mesh, materials = {paint}}), place = m.compose({0, part.at, 0})}
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.3, g = 0.28, b = 0.22, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 3, direction = m.vec3(-0.5, -1, -0.8), castsShadows = true})
    self.eye = graphics3d.newCamera({position = Water.eyeAt, farPlane = Water.reach * 2, clearColor = {r = 0.55, g = 0.72, b = 0.9, a = 1}})
    self.eye:lookAt(m.vec3(0, 0, 0))
    self:weather('choppy')
    self:frame({
        hint = 'The crests sharpen and foam as the weather rises, and the red buoy rides the waves that show, since the shader and the buoy read the same waves at the same time. With light through it, the sand under the water shows bent and tinted.',
        code = kCode,
        controls = {
            ui.formField{label = 'Weather', ui.stepper{id = 'weather', items = kWeathers, selected = 'choppy', onChange = function(event) self:weather(event.value) end}},
            ui.formField{label = 'Look', ui.stepper{id = 'look', items = kLooks, selected = 'blend', onChange = function(event) self.sea.transmission = event.value == 'transmission' and 1 or 0 end}},
        },
        focus = 'weather',
    })
end

function Water:weather(name)
    self.waves = m.gerstnerWaves3d(kSeas[name])
    self.water.waves = self.waves
    self.sea:set('water_foam', {0.9, 0.95, 1, kFoamStart[name]})
end

function Water:update(dt)
    Water.super.update(self, dt)
    local time = self.world.time
    local height, normal = self.waves:sample(m.vec2(0.8, 1.2), time)
    -- The buoy leans with the surface, turned from up toward the normal around the line across the slope.
    local across = m.vec3(normal.z, 0, -normal.x)
    local lean = across:length()
    local turn = lean > 1e-5 and m.fromAxisAngle(across:normalized(), math.asin(math.min(lean, 1))) or nil
    local float = m.compose({0.8, height, 1.2}, turn)
    for _, part in ipairs(self.buoyParts) do
        part.instance.transform = float * part.place
    end
    self:status(string.format('Buoy height %.2f m', height))
end

function Water:render()
    outdoors.render(self, self.world, self.eye)
end

return Water
