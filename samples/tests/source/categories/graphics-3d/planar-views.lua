-- Mirrors, refractors and portals: three scenes of one world on the stage, each shown alone, a mirror on a wall with a ball, a turning box and a pillar in front of it, a pool cut into the ground whose water shows its floor closer than it lies, and a door whose portal opens onto a garden 40 meters away, each surface showing the view that a camera of its own draws into a render target from the camera of the stage that the person turns.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local PlanarViews = haylen.class('PlanarViews', Stage3D)

PlanarViews.modes = {{id = 'mirror', text = 'Mirror'}, {id = 'water', text = 'Water'}, {id = 'portal', text = 'Portal'}}

-- The layers of each scene: one for what it holds and one for its surface, which the camera that looks through the surface leaves out. The camera of the stage sees the two layers of the scene that shows alone, so no scene shows in the view of another.
PlanarViews.layers = {mirror = {world = 1, surface = 2}, water = {world = 4, surface = 8}, portal = {world = 16, surface = 32}}

-- The color behind what each view through a surface shows: the backdrop of the stage behind the mirror and the water, and the sky over the garden behind the portal.
PlanarViews.skies = {mirror = OrbitView.backdropColor(1), water = OrbitView.backdropColor(1), portal = '#FF9CC4EC'}

-- The middle of each scene along `x`, and the depth and the half side of the pool, in meters.
PlanarViews.mirrorAt = 0
PlanarViews.poolAt = 30
PlanarViews.doorAt = 60
PlanarViews.gardenAt = 100
PlanarViews.poolDepth = 1.2
PlanarViews.poolHalf = 1.6

-- The box of each scene that the camera frames, and the turn the camera starts at in front of it.
PlanarViews.scenes = {
    mirror = {bounds = m.box3d({-2.4, 0, -3.3}, {2.4, 2.6, 1.2}), yaw = math.rad(-20), pitch = math.rad(14)},
    water = {bounds = m.box3d({PlanarViews.poolAt - 2, -1.2, -2}, {PlanarViews.poolAt + 2, 0.3, 2}), yaw = math.rad(-25), pitch = math.rad(45)},
    portal = {bounds = m.box3d({PlanarViews.doorAt - 1.6, 0, -3.6}, {PlanarViews.doorAt + 1.6, 2.9, 0.4}), yaw = math.rad(-22), pitch = math.rad(12)},
}

PlanarViews.code = [[
local reflected = graphics3d.reflect(camera, mirror)
local seen = graphics3d.refract(camera, pool, 1.33)
local beyond = graphics3d.throughPortal(camera, door, exit)
graphics.beginCapture(target)
graphics3d.render(world, reflected)
graphics.endCapture()]]

function PlanarViews:enter()
    self.time = 0
    self.mode = 'mirror'
    self.ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 1, widthSegments = 48, heightSegments = 24}))
    local world = self:renderWorld()
    self.views = {mirror = self:mirrorRoom(world), water = self:pool(world), portal = self:door(world)}
    for mode, view in pairs(self.views) do
        view.clearColor = PlanarViews.skyLight(PlanarViews.skies[mode])
    end
    self:show(self.mode)
    self:frame({
        hint = 'Each surface draws the view of a camera that "reflect", "refract" or "throughPortal" makes from the camera of the stage and the corners of the surface, with an oblique plane at the surface, so nothing between the eye and the surface hides the view. Turn the camera and the views follow it: the mirror reads its image from right to left, the water shows the floor of the pool closer than it lies, as water does, and the door opens onto a garden 40 meters away.',
        controls = {
            ui.formField{label = 'Surface', ui.stepper{id = 'mode', items = PlanarViews.modes, selected = self.mode, loop = true, onChange = function(event) self:show(event.selected) end}},
        },
    })
end

-- Shows the scene of the surface alone and frames it from the turn it starts at.
function PlanarViews:show(mode)
    self.mode = mode
    local scene = PlanarViews.scenes[mode]
    local layers = PlanarViews.layers[mode]
    self:eye().layers = layers.world | layers.surface
    self:look({bounds = scene.bounds, yaw = scene.yaw, pitch = scene.pitch})
end

-- The clear color of a view through a surface, as light that the exposure of the camera of the stage brings back to the color, so the background of the view matches the color it names.
function PlanarViews.skyLight(color)
    local light = m.color(color):linear()
    local scale = 1 / OrbitView.exposure
    return m.fromLinear(m.color(light.r * scale, light.g * scale, light.b * scale, 1))
end

-- Adds a box of the size to the layer of the world at the place, in the color of the palette or in the material, with its edges rounded by at most 3 centimeters.
function PlanarViews:addBox(world, layer, color, at, size)
    local radius = math.min(0.03, size.x / 4, size.y / 4, size.z / 4)
    local mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = size, radius = radius, segments = 3}))
    local material = type(color) == 'string' and self:material(color) or color
    return world:add({mesh = mesh, materials = {material}, transform = m.compose(at), layers = layer})
end

-- Puts a plinth of the size around the center under the scene on its layer.
function PlanarViews:addPlinth(layer, center, size)
    local plinth = self:ground({center = center, size = size})
    plinth.layers = layer
