-- Lights: rows of spheres of plastic and of gold, from smooth to rough, on the plinth of the stage under the four kinds of light. The person drags the sun across the sky, the lamp across the floor and the spot over the spheres, turns each light on and off, sets the brightness of the lamp and picks the curve of tone mapping, and a tap puts the lamp where it lands. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Lights = haylen.class('Lights', Stage3D)

Lights.curves = {{id = 'agx', text = 'AgX'}, {id = 'aces', text = 'ACES'}, {id = 'reinhard', text = 'Reinhard'}, {id = 'cineon', text = 'Cineon'}, {id = 'neutral', text = 'Neutral'}, {id = 'none', text = 'None'}}

Lights.yaw = math.rad(-30)
Lights.pitch = math.rad(30)

-- The height the lamp moves at, the height of the spot over the floor, the point every light turns around, how far from it the handle of the sun stands, the colors of the two rows and the box of the scene that the camera frames, which holds the lights that the person drags as they start.
Lights.lampHeight = 1.2
Lights.spotHeight = 2.6
Lights.center = m.vec3(0, 0.45, 0)
Lights.sunReach = 2.6
Lights.plastic = '#FFC23A2E'
Lights.gold = '#FFFFC757'
Lights.bounds = m.box3d({-2.9, 0, -1.3}, {2.9, 2.8, 1.6})

Lights.code = [[
local lamp = world:addLight({type = 'point', intensity = 20, range = 6})
lamp.position = m.vec3(2.00, 1.20, 1.00)
sun.direction = m.vec3(-0.30, -0.89, -0.34)
spot.position = m.vec3(0.00, 2.60, 1.20)
camera.post = {toneMapping = 'agx'}]]

