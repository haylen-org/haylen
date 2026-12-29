-- Path tracing: a small room under one lamp, drawn as usual on the left and by paths of light on the right, whose image starts with noise and gets clean while nothing moves. The person rolls a ball of glass over the floor, which starts the image over, and sets the paths of each pixel, the bounces of the light and the smoothing at the end.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local PathTracing = haylen.class('PathTracing', Stage3D)

PathTracing.panes = 2
PathTracing.yaw = math.rad(-6)
PathTracing.pitch = math.rad(5)

-- The room inside its walls and how thick they stand, in meters.
PathTracing.size = m.vec3(4, 3, 3.6)
PathTracing.wall = 0.12

-- The lamp under the ceiling: its width and depth in meters, its light in candela per square meter and its color.
PathTracing.lamp = {size = m.vec2(1.5, 1.1), intensity = 34, color = {r = 1, g = 0.93, b = 0.8, a = 1}}

-- The radius of the ball of glass and the part of the floor it rolls over.
PathTracing.radius = 0.45
PathTracing.floor = m.box3d({-1.45, PathTracing.radius, 0.2}, {1.45, PathTracing.radius, 1.3})

PathTracing.samples = {{id = '64', text = '64'}, {id = '256', text = '256'}, {id = '1024', text = '1024'}, {id = '4096', text = '4096'}}

-- The words that the status shows for each state of the image.
PathTracing.states = {preparing = 'Getting the room ready', tracing = 'Following paths', done = 'Done'}

-- The seconds that the automatic run waits for the image at most.
PathTracing.patience = 20

PathTracing.code = [[
camera.pathTracing = {samples = 256, bounces = 8, denoise = true}

local progress = camera:pathTracingProgress(world)
print(progress.state, progress.samples, progress.total)]]

function PathTracing:enter()
    local half = PathTracing.size * 0.5
    self:look({bounds = m.box3d({-half.x, 0, -half.z}, {half.x, PathTracing.size.y, half.z}), yaw = PathTracing.yaw, pitch = PathTracing.pitch})
    self.ballPoint = m.vec3(0.75, PathTracing.radius, 0.85)
    self.waited = 0
    self.paths = {samples = 256, bounces = 8, denoise = true}
    self.balls = {self:build(1), self:build(2)}
    self:title(1, 'Usual drawing')
    self:title(2, 'Path tracing')
    self:eye(2).pathTracing = self.paths

    self:addHandle({id = 'ball', text = 'Glass', pane = 2, box = PathTracing.floor, color = Test.accent, get = function() return self.ballPoint end, set = function(point) self:roll(point) end})
    self:frame({
        hint = 'Both views show the same room. On the right the red and the green wall color the white ones, the shadows are as soft as the lamp is large, the glass gathers the light on the floor and the metal ball mirrors the whole room. The image starts over when the ball or the camera moves and gets clean while both stand still.',
        act = 'Roll the glass where you point',
        controls = {
            ui.progress{id = 'progress', value = 0, text = 'Image'},
            ui.formField{label = 'Paths of each pixel', ui.stepper{id = 'samples', items = PathTracing.samples, selected = '256', onChange = function(event) self:change('samples', tonumber(event.selected)) end}},
            ui.formField{label = 'Bounces of the light', ui.slider{id = 'bounces', min = 1, max = 12, step = 1, value = 8, showValue = true, decimals = 0, onChange = function(event) self:change('bounces', math.floor(event.value + 0.5)) end}},
            ui.toggle{id = 'denoise', text = 'Smooth the noise at the end', checked = true, onChange = function(event) self:change('denoise', event.checked) end},
        },
    })
end

-- A ball of enough triangles that a mirror and a glass show no facets.
function PathTracing.ball(radius)
    return graphics3d.newMesh(graphics3d.primitives.sphere({radius = radius, widthSegments = 128, heightSegments = 64}))
end