end

-- A rectangle through the three corners of a surface, whose texture coordinates run from `uLeft` at its left edge to the other end of 0 and 1 at its right one, and from 0 at its top.
function PlanarViews.surfaceMesh(corners, uLeft)
    local upperRight = corners.lowerRight + corners.upperLeft - corners.lowerLeft
    local uRight = 1 - uLeft
    return graphics3d.newMesh({
        positions = {corners.lowerLeft, corners.lowerRight, upperRight, corners.upperLeft},
        uv0 = {m.vec2(uLeft, 1), m.vec2(uRight, 1), m.vec2(uRight, 0), m.vec2(uLeft, 0)},
        indices = {1, 2, 3, 1, 3, 4},
    })
end

-- Adds the surface to the layer of the world with an unlit material that shows the texture of its render target, tinted by the color. The target holds the linear light of its view in floats, before the exposure and the tone mapping that the camera of the stage gives the surface with the rest of the world, so the view through the surface keeps the brightness of the world.
function PlanarViews:addSurface(world, layer, corners, uLeft, width, height, tint)
    local target = graphics.newRenderTarget(width, height, {filter = 'linear', colorFormats = {'rgba16Float'}})
    local material = graphics3d.newMaterial({model = 'unlit', baseColor = tint, baseColorTexture = target.texture})
    world:add({mesh = PlanarViews.surfaceMesh(corners, uLeft), materials = {material}, layers = layer})
    return target
end

-- A mirror in a wooden frame on a wall on the plinth, with a red ball, a turning blue box and a yellow pillar in front of it.
function PlanarViews:mirrorRoom(world)
    local x = PlanarViews.mirrorAt
    local layers = PlanarViews.layers.mirror
    local layer = layers.world
    self:addPlinth(layer, m.vec2(x, -1), m.vec2(7.5, 6))
    local corners = {lowerLeft = m.vec3(x - 1.5, 0.45, -2.94), lowerRight = m.vec3(x + 1.5, 0.45, -2.94), upperLeft = m.vec3(x - 1.5, 2.45, -2.94)}
    self:addBox(world, layer, 'stone', m.vec3(x, 1.4, -3.3), m.vec3(6, 2.8, 0.4))
    self:addBox(world, layer, 'wood', m.vec3(x, 1.45, -3.05), m.vec3(3.3, 2.3, 0.1))
    world:add({mesh = self.ball, materials = {self:material('bad')}, transform = m.compose({x - 0.9, 0.45, -1.2}, nil, {0.45, 0.45, 0.45}), layers = layer})
    self:addBox(world, layer, 'accent', m.vec3(x + 1.7, 0.9, 0.2), m.vec3(0.4, 1.8, 0.4))
    local turning = self:addBox(world, layer, 'body', m.vec3(x, 0, 0), m.vec3(0.7, 0.7, 0.7))
    local target = self:addSurface(world, layers.surface, corners, 1, 480, 320, {r = 0.92, g = 0.96, b = 1, a = 1})
    return {corners = corners, target = target, layer = layer, turning = turning, turningAt = m.vec3(x + 0.6, 0.35, -0.6)}
end

-- A pool cut into the ground, whose rim is four blocks with the grid of the plinth on their tops and their inner faces as its walls, with colored balls on its floor and an unlit water surface that tints them blue.
function PlanarViews:pool(world)
    local x = PlanarViews.poolAt
    local depth = PlanarViews.poolDepth
    local half = PlanarViews.poolHalf
    local layers = PlanarViews.layers.water
    local layer = layers.world
    local rim = 1.8
    local ground = self:material('ground')
    local outer = half + rim
    for _, block in ipairs({{0, -(half + rim / 2), outer * 2, rim}, {0, half + rim / 2, outer * 2, rim}, {-(half + rim / 2), 0, rim, half * 2}, {half + rim / 2, 0, rim, half * 2}}) do
        self:addBox(world, layer, ground, m.vec3(x + block[1], -depth / 2, block[2]), m.vec3(block[3], depth, block[4]))
    end
    self:addBox(world, layer, ground, m.vec3(x, -depth - 0.1, 0), m.vec3(half * 2, 0.2, half * 2))
    for index, color in ipairs({'bad', 'accent', 'good', 'soft'}) do
        local angle = index / 4 * math.pi * 2 + 0.4
        world:add({mesh = self.ball, materials = {self:material(color)}, transform = m.compose({x + math.cos(angle) * 0.85, -depth + 0.3, math.sin(angle) * 0.85}, nil, {0.3, 0.3, 0.3}), layers = layer})
    end
    local corners = {lowerLeft = m.vec3(x - half, -0.12, half), lowerRight = m.vec3(x + half, -0.12, half), upperLeft = m.vec3(x - half, -0.12, -half)}
    local target = self:addSurface(world, layers.surface, corners, 0, 400, 400, {r = 0.62, g = 0.84, b = 1, a = 1})
    return {corners = corners, target = target, layer = layer}
end