function Lights:enter()
    self:look({bounds = Lights.bounds, yaw = Lights.yaw, pitch = Lights.pitch})
    self:ground()
    local world = self:renderWorld()
    local rig = self:rig()
    self.curve = self:eye().post.toneMapping
    local sphere = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.45, widthSegments = 48, heightSegments = 24}))
    -- Each row runs from a smooth surface on the left to a rough one on the right.
    for index = 1, 5 do
        local roughness = (index - 1) / 4 * 0.85 + 0.1
        local plastic = graphics3d.newMaterial({baseColor = m.color(Lights.plastic), roughness = roughness})
        local gold = graphics3d.newMaterial({baseColor = m.color(Lights.gold), metallic = 1, roughness = roughness})
        local x = (index - 3) * 1.1
        world:add({mesh = sphere, materials = {plastic}, transform = m.compose({x, 0.45, 0.7})})
        world:add({mesh = sphere, materials = {gold}, transform = m.compose({x, 0.45, -0.7})})
    end
    self:label({text = 'Smooth', at = m.vec3(-2.2, 0.9, 0.7), around = m.box3d({-2.65, 0, 0.25}, {-1.75, 0.9, 1.15}), side = 'left'})
    self:label({text = 'Rough', at = m.vec3(2.2, 0.9, 0.7), around = m.box3d({1.75, 0, 0.25}, {2.65, 0.9, 1.15}), side = 'right'})
    self:legend({{Lights.plastic, 'Plastic'}, {Lights.gold, 'Gold'}})

    self.lights = {
        sun = rig.sun,
        sky = rig.sky,
        lamp = world:addLight({type = 'point', color = {r = 1, g = 0.62, b = 0.32, a = 1}, intensity = 20, range = 6, position = m.vec3(2, Lights.lampHeight, 1)}),
        spot = world:addLight({type = 'spot', color = {r = 0.6, g = 0.85, b = 1, a = 1}, intensity = 45, range = 10, innerConeAngle = 0.25, outerConeAngle = 0.4, position = m.vec3(0, Lights.spotHeight, 1.2)}),
    }
    self:moveSun(Lights.center - m.vec3(-0.3, -0.89, -0.34):normalized() * Lights.sunReach)
    self:aimSpot()

    local box = m.box3d({-5, 0, -5}, {5, 6, 5})
    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = Lights.center, color = Test.warm, get = function() return self.sunPoint end, set = function(point) self:moveSun(point) end})
    self:addHandle({id = 'lamp', text = 'Lamp', box = box, color = '#FFFF9E52', get = function() return self.lights.lamp.position end, set = function(point) self.lights.lamp.position = point end})
    self:addHandle({id = 'spot', text = 'Spot', box = box, color = Test.accent, get = function() return self.lights.spot.position end, set = function(point) self:moveSpot(point) end})

    local toggles = {}
    for _, key in ipairs({'sun', 'sky', 'lamp', 'spot'}) do
        toggles[#toggles + 1] = ui.toggle{id = key, text = key:sub(1, 1):upper() .. key:sub(2), checked = true, onChange = function(event) self.lights[key].visible = event.checked end}
    end
    self:frame({
        hint = 'The smooth spheres on the left show small sharp highlights and the rough ones on the right wide soft ones. The gold spheres tint their highlights and mirror the sky above and the warm ground below, since a metal only mirrors. Without tone mapping the brightest light clips to flat color.',
        act = 'Put the lamp on the floor',
        controls = {
            ui.row{gap = 12, wrap = true, children = toggles},
            ui.formField{label = 'Lamp brightness', ui.slider{id = 'lampIntensity', min = 0, max = 60, value = 20, showValue = true, onChange = function(event) self.lights.lamp.intensity = event.value end}},
            ui.formField{label = 'Tone mapping', ui.stepper{id = 'curve', items = Lights.curves, selected = 'agx', loop = true, onChange = function(event) self:changeCurve(event.selected) end}},
        },
    })
end

-- The sun shines from its handle toward the middle of the scene.
function Lights:moveSun(point)
    self.sunPoint = point
    self.lights.sun.direction = (Lights.center - point):normalized()
end

function Lights:moveSpot(point)
    self.lights.spot.position = point
    self:aimSpot()
end

-- The spot always points at the middle of the scene from where it hangs.
function Lights:aimSpot()
    self.lights.spot.direction = (Lights.center - self.lights.spot.position):normalized()
end

-- A tap or the action button puts the lamp over the point of the floor that it meets.
function Lights:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self.lights.lamp.position = m.vec3(hit.point.x, Lights.lampHeight, hit.point.z)
    end
end

-- The card follows the lights and the curve on screen, written again only when a value it shows changes.
function Lights:showCode()
    local lamp, sun, spot = self.lights.lamp.position, self.lights.sun.direction, self.lights.spot.position
    local lines = {}
    if self.lights.lamp.visible then
        lines[#lines + 1] = string.format("local lamp = world:addLight({type = 'point', intensity = %d, range = 6})", math.floor(self.lights.lamp.intensity + 0.5))
        lines[#lines + 1] = string.format('lamp.position = m.vec3(%.2f, %.2f, %.2f)', lamp.x, lamp.y, lamp.z)
    end
    if self.lights.sun.visible then
        lines[#lines + 1] = string.format('sun.direction = m.vec3(%.2f, %.2f, %.2f)', sun.x, sun.y, sun.z)
    end
    if self.lights.spot.visible then
        lines[#lines + 1] = string.format('spot.position = m.vec3(%.2f, %.2f, %.2f)', spot.x, spot.y, spot.z)
    end
    lines[#lines + 1] = string.format("sky.visible = %s", tostring(self.lights.sky.visible))
    lines[#lines + 1] = string.format("camera.post = {toneMapping = '%s'}", self.curve)
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

-- Gives the view the curve of the tone mapping and keeps it for the card.
function Lights:changeCurve(curve)
    self.curve = curve
    Stage3D.changePost(self:eye(), {toneMapping = curve})
end

function Lights:update(dt)
    Lights.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Lights %d, cut %d, draw calls %d', rendering.lights3D or 0, rendering.lightsCut3D or 0, rendering.drawCalls or 0))
end

return Lights
