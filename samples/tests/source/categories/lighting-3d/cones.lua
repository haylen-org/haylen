-- Spot cones and ranges: a spot light and a lamp over the plinth at dusk, which the person drags, with the inner and the outer angle of the cone of the spot and the range of both lights to set. Rings on the plinth show where the cone of the spot starts to fade and where it ends, and where the reach of the lamp meets the plinth, so a range shorter than the height of a light leaves the plinth under it dark. Two debug drawings of the engine show the whole shape of both lights in the air and the volume that the shadow map of the spot sees. The code card shows both lights with their values.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Cones = haylen.class('Cones', Stage3D)

Cones.yaw = math.rad(-20)
Cones.pitch = math.rad(34)
Cones.bounds = m.box3d({-3, 0, -2.4}, {3, 2.8, 2.4})

-- The boxes that the spot and the lamp move in, and the smallest gap in radians between the inner and the outer angle of the cone.
Cones.spotReach = m.box3d({-2.6, 1.2, -2}, {2.6, 2.8, 2})
Cones.lampReach = m.box3d({-2.6, 0.4, -2}, {2.6, 2, 2})
Cones.gap = math.rad(1)

-- Angles of the sliders come back from degrees, so two angles closer than this many radians count as the same.
Cones.tolerance = 1e-6

-- The debug drawings that the test switches.
Cones.drawings = {'lights3d', 'shadows3d', 'lightHeights3d'}

-- The debug drawing that the test adds, the height of each light over the plinth.
Cones.heightColor = m.color('#FF7DE08A')

-- The rings lie this far above the plinth, so they draw over its grid.
Cones.ringLift = 0.005

Cones.code = [[
local spot = world:addLight({type = 'spot', intensity = 80, range = 5,
    innerConeAngle = math.rad(15), outerConeAngle = math.rad(30), castsShadows = true})
local lamp = world:addLight({type = 'point', intensity = 12, range = 2.5})
debugging.setDrawing('lights3d', true)  -- The shapes of the lights.]]