-- A wooden door on the plinth with a blue box behind it, whose portal opens onto a garden 40 meters away under a sky of its own: a lawn with a stone path that leads to a red ball between round trees and golden pillars.
function PlanarViews:door(world)
    local x = PlanarViews.doorAt
    local layers = PlanarViews.layers.portal
    local layer = layers.world
    self:addPlinth(layer, m.vec2(x, -1.6), m.vec2(6, 6.4))
    self:addBox(world, layer, 'wood', m.vec3(x - 1.15, 1.35, 0), m.vec3(0.3, 2.7, 0.3))
    self:addBox(world, layer, 'wood', m.vec3(x + 1.15, 1.35, 0), m.vec3(0.3, 2.7, 0.3))
    self:addBox(world, layer, 'wood', m.vec3(x, 2.65, 0), m.vec3(2.6, 0.3, 0.3))
    self:addBox(world, layer, 'body', m.vec3(x, 0.6, -3), m.vec3(1.2, 1.2, 1.2))
    local garden = PlanarViews.gardenAt
    self:garden(world, layer, garden)
    local corners = {lowerLeft = m.vec3(x - 1, 0, 0), lowerRight = m.vec3(x + 1, 0, 0), upperLeft = m.vec3(x - 1, 2.5, 0)}
    local exit = {lowerLeft = m.vec3(garden, 0, 1), lowerRight = m.vec3(garden, 0, -1), upperLeft = m.vec3(garden, 2.5, 1)}
    local target = self:addSurface(world, layers.surface, corners, 0, 320, 400, {r = 1, g = 1, b = 1, a = 1})
    return {corners = corners, exit = exit, target = target, layer = layer}
end

-- The garden past the exit of the portal along `+x`: a lawn, a path of stone slabs from the exit to a red ball, round trees on both sides of the path and golden pillars behind the ball.
function PlanarViews:garden(world, layer, at)
    local primitives = graphics3d.primitives
    self:addBox(world, layer, 'good', m.vec3(at + 9, -0.05, 0), m.vec3(20, 0.1, 18))
    for step = 0, 7 do
        self:addBox(world, layer, 'stone', m.vec3(at + 0.8 + step * 1.1, 0.02, (step % 2) * 0.12 - 0.06), m.vec3(0.9, 0.06, 1.1))
    end
    local trunk = graphics3d.newMesh(primitives.cylinder({topRadius = 0.12, bottomRadius = 0.18, height = 1.6, radialSegments = 16}))
    local crown = graphics3d.newMesh(primitives.icosphere({radius = 1, subdivisions = 2}))
    for index, place in ipairs({{2.5, -2.6}, {2.8, 3}, {5.5, -3.4}, {6, 3.2}, {9.5, -2.4}, {10, 2.8}, {13, -4}, {13.5, 4.2}}) do
        local size = 0.9 + (index % 3) * 0.25
        world:add({mesh = trunk, materials = {self:material('wood')}, transform = m.compose({at + place[1], 0.8, place[2]}), layers = layer})
        world:add({mesh = crown, materials = {self:material('good')}, transform = m.compose({at + place[1], 1.6 + size * 0.7, place[2]}, nil, {size, size * 0.9, size}), layers = layer})
    end
    for _, place in ipairs({{12, -1.6}, {12, 1.6}}) do
        self:addBox(world, layer, 'accent', m.vec3(at + place[1], 1.2, place[2]), m.vec3(0.5, 2.4, 0.5))
    end
    world:add({mesh = self.ball, materials = {self:material('bad')}, transform = m.compose({at + 10, 0.7, 0}, nil, {0.7, 0.7, 0.7}), layers = layer})
end

-- The camera that the surface shows, or nil while the camera of the stage stands behind the surface.
function PlanarViews:through(view)
    local eye = self:eye()
    if self.mode == 'mirror' then
        return graphics3d.reflect(eye, view.corners)
    elseif self.mode == 'water' then
        return graphics3d.refract(eye, view.corners, 1.33)
    end
    return graphics3d.throughPortal(eye, view.corners, view.exit)
end

function PlanarViews:update(dt)
    PlanarViews.super.update(self, dt)
    self.time = self.time + dt
    local mirror = self.views.mirror
    mirror.turning.transform = m.compose(mirror.turningAt, m.fromAxisAngle(m.up(), self.time))
    local rendering = debugging.stats().rendering
    self:status(string.format('Views %d, draw calls %d', rendering.views3D or 0, rendering.drawCalls or 0))
end

-- The surface draws the light of its view into its render target over the color behind it, then the stage draws the world through its camera.
function PlanarViews:drawViews()
    local view = self.views[self.mode]
    local camera = self:through(view)
    if camera then
        camera.layers = view.layer
        camera.exposure = 1
        camera.post = {toneMapping = 'none'}
        camera.outputColorSpace = 'linear'
        camera.clear = 'color'
        camera.clearColor = view.clearColor
        graphics.beginCapture(view.target)
        graphics3d.render(self:renderWorld(), camera)
        graphics.endCapture()
    end
    self.orbit:render(self.stage)
end

return PlanarViews
