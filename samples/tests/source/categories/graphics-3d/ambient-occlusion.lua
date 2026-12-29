-- Ambient occlusion: a corner of two walls on the plinth of the stage with boxes, a stack and spheres on its floor under the sky, shown without ambient occlusion on the left of a line that the person drags and with it on the right. The person sets the radius and the strength of the occlusion and how it measures, by a method of the engine or by a shader of the test project, drags a ball and a box across the floor toward the walls and each other, and a tap rolls the ball to where it lands. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')
local WipeStage = require('categories.graphics-3d.wipe-stage')

local AmbientOcclusion = haylen.class('AmbientOcclusion', WipeStage)

AmbientOcclusion.methods = {{id = 'horizons', text = 'Horizons'}, {id = 'hemisphere', text = 'Hemisphere'}, {id = 'shader', text = 'A shader of the app'}}

AmbientOcclusion.yaw = math.rad(30)
AmbientOcclusion.pitch = math.rad(26)

-- The radius of the ball and the size of the box that the person moves, the part of the floor they stay on, inside the walls, the height and the thickness of the walls, and the box of the scene that the camera frames.
AmbientOcclusion.ballRadius = 0.4
AmbientOcclusion.boxSize = 0.8
AmbientOcclusion.floor = m.box3d({-2.25, 0, -1.75}, {2.4, 0, 2.4})
AmbientOcclusion.wallHeight = 2.4
AmbientOcclusion.wallThickness = 0.16
AmbientOcclusion.bounds = m.box3d({-2.5, 0, -2}, {2.4, 2.4, 2.4})

AmbientOcclusion.code = [[
local occlusion = graphics3d.newAmbientOcclusion({radius = 0.5, intensity = 1, method = 'horizons'})
graphics3d.addEffect('roomOcclusion', occlusion, {owner = self})
camera.effects = {'roomOcclusion'}]]

function AmbientOcclusion:enter()
    self:look({bounds = AmbientOcclusion.bounds, yaw = AmbientOcclusion.yaw, pitch = AmbientOcclusion.pitch})
    self:ground()
    local world = self:renderWorld()
    local rig = self:rig()
    local size = AmbientOcclusion.boxSize
    local box = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(size, size, size), radius = 0.03, segments = 3}))
    local sphere = graphics3d.newMesh(graphics3d.primitives.sphere({radius = AmbientOcclusion.ballRadius, widthSegments = 48, heightSegments = 24}))
    -- Two walls meet in a corner behind the objects.
    local height, thickness = AmbientOcclusion.wallHeight, AmbientOcclusion.wallThickness
    local wall = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.01, segments = 2}))
    local stone = self:material('stone')
    world:add({mesh = wall, materials = {stone}, transform = m.compose({0, height / 2, -2 - thickness / 2}, nil, {5 + thickness * 2, height, thickness})})
    world:add({mesh = wall, materials = {stone}, transform = m.compose({-2.5 - thickness / 2, height / 2, 0.2}, nil, {thickness, height, 4.4})})
    world:add({mesh = box, materials = {self:material('scenery')}, transform = m.compose({-1.75, 0.4, -1.25})})
    world:add({mesh = box, materials = {self:material('body')}, transform = m.compose({-1.75, 1.2, -1.25}, m.fromAxisAngle(m.up(), 0.3))})
    for index = 1, 2 do
        world:add({mesh = sphere, materials = {self:material('body')}, transform = m.compose({0.5 + (index - 1) * 0.95, 0.4, -0.2 - (index - 1) * 0.35})})
    end
    self.ballPoint = m.vec3(0.3, 0.4, 1.2)
    self.ball = world:add({mesh = sphere, materials = {self:material('accent')}, transform = m.compose(self.ballPoint)})
    self.boxPoint = m.vec3(-0.6, 0.4, -1.4)
    self.box = world:add({mesh = box, materials = {self:material('wood')}, transform = m.compose(self.boxPoint, m.fromAxisAngle(m.up(), 0.4))})

    -- The occlusion darkens only the light of the sky, so the sky carries most of the light and the sun stays low and soft.
    rig.sky.intensity = 5
    rig.sun.intensity = 1.5
    rig.sun.direction = m.vec3(1, -2, -1.5)
    rig.sun.shadowCascades = 2
    rig.sun.shadowDistance = 14
    self.occlusion = graphics3d.newAmbientOcclusion({radius = 0.5, intensity = 1, method = 'horizons'})
    graphics3d.addEffect('roomOcclusion', self.occlusion, {owner = self})
    self.corners = graphics3d.newEffectMaterial(assets.shader('shaders/effect-corners.shader'), {passes = {{scale = 2}}, denoise = {}, radius = 0.5, strength = 1})
    graphics3d.addEffect('corners', self.corners, {owner = self})
    self.method = 'horizons'
    self:eye().effects = {'roomOcclusion'}
    self:setLabels('Without occlusion', 'With occlusion')

    self:addHandle({id = 'ball', text = 'Ball', color = Test.warm, get = function() return self.ballPoint end, set = function(point) self:moveBall(point) end})
    self:addHandle({id = 'box', text = 'Box', color = Test.accent, get = function() return self.boxPoint end, set = function(point) self:moveBox(point) end})
    self:frame({
        hint = 'With occlusion the creases of the room, the floor under the spheres and the gaps between the boxes darken softly, while the open floor and the walls keep their light. Push the ball or the box against a wall or another object and a soft shadow grows in the gap. A larger radius darkens wider gaps. The shader of the app measures the same creases with 8 points in each pixel, which its denoiser gathers over the frames.',
        act = 'Roll the ball to a point of the floor',
        controls = {
            ui.formField{label = 'Radius in meters', ui.slider{id = 'radius', min = 0.1, max = 1.5, step = 0.05, value = 0.5, showValue = true, onChange = function(event) self.occlusion.radius, self.corners.radius = event.value, event.value end}},
            ui.formField{label = 'Strength', ui.slider{id = 'intensity', min = 0, max = 2, step = 0.1, value = 1, showValue = true, onChange = function(event) self.occlusion.intensity, self.corners.strength = event.value, event.value end}},
            ui.formField{label = 'Method', ui.stepper{id = 'method', items = AmbientOcclusion.methods, selected = 'horizons', wrap = true, onChange = function(event) self:choose(event.selected) end}},
        },
    })
