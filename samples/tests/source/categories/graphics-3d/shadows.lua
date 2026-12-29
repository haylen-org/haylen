-- Shadows: balls and posts on the plinth of the stage cast the shadows of the sun through its cascades, of a spot light and of a lamp, and a glass ball on a stand gathers the light it lets through into a bright spot. The person drags the sun across the sky, the spot over the floor and the lamp among the shapes, turns each light on and off, picks how the lights cast their shadows, through the shadow atlas, through volumes or flattened onto the plinth, and what the glass does to the light, a caustic, a tinted shadow or none, sets the cascades of the sun, how they share its distance and how much they blend, how far its shadows reach and whether they fall on the plinth, and taps the floor to put a crate there. The status shows the tiles of the shadow atlas that the frame drew.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Shadows = haylen.class('Shadows', Stage3D)

Shadows.cascades = {{id = '1', text = '1 cascade'}, {id = '2', text = '2 cascades'}, {id = '3', text = '3 cascades'}, {id = '4', text = '4 cascades'}}

Shadows.methods = {{id = 'map', text = 'Shadow maps'}, {id = 'volume', text = 'Shadow volumes'}, {id = 'planar', text = 'Planar shadows'}}
Shadows.glasses = {{id = 'caustics', text = 'Focuses the light'}, {id = 'tint', text = 'Tints its shadow'}, {id = 'none', text = 'Casts no shadow'}}

-- What the label of the glass ball says for what the ball does on this device with the method of the lights.
Shadows.glassLabels = {caustics = 'Glass focuses the light', tint = 'Glass tints its shadow', none = 'Glass casts no shadow'}

Shadows.yaw = math.rad(-20)
Shadows.pitch = math.rad(32)

-- The point the sun and the spot shine toward, the heights the spot and the lamp start at, the center and the radius of the glass ball and the height of its stand, the side of a crate, how many crates the plinth holds before the oldest moves, and the box of the scene that the camera frames, which holds the lights that the person drags as they start.
Shadows.center = m.vec3(0, 0.4, 0)
Shadows.spotHeight = 3
Shadows.lampHeight = 0.9
Shadows.glassCenter = m.vec3(0, 0.72, 2)
Shadows.glassRadius = 0.42
Shadows.standHeight = 0.3
Shadows.crateSize = 0.6
Shadows.crateCount = 6
Shadows.bounds = m.box3d({-2.7, 0, -1.4}, {2.7, 3, 2.5})

Shadows.code = [[
sun.shadowMethod = 'map'
sun.shadowCascades = 4
sun.shadowDistance = 30
sun.shadowCascadeSplit = 0.75
sun.shadowCascadeBlend = 0.1
spot.castsShadows = true
lamp.castsShadows = true
glass.caustics = true]]

