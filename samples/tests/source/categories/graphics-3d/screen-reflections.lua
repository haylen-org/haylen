-- Reflections of the screen: glowing pillars, turning cubes and a glowing orb on a polished dark floor, shown without the reflections of the screen on the left of a line that the person drags and with them on the right. The person drags the orb across the floor, sets the roughness of the floor, the roughness from which the floor reflects only the sky and how far the rays travel, stops the cubes, and a tap moves the orb to where it lands, so the floor mirrors what stands on it, blurred as it grows rough. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')
local WipeStage = require('categories.graphics-3d.wipe-stage')
local shapes = require('categories.graphics-3d.shapes')

local ScreenReflections = haylen.class('ScreenReflections', WipeStage)

ScreenReflections.yaw = math.rad(-10)
ScreenReflections.pitch = math.rad(18)

-- The radius of the orb, the height it floats at and the part of the floor it stays over.
ScreenReflections.orbRadius = 0.25
ScreenReflections.orbHeight = 0.45
ScreenReflections.floor = m.box3d({-2.5, 0, -2}, {2.5, 0, 2.5})

ScreenReflections.code = [[
local floor = graphics3d.newMaterial({baseColor = {r = 0.08, g = 0.08, b = 0.1, a = 1}, roughness = 0.05})
local mirror = graphics3d.newScreenReflections({maxRoughness = 0.6, distance = 10})
graphics3d.addEffect('floorReflections', mirror, {owner = self})
camera.effects = {'floorReflections'}]]

-- How thick the polished slab under the scene stands, in meters.
ScreenReflections.slabHeight = 0.12

function ScreenReflections:enter()
    self:look({bounds = m.box3d({-1.6, 0, -1.4}, {1.6, 1.8, 1.4}), yaw = ScreenReflections.yaw, pitch = ScreenReflections.pitch})
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    self.floorMaterial = graphics3d.newMaterial({baseColor = {r = 0.08, g = 0.08, b = 0.1, a = 1}, roughness = 0.05})
    local primitives = graphics3d.primitives
    local slab = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(4.4, ScreenReflections.slabHeight, 3.6), radius = 0.04, segments = 3}))
    world:add({mesh = slab, materials = {self.floorMaterial}, transform = m.compose({0, -ScreenReflections.slabHeight / 2, 0})})
    local colors = {{r = 1, g = 0.35, b = 0.2, a = 1}, {r = 0.3, g = 0.9, b = 0.5, a = 1}, {r = 0.3, g = 0.55, b = 1, a = 1}}
    local pillar = graphics3d.newMesh(primitives.cylinder({topRadius = 0.13, bottomRadius = 0.13, height = 1.8, radialSegments = 32}))
    for index, color in ipairs(colors) do
        local glow = graphics3d.newMaterial({model = 'unlit', baseColor = color})
        world:add({mesh = pillar, materials = {glow}, transform = m.compose({-1.8 + index * 0.9, 0.9, -1.2})})
    end
    local cube = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.5, 0.5, 0.5), radius = 0.04, segments = 3}))
    local clay = self:material('wood')
    self.cubes = {}
    for index = 0, 1 do
        self.cubes[#self.cubes + 1] = world:add({mesh = cube, materials = {clay}, transform = m.compose({-1 + index * 2, 0.25, 0.4})})
    end
    self.orbPoint = m.vec3(0, ScreenReflections.orbHeight, 0.9)
    local light = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1, g = 0.85, b = 0.4, a = 1}})
    self.orb = world:add({mesh = shapes.sphere(ScreenReflections.orbRadius), materials = {light}, transform = m.compose(self.orbPoint)})

    pane.sky.intensity = 0.5
    pane.sun.intensity = 1.5
    pane.sun.direction = m.vec3(0.5, -1, -0.8)
    self.mirror = graphics3d.newScreenReflections({maxRoughness = 0.6, distance = 10})
    graphics3d.addEffect('floorReflections', self.mirror, {owner = self})
    self:eye().effects = {'floorReflections'}
    self:setLabels('Without reflections', 'With reflections')
    self.time = 0
    self.turning = true

    self:addHandle({id = 'orb', text = 'Orb', color = Test.warm, get = function() return self.orbPoint end, set = function(point) self:moveOrb(point) end})
    self:frame({
        hint = 'With reflections the polished floor mirrors the glowing pillars, the cubes and the orb in their colors, upside down below them and fading toward the edges of the view, while without them it reflects only the dim sky. A rougher floor blurs the reflections, and past the most rough surface that the reflections reach the floor shows the sky alone. What the view does not see, such as the back of a cube, never shows in the floor.',
        act = 'Move the orb to a point of the floor',
        controls = {
            ui.formField{label = 'Floor roughness', ui.slider{id = 'roughness', min = 0, max = 0.8, step = 0.05, value = 0.05, showValue = true, onChange = function(event) self.floorMaterial.roughness = event.value end}},
            ui.formField{label = 'Most rough surface reflected', ui.slider{id = 'maxRoughness', min = 0, max = 1, step = 0.05, value = 0.6, showValue = true, onChange = function(event) self.mirror.maxRoughness = event.value end}},
            ui.formField{label = 'Ray distance in meters', ui.slider{id = 'distance', min = 0.5, max = 20, step = 0.5, value = 10, showValue = true, decimals = 1, onChange = function(event) self.mirror.distance = event.value end}},
            ui.toggle{id = 'turning', text = 'Turning cubes', checked = true, onChange = function(event) self.turning = event.checked end},
        },
    })
end

function ScreenReflections:moveOrb(point)
    local area = ScreenReflections.floor
    self.orbPoint = m.vec3(m.clamp(point.x, area.min.x, area.max.x), ScreenReflections.orbHeight, m.clamp(point.z, area.min.z, area.max.z))
    self.orb.transform = m.compose(self.orbPoint)
end

-- A tap or the action button moves the orb over the point of the floor that it meets.
function ScreenReflections:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:moveOrb(hit.point)
    end
end

-- The card follows the options on screen, written again only when a value it shows changes.
function ScreenReflections:showCode()
    local mirror = self.mirror
    local lines = {
        string.format('local floor = graphics3d.newMaterial({baseColor = {r = 0.08, g = 0.08, b = 0.1, a = 1}, roughness = %.2f})', self.floorMaterial.roughness),
        string.format('local mirror = graphics3d.newScreenReflections({maxRoughness = %.2f, distance = %.1f})', mirror.maxRoughness, mirror.distance),
        "graphics3d.addEffect('floorReflections', mirror, {owner = self})",
        "camera.effects = {'floorReflections'}",
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ScreenReflections:update(dt)
    ScreenReflections.super.update(self, dt)
    if self.turning then
        self.time = self.time + dt
        for index, cube in ipairs(self.cubes) do
            cube.transform = m.compose({-1 + (index - 1) * 2, 0.25, 0.4}, m.fromAxisAngle(m.up(), self.time * (index == 1 and 0.6 or -0.4)))
        end
    end
    self:showCode()
    local floor = self.floorMaterial.roughness > self.mirror.maxRoughness and 'reflects the sky alone' or 'reflects the view'
    local rendering = debugging.stats().rendering
    self:status(string.format('Floor roughness %.2f, %s, effects %d, passes %d, tier %s', self.floorMaterial.roughness, floor, rendering.effects3D or 0, rendering.passes or 0, graphics3d.tier()))
end

return ScreenReflections