function Cones:enter()
    self:look({bounds = Cones.bounds, yaw = Cones.yaw, pitch = Cones.pitch})
    self:ground()
    local world = self:renderWorld()
    local rig = self:rig()
    rig.sun.visible = false
    rig.sky.intensity = 0.15

    local primitives = graphics3d.primitives
    local pillar = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.4, 1.4, 0.4), radius = 0.04, segments = 3}))
    world:add({mesh = pillar, materials = {self:material('stone')}, transform = m.compose({-0.4, 0.7, -0.9})})
    world:add({mesh = pillar, materials = {self:material('stone')}, transform = m.compose({0.6, 0.7, 1.1})})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.35})), materials = {self:material('body')}, transform = m.compose({-1.6, 0.35, 0.6})})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.6, 0.5, 0.6), radius = 0.04, segments = 3})), materials = {self:material('wood')}, transform = m.compose({1.9, 0.25, -0.6})})

    self.spot = world:addLight({type = 'spot', color = {r = 1, g = 0.86, b = 0.6, a = 1}, intensity = 80, range = 5, innerConeAngle = math.rad(15), outerConeAngle = math.rad(30), castsShadows = true, position = m.vec3(-1, 2.4, 0), direction = m.vec3(0, -1, 0)})
    self.lamp = world:addLight({type = 'point', color = {r = 0.6, g = 0.8, b = 1, a = 1}, intensity = 12, range = 2.5, position = m.vec3(1.4, 1.1, 0.3)})
    self.fixture = world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.06, bottomRadius = 0.16, height = 0.2, radialSegments = 24})), materials = {self:material('metal')}, castsShadows = false})
    self.bulb = world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.08})), materials = {graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.75, g = 0.88, b = 1, a = 1}})}, castsShadows = false})

    local ring = graphics3d.newMesh(primitives.ring({innerRadius = 0.97, outerRadius = 1, thetaSegments = 96}))
    self.innerRing = world:add({mesh = ring, materials = {graphics3d.newMaterial({model = 'unlit', baseColor = m.color('#FFFFC93C')})}, castsShadows = false})
    self.outerRing = world:add({mesh = ring, materials = {graphics3d.newMaterial({model = 'unlit', baseColor = m.color('#FFF0473E')})}, castsShadows = false})
    self.lampRing = world:add({mesh = ring, materials = {graphics3d.newMaterial({model = 'unlit', baseColor = m.color('#FF8FB0FF')})}, castsShadows = false})
    self:legend({{'#FFFFC93C', 'Inner cone'}, {'#FFF0473E', 'Outer cone'}, {'#FF8FB0FF', 'Lamp range'}})
    self:placeLights()

    self.shown = {}
    for _, name in ipairs(Cones.drawings) do
        self.shown[name] = debugging.drawing(name)
    end

    graphics3d.addDebugDrawer('lightHeights3d', function(draw)
        for _, light in ipairs({self.spot, self.lamp}) do
            local at = light.position
            draw:line(at, m.vec3(at.x, 0, at.z), Cones.heightColor, {depthTest = false})
            draw:text(m.vec3(at.x, at.y / 2, at.z), string.format('%.1f m', at.y), Cones.heightColor)
        end
    end, {owner = self})

    self:addHandle({id = 'spot', text = 'Spot', color = Test.warm, box = Cones.spotReach, get = function() return self.spot.position end, set = function(point) self:moveLight(self.spot, point) end})
    self:addHandle({id = 'lamp', text = 'Lamp', color = Test.accent, box = Cones.lampReach, get = function() return self.lamp.position end, set = function(point) self:moveLight(self.lamp, point) end})
    self:frame({
        hint = 'The spot lights its whole inner cone at full strength and fades to nothing between the yellow and the red ring. The light of both fades with distance to nothing at their range, so a range shorter than the height of a light leaves the plinth under it dark, and the blue ring shows where the reach of the lamp meets the plinth.',
        controls = {
            ui.formField{label = 'Inner cone in degrees', ui.slider{id = 'inner', min = 0, max = 60, step = 1, value = 15, showValue = true, decimals = 0, onChange = function(event) self:cone(math.rad(event.value), nil) end}},
            ui.formField{label = 'Outer cone in degrees', ui.slider{id = 'outer', min = 5, max = 80, step = 1, value = 30, showValue = true, decimals = 0, onChange = function(event) self:cone(nil, math.rad(event.value)) end}},
            ui.formField{label = 'Range of the spot in meters', ui.slider{id = 'spotRange', min = 0.5, max = 8, step = 0.1, value = 5, showValue = true, onChange = function(event) self:reach(self.spot, event.value) end}},
            ui.formField{label = 'Range of the lamp in meters', ui.slider{id = 'lampRange', min = 0.3, max = 5, step = 0.1, value = 2.5, showValue = true, onChange = function(event) self:reach(self.lamp, event.value) end}},
            ui.checkbox{id = 'shapes', text = 'Shapes of the lights', checked = self.shown.lights3d, onChange = function(event) debugging.setDrawing('lights3d', event.checked) end},
            ui.checkbox{id = 'volume', text = 'Shadow volume of the spot', checked = self.shown.shadows3d, onChange = function(event) debugging.setDrawing('shadows3d', event.checked) end},
            ui.checkbox{id = 'heights', text = 'Heights of the lights, a drawing of the app', checked = self.shown.lightHeights3d, onChange = function(event) self:showHeights(event.checked) end},
        },
    })
end

-- The drawings stay as the app had them once the test leaves.
function Cones:exit()
    for name, shown in pairs(self.shown) do
        debugging.setDrawing(name, shown)
    end
    Cones.super.exit(self)
end