end

-- The occlusion of the engine measures by either of its methods, and the shader of the app takes its place in the camera.
function AmbientOcclusion:choose(method)
    self.method = method
    if method ~= 'shader' then
        self.occlusion.method = method
    end
    self:eye().effects = {method == 'shader' and 'corners' or 'roomOcclusion'}
end

-- Keeps a point of the floor inside the walls, at the height that an object of the half size stands at.
function AmbientOcclusion.onFloor(point, half)
    local area = AmbientOcclusion.floor
    return m.vec3(m.clamp(point.x, area.min.x + half, area.max.x - half), half, m.clamp(point.z, area.min.z + half, area.max.z - half))
end

function AmbientOcclusion:moveBall(point)
    self.ballPoint = AmbientOcclusion.onFloor(point, AmbientOcclusion.ballRadius)
    self.ball.transform = m.compose(self.ballPoint)
end

function AmbientOcclusion:moveBox(point)
    self.boxPoint = AmbientOcclusion.onFloor(point, AmbientOcclusion.boxSize / 2)
    self.box.transform = m.compose(self.boxPoint, m.fromAxisAngle(m.up(), 0.4))
end

-- A tap or the action button rolls the ball to the point of the floor that it meets.
function AmbientOcclusion:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:moveBall(hit.point)
    end
end

-- The card follows the options on screen, written again only when a value it shows changes.
function AmbientOcclusion:showCode()
    local occlusion = self.occlusion
    local lines = {
        string.format("local occlusion = graphics3d.newAmbientOcclusion({radius = %.2f, intensity = %.1f, method = '%s'})", occlusion.radius, occlusion.intensity, occlusion.method),
        "graphics3d.addEffect('roomOcclusion', occlusion, {owner = self})",
        "camera.effects = {'roomOcclusion'}",
    }
    if self.method == 'shader' then
        lines = {
            string.format('local corners = graphics3d.newEffectMaterial(shader, {passes = {{scale = 2}}, denoise = {}, radius = %.2f, strength = %.1f})', occlusion.radius, occlusion.intensity),
            "graphics3d.addEffect('corners', corners, {owner = self})",
            "camera.effects = {'corners'}",
        }
    end
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function AmbientOcclusion:update(dt)
    AmbientOcclusion.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Radius %.2f m, strength %.1f, method %s, effects %d, passes %d', self.occlusion.radius, self.occlusion.intensity, self.method, rendering.effects3D or 0, rendering.passes or 0))
end

return AmbientOcclusion