-- Builds the room in the world of a pane, lit by its lamp alone, and returns the ball of glass.
function PathTracing:build(pane)
    local rig = self:rig(pane)
    rig.sun.visible = false
    rig.sky.visible = false

    local world = self:renderWorld(pane)
    local white = graphics3d.newMaterial({baseColor = {r = 0.88, g = 0.86, b = 0.82, a = 1}, roughness = 0.9})
    local red = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.2, b = 0.16, a = 1}, roughness = 0.9})
    local green = graphics3d.newMaterial({baseColor = {r = 0.24, g = 0.68, b = 0.3, a = 1}, roughness = 0.9})
    local size, wall = PathTracing.size, PathTracing.wall
    local slab = graphics3d.newMesh(graphics3d.primitives.box({size = m.vec3(1, 1, 1)}))
    local slabs = {
        {white, {0, -wall / 2, 0}, {size.x + wall * 2, wall, size.z}},
        {white, {0, size.y + wall / 2, 0}, {size.x + wall * 2, wall, size.z}},
        {white, {0, size.y / 2, -(size.z + wall) / 2}, {size.x + wall * 2, size.y + wall * 2, wall}},
        {red, {-(size.x + wall) / 2, size.y / 2, 0}, {wall, size.y, size.z}},
        {green, {(size.x + wall) / 2, size.y / 2, 0}, {wall, size.y, size.z}},
    }
    for _, part in ipairs(slabs) do
        world:add({mesh = slab, materials = {part[1]}, transform = m.compose(part[2], nil, part[3])})
    end

    -- A tall block, a ball of polished metal on a low block, and the ball of glass.
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.95, 1.7, 0.95), radius = 0.03, segments = 3}))
    world:add({mesh = block, materials = {white}, transform = m.compose({-0.85, 0.85, -0.75}, m.fromAxisAngle(m.up(), math.rad(18)))})
    local stand = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1.1, 0.4, 1.1), radius = 0.03, segments = 3}))
    world:add({mesh = stand, materials = {white}, transform = m.compose({0.95, 0.2, -0.7}, m.fromAxisAngle(m.up(), math.rad(-14)))})
    local metal = graphics3d.newMaterial({baseColor = {r = 0.95, g = 0.93, b = 0.9, a = 1}, metallic = 1, roughness = 0.04})
    world:add({mesh = PathTracing.ball(0.5), materials = {metal}, transform = m.compose({0.95, 0.9, -0.7})})
    local glass = graphics3d.newMaterial({transmission = 1, ior = 1.5, refraction = 'sphere', thickness = PathTracing.radius * 2, roughness = 0})

    -- The camera sees no light itself, so a glowing panel shows the lamp just above the light that it stands for.
    local lamp = PathTracing.lamp
    local under = size.y - 0.02
    local glow = graphics3d.newMaterial({model = 'unlit', baseColor = lamp.color, doubleSided = true})
    world:add({mesh = shapes.floor(1), materials = {glow}, castsShadows = false, transform = m.compose({0, under, 0}, nil, {lamp.size.x, 1, lamp.size.y})})
    world:addLight({type = 'rectangle', color = lamp.color, intensity = lamp.intensity, range = 20, size = lamp.size, position = m.vec3(0, under - 0.01, 0), direction = m.vec3(0, -1, 0), widthAxis = m.vec3(1, 0, 0)})
    return world:add({mesh = PathTracing.ball(PathTracing.radius), materials = {glass}, transform = m.compose(self.ballPoint)})
end

function PathTracing:roll(point)
    self.ballPoint = point
    for _, ball in ipairs(self.balls) do
        ball.transform = m.compose(point)
    end
end

-- Hands the camera of the right view its path tracing with one option changed, and writes the card with it.
function PathTracing:change(key, value)
    local paths = self.paths
    paths[key] = value
    self:eye(2).pathTracing = paths
    self:setCode(string.format('camera.pathTracing = {samples = %d, bounces = %d, denoise = %s}\n\nlocal progress = camera:pathTracingProgress(world)\nprint(progress.state, progress.samples, progress.total)', paths.samples, paths.bounces, tostring(paths.denoise)))
end

-- A tap or the action button rolls the glass to the point of the floor that the ray meets.
function PathTracing:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), self.ballPoint))
    if hit then
        local floor = PathTracing.floor
        self:roll(m.vec3(m.clamp(hit.point.x, floor.min.x, floor.max.x), PathTracing.radius, m.clamp(hit.point.z, floor.min.z, floor.max.z)))
    end
end

-- The automatic run waits for the finished image, within a bound that a slow GPU ends.
function PathTracing:hasPendingSteps()
    local progress = self:eye(2):pathTracingProgress(self:renderWorld(2))
    return PathTracing.states[progress.state] ~= nil and progress.state ~= 'done' and self.waited < PathTracing.patience
end

function PathTracing:update(dt)
    PathTracing.super.update(self, dt)
    self.waited = self.waited + dt
    local progress = self:eye(2):pathTracingProgress(self:renderWorld(2))
    if progress.state == 'unsupported' then
        self:status(progress.reason)
        return
    end
    local share = progress.samples / progress.total
    if share ~= self.shownShare then
        self.shownShare = share
        self:set('progress', {value = share})
    end
    self:status(string.format('%s: %d of %d paths for each pixel', PathTracing.states[progress.state], progress.samples, progress.total))
end

return PathTracing
