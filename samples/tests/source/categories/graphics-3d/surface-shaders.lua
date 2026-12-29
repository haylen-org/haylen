-- Surface shaders: a pool of lava in a stone rim and a ball of lava on the plinth of the stage, drawn by a surface shader of the test project whose crust drifts over glowing cracks and whose surface heaves, next to a ball of the standard surface, with the time of the world running, slowed or held still and the glow bright, dim or cold.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local outdoors = require('categories.graphics-3d.outdoors')

local SurfaceShaders = haylen.class('SurfaceShaders', Stage3D)

SurfaceShaders.times = {{id = '1', text = 'Real time'}, {id = '0.25', text = 'A quarter'}, {id = '0', text = 'Held still'}}
SurfaceShaders.glows = {{id = '6', text = 'Bright'}, {id = '2', text = 'Dim'}, {id = '0', text = 'Cold'}}

-- The middle and the side of the pool, the height of its lava and of its rim and the width of the rim, in meters, and the radius of the balls.
SurfaceShaders.poolAt = m.vec3(0, 0, -0.9)
SurfaceShaders.poolSize = 2.4
SurfaceShaders.lavaHeight = 0.09
SurfaceShaders.rimHeight = 0.16
SurfaceShaders.rimWidth = 0.2
SurfaceShaders.ballRadius = 0.5

SurfaceShaders.bounds = m.box3d({-1.5, 0, -2.3}, {1.5, 1, 1.4})
SurfaceShaders.yaw = math.rad(-18)
SurfaceShaders.pitch = math.rad(30)

SurfaceShaders.code = [[
local lava = graphics3d.newMaterial({shader = assets.shader('shaders/lava.shader')})
lava:set('lava_glow', {1, 0.3, 0.05, 6})
lava:set('lava_flow', {0.15, 0.05, 0.6, 0})
lava:set('lava_heave', {0.04, 0.3, 0, 0})
world.timeScale = 0.25]]

function SurfaceShaders:enter()
    self:look({bounds = SurfaceShaders.bounds, yaw = SurfaceShaders.yaw, pitch = SurfaceShaders.pitch})
    self:ground()
    local world = self:renderWorld()
    Stage3D.changePost(self:eye(), {effects = {'bloom'}})
    self.lava = graphics3d.newMaterial({shader = assets.shader('shaders/lava.shader')})
    self.lava:set('lava_glow', {1, 0.3, 0.05, 6})
    self.lava:set('lava_flow', {0.15, 0.05, 0.6, 0})
    self.lava:set('lava_heave', {0.04, 0.3, 0, 0})
    local pool = SurfaceShaders.poolAt
    world:add({mesh = outdoors.grid(SurfaceShaders.poolSize, 48), materials = {self.lava}, transform = m.compose(pool + m.vec3(0, SurfaceShaders.lavaHeight, 0))})
    self:addRim(world, pool)
    local radius = SurfaceShaders.ballRadius
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = radius, widthSegments = 64, heightSegments = 32}))
    world:add({mesh = ball, materials = {self.lava}, transform = m.compose({-0.75, radius, 0.75})})
    world:add({mesh = ball, materials = {self:material('scenery')}, transform = m.compose({0.75, radius, 0.75})})
    -- Both labels stand beside the whole scene, the one of the lava at the height of the back of the pool and the one of the standard surface at the height of its ball, so neither covers the other.
    local half = SurfaceShaders.poolSize / 2
    self:label({text = 'Lava surface shader', at = pool + m.vec3(half * 0.6, SurfaceShaders.lavaHeight, -half * 0.6), around = SurfaceShaders.bounds})
    self:label({text = 'Standard surface', at = m.vec3(0.75 + radius * 0.7, radius * 1.2, 0.75), around = SurfaceShaders.bounds})
    self:frame({
        hint = 'The cracks glow and the crust drifts across the pool and the left ball, which share one material, while the right ball keeps the standard surface. Holding the time still freezes the crust and the heave, and a cold glow leaves dark rock.',
        controls = {
            ui.formField{label = 'Time', ui.stepper{id = 'time', items = SurfaceShaders.times, selected = '1', loop = true, onChange = function(event) world.timeScale = tonumber(event.selected) end}},
            ui.formField{label = 'Glow', ui.stepper{id = 'glow', items = SurfaceShaders.glows, selected = '6', loop = true, onChange = function(event) self.lava:set('lava_glow', {1, 0.3, 0.05, tonumber(event.selected)}) end}},
        },
    })
end

-- The stone rim around the pool, four slabs with rounded edges that meet at the corners and stand a little above the lava.
function SurfaceShaders:addRim(world, pool)
    local side = SurfaceShaders.poolSize + SurfaceShaders.rimWidth * 2
    local height = SurfaceShaders.rimHeight
    local width = SurfaceShaders.rimWidth
    local primitives = graphics3d.primitives
    local long = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(side, height, width), radius = 0.03, segments = 3}))
    local short = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(width, height, SurfaceShaders.poolSize), radius = 0.03, segments = 3}))
    local stone = self:material('stone')
    local reach = (SurfaceShaders.poolSize + width) / 2
    for _, sign in ipairs({-1, 1}) do
        world:add({mesh = long, materials = {stone}, transform = m.compose(pool + m.vec3(0, height / 2, sign * reach))})
        world:add({mesh = short, materials = {stone}, transform = m.compose(pool + m.vec3(sign * reach, height / 2, 0))})
    end
end

function SurfaceShaders:update(dt)
    SurfaceShaders.super.update(self, dt)
    self:status(string.format('World time %.1f s', self:renderWorld().time))
end

return SurfaceShaders
