-- Mirrors, refractors and portals: a camera that sways in front of a mirror on a wall, circles a pool whose water shows its floor closer than it lies, or walks past a door whose portal opens onto a garden far away, each surface showing the view that a camera of its own draws into a render target.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local PlanarViews = haylen.class('PlanarViews', Test)

local kModes = {{id = 'mirror', text = 'Mirror'}, {id = 'water', text = 'Water'}, {id = 'portal', text = 'Portal'}}

-- The layer of the surfaces, which the cameras that look through them leave out.
local kSurfaceLayer = 2
local kWorldLayer = 1

local kCode = [[
local reflected = graphics3d.reflect(camera, mirror)
local seen = graphics3d.refract(camera, pool, 1.33)
local beyond = graphics3d.throughPortal(camera, door, exit)
graphics.beginCapture(target)
graphics3d.render(world, reflected)
graphics.endCapture()]]

local kSky = {r = 0.55, g = 0.68, b = 0.9, a = 1}

function PlanarViews:enter()
    self.time = 0
    self.mode = 'mirror'
    self.eye = graphics3d.newCamera({clearColor = kSky})
    self.box = shapes.box(1)
    self.views = {mirror = self:mirrorRoom(), water = self:pool(), portal = self:door()}
    self:place()
    self:frame({
        hint = 'Each surface draws the view of a camera that "reflect", "refract" or "throughPortal" makes from the camera of the frame and the corners of the surface, with an oblique plane at the surface, so nothing between the eye and the surface hides the view. The mirror reads its image from right to left, the water shows the floor of the pool closer than it lies, as water does, and the door opens onto a garden 40 meters away.',
        code = kCode,
        controls = {
            ui.formField{label = 'Surface', ui.stepper{id = 'mode', items = kModes, selected = self.mode, onChange = function(event) self.mode = event.value end}},
        },
        focus = 'mode',
    })
end

-- A world with a floor at the height, 0 when left out, a sky light and a sun.
function PlanarViews:newWorld(floorColor, floorHeight)
    local world = graphics3d.newRenderWorld()
    world:add({mesh = shapes.floor(14), materials = {graphics3d.newMaterial({baseColor = floorColor, roughness = 0.9})}, transform = m.compose({0, floorHeight or 0, 0})})
    world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.3, b = 0.22, a = 1}, intensity = 0.8})
    world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 3, direction = m.vec3(-1, -2, -1.2)})
    return world
end

function PlanarViews:paint(r, g, b)
    return graphics3d.newMaterial({baseColor = {r = r, g = g, b = b, a = 1}, roughness = 0.5})
end

-- A rectangle through the three corners of a surface, whose texture coordinates run from `uLeft` at its left edge to the other end of 0 and 1 at its right one, and from 0 at its top.
function PlanarViews:surfaceMesh(corners, uLeft)
    local upperRight = corners.lowerRight + corners.upperLeft - corners.lowerLeft
    local uRight = 1 - uLeft
    return graphics3d.newMesh({
        positions = {corners.lowerLeft, corners.lowerRight, upperRight, corners.upperLeft},
        uv0 = {m.vec2(uLeft, 1), m.vec2(uRight, 1), m.vec2(uRight, 0), m.vec2(uLeft, 0)},
        indices = {1, 2, 3, 1, 3, 4},
    })
end

-- Adds the surface to the world with an unlit material that shows the texture of its render target, tinted by the color.
function PlanarViews:addSurface(world, corners, uLeft, width, height, tint)
    local target = graphics.newRenderTarget(width, height, {filter = 'linear'})
    local material = graphics3d.newMaterial({model = 'unlit', baseColor = tint, baseColorTexture = target.texture})
    world:add({mesh = self:surfaceMesh(corners, uLeft), materials = {material}, layers = kSurfaceLayer})
    return target
end

-- A mirror in a dark frame on a wall, with a red ball, a turning blue box and a yellow pillar in front of it.
function PlanarViews:mirrorRoom()
    local world = self:newWorld({r = 0.62, g = 0.58, b = 0.52, a = 1})
    local corners = {lowerLeft = m.vec3(-1.5, 0.2, -3), lowerRight = m.vec3(1.5, 0.2, -3), upperLeft = m.vec3(-1.5, 2.2, -3)}
    world:add({mesh = self.box, materials = {self:paint(0.8, 0.78, 0.72)}, transform = m.compose({0, 1.5, -3.3}, nil, {8, 3, 0.4})})
    world:add({mesh = self.box, materials = {self:paint(0.25, 0.16, 0.1)}, transform = m.compose({0, 1.2, -3.06}, nil, {3.3, 2.3, 0.1})})
    world:add({mesh = shapes.sphere(0.5), materials = {self:paint(0.9, 0.2, 0.15)}, transform = m.compose({-0.9, 0.5, -1})})
    world:add({mesh = self.box, materials = {self:paint(0.95, 0.8, 0.2)}, transform = m.compose({1.9, 1, 0.8}, nil, {0.4, 2, 0.4})})
    local turning = world:add({mesh = self.box, materials = {self:paint(0.15, 0.4, 0.95)}})
    local target = self:addSurface(world, corners, 1, 480, 320, {r = 0.9, g = 0.95, b = 1, a = 1})
    return {world = world, corners = corners, target = target, turning = turning, turningAt = m.vec3(0.7, 0.6, -0.4)}
end

