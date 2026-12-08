-- Ambient occlusion: a corner of a room with boxes, a stack and spheres on its floor under the sky, shown without ambient occlusion on the left of a line that the person drags and with it on the right. The person sets the radius and the strength of the occlusion and how it measures, drags a ball and a box across the floor toward the walls and each other, and a tap rolls the ball to where it lands. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')
local WipeStage = require('categories.graphics-3d.wipe-stage')
local shapes = require('categories.graphics-3d.shapes')

local AmbientOcclusion = haylen.class('AmbientOcclusion', WipeStage)

AmbientOcclusion.methods = {{id = 'horizons', text = 'Horizons'}, {id = 'hemisphere', text = 'Hemisphere'}}

AmbientOcclusion.yaw = math.rad(30)
AmbientOcclusion.pitch = math.rad(26)

-- The radius of the ball and the size of the box that the person moves, and the part of the floor they stay on, inside the walls.
AmbientOcclusion.ballRadius = 0.4
AmbientOcclusion.boxSize = 0.8
AmbientOcclusion.floor = m.box({-2.1, 0, -1.6}, {2.4, 0, 2.4})

AmbientOcclusion.code = [[
local occlusion = graphics3d.newAmbientOcclusion({radius = 0.5, intensity = 1, method = 'horizons'})
graphics3d.addEffect('roomOcclusion', occlusion, {owner = self})
camera.effects = {'roomOcclusion'}]]

function AmbientOcclusion:enter()
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local plaster = graphics3d.newMaterial({baseColor = {r = 0.82, g = 0.8, b = 0.76, a = 1}, roughness = 0.95})
    local clay = graphics3d.newMaterial({baseColor = {r = 0.78, g = 0.45, b = 0.3, a = 1}, roughness = 0.8})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.62, b = 0.7, a = 1}, roughness = 0.7})
    local floor = shapes.floor(5)
    local box = shapes.box(AmbientOcclusion.boxSize)
    local sphere = shapes.sphere(AmbientOcclusion.ballRadius)
    -- The floor and two walls meet in a corner behind the objects.
    world:add({mesh = floor, materials = {plaster}, transform = m.compose({0, 0, 0.5})})
    world:add({mesh = floor, materials = {plaster}, transform = m.compose({0, 2.5, -2}, m.fromAxisAngle(m.right(), math.pi / 2))})
    world:add({mesh = floor, materials = {plaster}, transform = m.compose({-2.5, 2.5, 0.5}, m.fromAxisAngle(m.forward(), math.pi / 2))})
    world:add({mesh = box, materials = {clay}, transform = m.compose({-1.6, 0.4, -1.1})})
    world:add({mesh = box, materials = {stone}, transform = m.compose({-1.6, 1.2, -1.1}, m.fromAxisAngle(m.up(), 0.3))})
    for index = 1, 2 do
        world:add({mesh = sphere, materials = {stone}, transform = m.compose({0.5 + (index - 1) * 0.95, 0.4, -0.2 - (index - 1) * 0.35})})
    end
    self.ballPoint = m.vec3(0.3, 0.4, 1.2)
    self.ball = world:add({mesh = sphere, materials = {clay}, transform = m.compose(self.ballPoint)})
    self.boxPoint = m.vec3(-0.6, 0.4, -1.4)
    self.box = world:add({mesh = box, materials = {clay}, transform = m.compose(self.boxPoint, m.fromAxisAngle(m.up(), 0.4))})

    -- The occlusion darkens only the light of the sky, so the sky carries most of the light and the sun stays low.
    pane.sky.intensity = 2.2
    pane.sun.intensity = 0.8
    pane.sun.direction = m.vec3(1, -2, -1.5)
    self.occlusion = graphics3d.newAmbientOcclusion({radius = 0.5, intensity = 1, method = 'horizons'})
    graphics3d.addEffect('roomOcclusion', self.occlusion, {owner = self})
    self:eye().effects = {'roomOcclusion'}
    self:setLabels('Without occlusion', 'With occlusion')
    self.orbit:frame(m.box({-2.5, 0, -2}, {2.4, 2.2, 2.4}))

    self:addHandle({id = 'ball', text = 'Ball', color = Test.warm, get = function() return self.ballPoint end, set = function(point) self:moveBall(point) end})
    self:addHandle({id = 'box', text = 'Box', color = Test.accent, get = function() return self.boxPoint end, set = function(point) self:moveBox(point) end})
    self:frame({
        hint = 'With occlusion the creases of the room, the floor under the spheres and the gaps between the boxes darken softly, while the open floor and the walls keep their light. Push the ball or the box against a wall or another object and a soft shadow grows in the gap. A larger radius darkens wider gaps.',
        act = 'Roll the ball to a point of the floor',
        controls = {
            ui.formField{label = 'Radius in meters', ui.slider{id = 'radius', min = 0.1, max = 1.5, step = 0.05, value = 0.5, showValue = true, onChange = function(event) self.occlusion.radius = event.value end}},
            ui.formField{label = 'Strength', ui.slider{id = 'intensity', min = 0, max = 2, step = 0.1, value = 1, showValue = true, onChange = function(event) self.occlusion.intensity = event.value end}},
            ui.formField{label = 'Method', ui.stepper{id = 'method', items = AmbientOcclusion.methods, selected = 'horizons', wrap = true, onChange = function(event) self.occlusion.method = event.value end}},
        },
    })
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
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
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
    self:status(string.format('Radius %.2f m, strength %.1f, method %s, effects %d, passes %d', self.occlusion.radius, self.occlusion.intensity, self.occlusion.method, rendering.effects3D or 0, rendering.passes or 0))
end

return AmbientOcclusion
