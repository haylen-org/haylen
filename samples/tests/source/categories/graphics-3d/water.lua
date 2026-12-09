-- Water: a sea of Gerstner waves that the water surface moves on the GPU, with ripples, foam on the sharp crests and light that passes through it, and a buoy that rides the same waves on the CPU, in calm, choppy and stormy weather.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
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

local kCode = [[
local waves = m.gerstnerWaves3d({{direction = {1, 0.2}, wavelength = 10, amplitude = 0.3}})
local sea = graphics3d.newMaterial({shader = graphics3d.getShader('water'), alphaMode = 'blend'})
graphics3d.setWaves(sea, waves, world.time)
local height, normal = waves:sample(m.vec2(x, z), world.time)]]

function Water:enter()
    self.world = graphics3d.newRenderWorld()
    self.sea = graphics3d.newMaterial({shader = graphics3d.getShader('water'), alphaMode = 'blend'})
    self.sea:set('water_color', {0.02, 0.12, 0.16, 0.85})
    self.sea:set('water_foam', {0.9, 0.95, 1, 0.35})
    self.sea:set('water_surface', {0.05, 0.25, 1.5, 0.4})
    self.sea:set('water_transmission', {0.85, 1.5, 4, 0})
    local sand = graphics3d.newMaterial({baseColor = {r = 0.76, g = 0.68, b = 0.5, a = 1}, roughness = 0.95})
    local paint = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.25, b = 0.15, a = 1}, roughness = 0.5})
    self.world:add({mesh = shapes.floor(40), materials = {sand}, transform = m.compose({0, -1.5, 0})})
    self.world:add({mesh = outdoors.grid(24, 96), materials = {self.sea}})
    self.buoy = self.world:add({mesh = shapes.box(0.4), materials = {paint}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.3, g = 0.28, b = 0.22, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 3, direction = m.vec3(-0.5, -1, -0.8), castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 2.2, 6), clearColor = {r = 0.55, g = 0.72, b = 0.9, a = 1}})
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
end

function Water:update(dt)
    Water.super.update(self, dt)
    local time = self.world.time
    graphics3d.setWaves(self.sea, self.waves, time)
    local height, normal = self.waves:sample(m.vec2(0.8, 1.2), time)
    -- The buoy leans with the surface, turned from up toward the normal around the line across the slope.
    local across = m.vec3(normal.z, 0, -normal.x)
    local lean = across:length()
    local turn = lean > 1e-5 and m.fromAxisAngle(across:normalized(), math.asin(math.min(lean, 1))) or nil
    self.buoy.transform = m.compose({0.8, height, 1.2}, turn)
    self:status(string.format('Buoy height %.2f m', height))
end

function Water:render()
    outdoors.render(self, self.world, self.eye)
end

return Water
