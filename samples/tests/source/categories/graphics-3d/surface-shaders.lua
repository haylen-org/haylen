-- Surface shaders: a pool and a ball of lava drawn by a surface shader of the test project, whose crust drifts over glowing cracks and whose surface heaves, next to a ball of the standard surface, with the time of the world running, slowed or held still.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')
local outdoors = require('categories.graphics-3d.outdoors')
local shapes = require('categories.graphics-3d.shapes')

local SurfaceShaders = haylen.class('SurfaceShaders', Test)

local kTimes = {{id = '1', text = 'Real time'}, {id = '0.25', text = 'A quarter'}, {id = '0', text = 'Held still'}}
local kGlows = {{id = '6', text = 'Bright'}, {id = '2', text = 'Dim'}, {id = '0', text = 'Cold'}}

local kCode = [[
local lava = graphics3d.newMaterial({shader = assets.shader('shaders/lava.shader')})
lava:set('lava_glow', {1, 0.3, 0.05, 6})
lava:set('lava_flow', {0.15, 0.05, 0.6, 0})
lava:set('lava_heave', {0.04, 0.3, 0, 0})
world.timeScale = 0.25]]

function SurfaceShaders:enter()
    self.world = graphics3d.newRenderWorld()
    self.lava = graphics3d.newMaterial({shader = assets.shader('shaders/lava.shader')})
    self.lava:set('lava_glow', {1, 0.3, 0.05, 6})
    self.lava:set('lava_flow', {0.15, 0.05, 0.6, 0})
    self.lava:set('lava_heave', {0.04, 0.3, 0, 0})
    local rock = graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.28, b = 0.26, a = 1}, roughness = 0.85})
    self.world:add({mesh = outdoors.grid(6, 48), materials = {self.lava}})
    self.world:add({mesh = shapes.sphere(0.6), materials = {self.lava}, transform = m.compose({-0.9, 0.6, 0})})
    self.world:add({mesh = shapes.sphere(0.6), materials = {rock}, transform = m.compose({0.9, 0.6, 0})})
    self.world:addLight({type = 'hemisphere', color = {r = 0.3, g = 0.32, b = 0.4, a = 1}, groundColor = {r = 0.4, g = 0.12, b = 0.04, a = 1}, intensity = 0.6})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.9, b = 0.8, a = 1}, intensity = 1.5, direction = m.vec3(-1, -2, -0.5), castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 2.4, 4.2), clearColor = Test.stageColor, postEffects = {'bloom'}})
    self.eye:lookAt(m.vec3(0, 0.3, 0))
    self:frame({
        hint = 'The cracks glow and the crust drifts across the pool and the left ball, which share one material, while the right ball keeps the standard surface. Holding the time still freezes the crust and the heave, and a cold glow leaves dark rock.',
        code = kCode,
        controls = {
            ui.formField{label = 'Time', ui.stepper{id = 'time', items = kTimes, selected = '1', onChange = function(event) self.world.timeScale = tonumber(event.value) end}},
            ui.formField{label = 'Glow', ui.stepper{id = 'glow', items = kGlows, selected = '6', onChange = function(event) self.lava:set('lava_glow', {1, 0.3, 0.05, tonumber(event.value)}) end}},
        },
        focus = 'time',
    })
end

function SurfaceShaders:update(dt)
    SurfaceShaders.super.update(self, dt)
    self:status(string.format('World time %.1f s', self.world.time))
end

function SurfaceShaders:render()
    outdoors.render(self, self.world, self.eye)
end

return SurfaceShaders