-- Sets the inner or the outer angle of the cone. An inner angle past the outer one pushes the outer one out first, and an outer angle inside the inner one pulls the inner one in first, so the cone stays valid at every step and both sliders show the angles of the light.
function Cones:cone(inner, outer)
    local spot = self.spot
    if inner then
        if inner + Cones.gap > spot.outerConeAngle + Cones.tolerance then
            spot.outerConeAngle = inner + Cones.gap
            self:set('outer', {value = math.deg(spot.outerConeAngle)})
        end
        spot.innerConeAngle = inner
    else
        if outer - Cones.gap < spot.innerConeAngle - Cones.tolerance then
            spot.innerConeAngle = math.max(outer - Cones.gap, 0)
            self:set('inner', {value = math.deg(spot.innerConeAngle)})
        end
        spot.outerConeAngle = outer
    end
    self:placeLights()
end

-- Moves the spot or the lamp to the point.
function Cones:moveLight(light, point)
    light.position = point
    self:placeLights()
end

-- Sets the range of the spot or the lamp in meters.
function Cones:reach(light, range)
    light.range = range
    self:placeLights()
end

-- The radius of the circle where a sphere of the radius around a light at the height meets the plinth, or `nil` when it stays above it.
function Cones.reachOnFloor(range, height)
    if range <= height then
        return nil
    end
    return math.sqrt(range * range - height * height)
end

-- Puts the fixture and the bulb at their lights, lays the rings of the cone and of the reach of the lamp on the plinth and writes the card.
function Cones:placeLights()
    local spot, lamp = self.spot, self.lamp
    local at = spot.position
    self.fixture.transform = m.compose(at + m.vec3(0, 0.1, 0))
    self.bulb.transform = m.compose(lamp.position)

    local inner = at.y * math.tan(spot.innerConeAngle)
    local outer = at.y * math.tan(spot.outerConeAngle)
    local reach = Cones.reachOnFloor(spot.range, at.y)
    self.innerRing.visible = reach ~= nil and inner > 0
    self.outerRing.visible = reach ~= nil
    self.innerRing.transform = m.compose(m.vec3(at.x, Cones.ringLift, at.z), nil, {math.max(inner, 0.01), 1, math.max(inner, 0.01)})
    self.outerRing.transform = m.compose(m.vec3(at.x, Cones.ringLift, at.z), nil, {outer, 1, outer})

    local lampReach = Cones.reachOnFloor(lamp.range, lamp.position.y)
    self.lampRing.visible = lampReach ~= nil
    if lampReach then
        self.lampRing.transform = m.compose(m.vec3(lamp.position.x, Cones.ringLift, lamp.position.z), nil, {lampReach, 1, lampReach})
    end
    self:showLights()
end

-- Turns the drawing of the test on or off, which the card then shows.
function Cones:showHeights(shown)
    self.heights = shown
    debugging.setDrawing('lightHeights3d', shown)
    self:showLights()
end

-- The card shows both lights with the values on screen.
function Cones:showLights()
    local spot, lamp = self.spot, self.lamp
    local lines = {
        string.format("local spot = world:addLight({type = 'spot', intensity = 80, range = %.1f,", spot.range),
        string.format('    innerConeAngle = math.rad(%.0f), outerConeAngle = math.rad(%.0f), castsShadows = true})', math.deg(spot.innerConeAngle), math.deg(spot.outerConeAngle)),
        string.format("local lamp = world:addLight({type = 'point', intensity = 12, range = %.1f})", lamp.range),
        "debugging.setDrawing('lights3d', true)  -- The shapes of the lights.",
    }
    if self.heights then
        lines[#lines + 1] = "graphics3d.addDebugDrawer('lightHeights3d', function(draw) draw:line(at, floor, green) end)"
        lines[#lines + 1] = "debugging.setDrawing('lightHeights3d', true)  -- A drawing of the app."
    end
    self:setCode(table.concat(lines, '\n'))
end

function Cones:update(dt)
    Cones.super.update(self, dt)
    local rendering = debugging.stats().rendering
    self:status(string.format('Spot %.0f to %.0f degrees, range %.1f m, lamp range %.1f m, lights %d, draw calls %d', math.deg(self.spot.innerConeAngle), math.deg(self.spot.outerConeAngle), self.spot.range, self.lamp.range, rendering.lights3D or 0, rendering.drawCalls or 0))
end

return Cones