function Shadows:enter()
    self:look({bounds = Shadows.bounds, yaw = Shadows.yaw, pitch = Shadows.pitch})
    self.plinth = self:ground()
    local world = self:renderWorld()
    local rig = self:rig()
    local sphere = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.45, widthSegments = 48, heightSegments = 24}), {shadowVolume = true})
    self.boxMesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 4}), {shadowVolume = true})
    for index = 1, 5 do
        local x = (index - 3) * 1.1
        local height = 0.8 + (index - 1) * 0.3
        world:add({mesh = sphere, materials = {self:material('body')}, transform = m.compose({x, 0.45, 0.7})})
        world:add({mesh = self.boxMesh, materials = {self:material('scenery')}, transform = m.compose({x, height / 2, -0.9}, nil, {0.8, height, 0.8})})
    end
    -- The ball stands as high as a lens of its size needs to gather the light of the sun near the floor.
    local center = Shadows.glassCenter
    local radius = Shadows.glassRadius
    self.glass = graphics3d.newMaterial({transmission = 1, ior = 1.5, roughness = 0, refraction = 'sphere', thickness = 2 * radius})
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = radius, widthSegments = 64, heightSegments = 32}))
    self.glassBall = world:add({mesh = ball, materials = {self.glass}, transform = m.compose(center)})
    world:add({mesh = self.boxMesh, materials = {self:material('metal')}, transform = m.compose({center.x, Shadows.standHeight / 2, center.z}, nil, {0.16, Shadows.standHeight, 0.16})})
    local reach = m.vec3(radius, radius, radius)
    self.glassLabel = self:label({text = Shadows.glassLabels.caustics, at = center + m.vec3(0, radius, 0), around = m.box3d(center - reach, center + reach)})

    self.lights = {
        sun = rig.sun,
        spot = world:addLight({type = 'spot', color = {r = 0.6, g = 0.85, b = 1, a = 1}, intensity = 55, range = 12, innerConeAngle = 0.25, outerConeAngle = 0.5, castsShadows = true, position = m.vec3(-1.5, Shadows.spotHeight, 2)}),
        lamp = world:addLight({type = 'point', color = {r = 1, g = 0.62, b = 0.32, a = 1}, intensity = 15, range = 6, castsShadows = true, position = m.vec3(1.6, Shadows.lampHeight, -0.1)}),
    }
    self.lights.sun.shadowCascades = 4
    self.lights.sun.shadowDistance = 30
    self.sunPoint = Shadows.center + m.vec3(1.3, 2.4, 1.1)
    self:moveSun(self.sunPoint)
    self:aimSpot()
    self.crates = {}
    self.method = 'map'
    self.glassLook = 'caustics'
    self:showGlass()

    local box = m.box3d({-5, 0, -5}, {5, 6, 5})
    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = Shadows.center, color = Test.warm, get = function() return self.sunPoint end, set = function(point) self:moveSun(point) end})
    self:addHandle({id = 'spot', text = 'Spot', box = box, color = Test.accent, get = function() return self.lights.spot.position end, set = function(point)
        self.lights.spot.position = point
        self:aimSpot()
    end})
    self:addHandle({id = 'lamp', text = 'Lamp', box = box, color = '#FFFF9E52', get = function() return self.lights.lamp.position end, set = function(point) self.lights.lamp.position = point end})

    local toggles = {}
    for _, key in ipairs({'sun', 'spot', 'lamp'}) do
        toggles[#toggles + 1] = ui.toggle{id = key, text = key:sub(1, 1):upper() .. key:sub(2), checked = true, onChange = function(event) self.lights[key].visible = event.checked end}
    end
    self:frame({
        hint = 'Shadow maps soften their edges and take the light through glass, volumes cut every shadow to the pixel, and planar shadows fall on the plinth alone.',
        act = 'Put a crate on the plinth',
        controls = {
            ui.row{gap = 12, wrap = true, children = toggles},
            ui.formField{label = 'Shadow method', ui.stepper{id = 'shadowMethod', items = Shadows.methods, selected = 'map', onChange = function(event) self:setMethod(event.selected) end}},
            ui.formField{label = 'Glass ball', ui.stepper{id = 'glass', items = Shadows.glasses, selected = 'caustics', onChange = function(event)
                self.glassLook = event.selected
                self:showGlass()
            end}},
            ui.formField{label = 'Cascades', ui.stepper{id = 'cascades', items = Shadows.cascades, selected = '4', onChange = function(event) self.lights.sun.shadowCascades = tonumber(event.selected) end}},
            ui.formField{label = 'Cascade split', ui.slider{id = 'cascadeSplit', min = 0, max = 1, step = 0.05, value = 0.75, showValue = true, decimals = 2, onChange = function(event) self.lights.sun.shadowCascadeSplit = event.value end}},
            ui.formField{label = 'Cascade blend', ui.slider{id = 'cascadeBlend', min = 0, max = 1, step = 0.05, value = 0.1, showValue = true, decimals = 2, onChange = function(event) self.lights.sun.shadowCascadeBlend = event.value end}},
            ui.toggle{id = 'plinthShadows', text = 'Shadows fall on the plinth', checked = true, onChange = function(event) self.plinth.receivesShadows = event.checked end},
            ui.formField{label = 'Shadow distance', ui.slider{id = 'shadowDistance', min = 5, max = 80, step = 1, value = 30, showValue = true, decimals = 0, onChange = function(event) self.lights.sun.shadowDistance = event.value end}},
        },
    })
end

-- Every light casts its shadows the way the person picks, and planar shadows fall on the top of the plinth, the plane that a light takes by default.
function Shadows:setMethod(method)
    self.method = method
    for _, light in pairs(self.lights) do
        light.shadowMethod = method
    end
    self:showGlass()
end

-- Only shadow maps carry the light that glass lets through, and the portable tier tints it without focusing it.
function Shadows:showGlass()
    local look = self.method == 'map' and self.glassLook or 'none'
    if look == 'caustics' and graphics3d.tier() ~= 'modern' then
        look = 'tint'
    end
    self.glass.caustics = look == 'caustics'
    self.glassBall.castsShadows = look ~= 'none'
    Stage3D.setLabel(self.glassLabel, Shadows.glassLabels[look])
end

-- The sun shines from its handle toward the middle of the scene.
function Shadows:moveSun(point)
    self.sunPoint = point
    self.lights.sun.direction = (Shadows.center - point):normalized()
end

-- The spot always points at the middle of the scene from where it hangs.
function Shadows:aimSpot()
    self.lights.spot.direction = (Shadows.center - self.lights.spot.position):normalized()
end

-- A tap or the action button puts a crate where it meets the top of the plinth, and once the plinth holds every crate, the oldest one moves there instead.
function Shadows:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    local reach = Stage3D.plinthRoom + Shadows.crateSize / 2
    local box = Shadows.bounds
    if not hit or hit.point.x < box.min.x - reach or hit.point.x > box.max.x + reach or hit.point.z < box.min.z - reach or hit.point.z > box.max.z + reach then
        return
    end
    local size = Shadows.crateSize
    local transform = m.compose({hit.point.x, size / 2, hit.point.z}, m.fromAxisAngle(m.up(), #self.crates * 0.7), {size, size, size})
    if #self.crates < Shadows.crateCount then
        self.crates[#self.crates + 1] = self:renderWorld():add({mesh = self.boxMesh, materials = {self:material('wood')}, transform = transform})
        return
    end
    local oldest = table.remove(self.crates, 1)
    self:renderWorld():teleport(oldest, transform)
    self.crates[#self.crates + 1] = oldest
end

-- The card follows the method, the cascades, the reach, the lights and the glass on screen, written again only when a value it shows changes.
function Shadows:showCode()
    local lights = self.lights
    local lines = {}
    if lights.sun.visible then
        local sun = lights.sun.direction
        lines[#lines + 1] = string.format("sun.shadowMethod = '%s'", self.method)
        if self.method == 'map' then
            lines[#lines + 1] = string.format('sun.shadowCascades = %d', lights.sun.shadowCascades)
            lines[#lines + 1] = string.format('sun.shadowCascadeSplit, sun.shadowCascadeBlend = %.2f, %.2f', lights.sun.shadowCascadeSplit, lights.sun.shadowCascadeBlend)
        end
        if self.method ~= 'planar' then
            lines[#lines + 1] = string.format('sun.shadowDistance = %d', math.floor(lights.sun.shadowDistance + 0.5))
        end
        lines[#lines + 1] = string.format('sun.direction = m.vec3(%.2f, %.2f, %.2f)', sun.x, sun.y, sun.z)
    end
    for _, key in ipairs({'spot', 'lamp'}) do
        local light = lights[key]
        if light.visible then
            local at = light.position
            lines[#lines + 1] = string.format("%s.shadowMethod, %s.position = '%s', m.vec3(%.2f, %.2f, %.2f)", key, key, self.method, at.x, at.y, at.z)
        end
    end
    if self.method == 'volume' then
        lines[#lines + 1] = 'graphics3d.newMesh(ball, {shadowVolume = true})'
    end
    lines[#lines + 1] = self.glassBall.castsShadows and string.format('glass.caustics = %s', self.glass.caustics) or 'glassBall.castsShadows = false'
    if not self.plinth.receivesShadows then
        lines[#lines + 1] = 'plinth.receivesShadows = false'
    end
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Shadows:update(dt)
    Shadows.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Shadow tiles %d, crates %d, draw calls %d', rendering.shadowTiles3D or 0, #self.crates, rendering.drawCalls or 0))
end

return Shadows