-- A pool cut into the ground, with colored balls on its floor and an unlit water surface that tints them blue.
function PlanarViews:pool()
    local world = self:newWorld({r = 0.3, g = 0.62, b = 0.72, a = 1}, -1.2)
    local stone = self:paint(0.78, 0.74, 0.66)
    -- The ground around the pool is four blocks whose inner faces are the walls of the pool, from the floor at -1.2 meters to the ground at 0.
    for _, block in ipairs({{0, -6, 14, 8}, {0, 6, 14, 8}, {-6, 0, 8, 4}, {6, 0, 8, 4}}) do
        world:add({mesh = self.box, materials = {stone}, transform = m.compose({block[1], -0.6, block[2]}, nil, {block[3], 1.2, block[4]})})
    end
    for index, color in ipairs({{0.9, 0.2, 0.15}, {0.95, 0.8, 0.2}, {0.2, 0.75, 0.3}, {0.6, 0.3, 0.85}}) do
        local angle = index / 4 * math.pi * 2
        world:add({mesh = shapes.sphere(0.3), materials = {self:paint(color[1], color[2], color[3])}, transform = m.compose({math.cos(angle) * 1.1, -1.2 + 0.3, math.sin(angle) * 1.1})})
    end
    local corners = {lowerLeft = m.vec3(-2, 0, 2), lowerRight = m.vec3(2, 0, 2), upperLeft = m.vec3(-2, 0, -2)}
    local target = self:addSurface(world, corners, 0, 400, 400, {r = 0.7, g = 0.88, b = 1, a = 1})
    return {world = world, corners = corners, target = target}
end

-- A door in a plaza with a blue box behind it, whose portal opens onto a green garden with golden pillars and a red ball 40 meters away.
function PlanarViews:door()
    local world = self:newWorld({r = 0.62, g = 0.6, b = 0.56, a = 1})
    local frame = self:paint(0.35, 0.25, 0.18)
    world:add({mesh = self.box, materials = {frame}, transform = m.compose({-1.15, 1.35, 0}, nil, {0.3, 2.7, 0.3})})
    world:add({mesh = self.box, materials = {frame}, transform = m.compose({1.15, 1.35, 0}, nil, {0.3, 2.7, 0.3})})
    world:add({mesh = self.box, materials = {frame}, transform = m.compose({0, 2.65, 0}, nil, {2.6, 0.3, 0.3})})
    world:add({mesh = self.box, materials = {self:paint(0.15, 0.4, 0.95)}, transform = m.compose({0, 0.6, -3}, nil, {1.2, 1.2, 1.2})})
    world:add({mesh = shapes.floor(14), materials = {self:paint(0.3, 0.6, 0.25)}, transform = m.compose({47, 0.01, 0})})
    local gold = self:paint(0.95, 0.75, 0.25)
    for _, place in ipairs({{43, -2}, {43, 2}, {48, -2.5}, {48, 2.5}}) do
        world:add({mesh = self.box, materials = {gold}, transform = m.compose({place[1], 1.2, place[2]}, nil, {0.5, 2.4, 0.5})})
    end
    world:add({mesh = shapes.sphere(0.8), materials = {self:paint(0.9, 0.2, 0.15)}, transform = m.compose({46, 0.8, 0})})
    local corners = {lowerLeft = m.vec3(-1, 0, 0), lowerRight = m.vec3(1, 0, 0), upperLeft = m.vec3(-1, 2.5, 0)}
    local exit = {lowerLeft = m.vec3(40, 0, 1), lowerRight = m.vec3(40, 0, -1), upperLeft = m.vec3(40, 2.5, 1)}
    local target = self:addSurface(world, corners, 0, 320, 400, {r = 1, g = 1, b = 1, a = 1})
    return {world = world, corners = corners, exit = exit, target = target}
end

-- Places the camera of the frame for the surface that shows.
function PlanarViews:place()
    local sway = math.sin(self.time * 0.6)
    if self.mode == 'mirror' then
        self.eye.position = m.vec3(sway * 2.5, 1.6, 4.5)
        self.eye:lookAt(m.vec3(0, 1, -3))
    elseif self.mode == 'water' then
        local angle = self.time * 0.3
        self.eye.position = m.vec3(math.cos(angle) * 5, 3.5, math.sin(angle) * 5)
        self.eye:lookAt(m.vec3(0, -0.6, 0))
    else
        self.eye.position = m.vec3(sway * 2.5, 1.5, 5)
        self.eye:lookAt(m.vec3(0, 1.25, 0))
    end
end

-- The camera that the surface shows, or nil while the camera of the frame stands behind the surface.
function PlanarViews:through(view)
    if self.mode == 'mirror' then
        return graphics3d.reflect(self.eye, view.corners)
    elseif self.mode == 'water' then
        return graphics3d.refract(self.eye, view.corners, 1.33)
    end
    return graphics3d.throughPortal(self.eye, view.corners, view.exit)
end

function PlanarViews:update(dt)
    PlanarViews.super.update(self, dt)
    self.time = self.time + dt
    local mirror = self.views.mirror
    mirror.turning.transform = m.compose(mirror.turningAt, m.fromAxisAngle(m.up(), self.time), {0.7, 0.7, 0.7})
    self:place()
    local rendering = debugging.stats().rendering
    self:status(string.format('Views %d, draw calls %d', rendering.views3D or 0, rendering.drawCalls or 0))
end

-- The surface draws its view into its render target, and the camera of the frame covers the play area, whose place on the screen it takes as a share of the visible area.
function PlanarViews:render()
    local view = self.views[self.mode]
    local camera = self:through(view)
    if camera then
        camera.layers = kWorldLayer
        graphics.beginCapture(view.target)
        graphics3d.render(view.world, camera)
        graphics.endCapture()
    end

    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(view.world, self.eye)
end

return PlanarViews
