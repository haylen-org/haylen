-- Global illumination of the screen: a white room between a red and a green wall, with a box turned to both of them under a lamp of the ceiling, seen twice side by side, on the left without the global illumination of the screen and on the right with it. The lamp lights no side of the box and none of the ceiling, so on the left they show the gray light of the sky alone, and on the right they take the colored light that the lit walls and the floor bounce onto them on the modern tier. The person drags the lamp along the ceiling, the patch it points at across the floor and the box in both rooms at once, paints the walls in other colors, sets how far the rays travel and how bright the lamp shines, and a tap points the lamp at where it lands. On the portable tier the title of the right room says that it falls back to the light of the sky. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local ScreenGlobalIllumination = haylen.class('ScreenGlobalIllumination', Stage3D)

ScreenGlobalIllumination.panes = 2
ScreenGlobalIllumination.yaw = 0
ScreenGlobalIllumination.pitch = math.rad(8)

-- The colors of the left and the right walls for each choice of the walls, and the white of the rest of the room.
ScreenGlobalIllumination.wallItems = {{id = 'redGreen', text = 'Red and green'}, {id = 'blueYellow', text = 'Blue and yellow'}, {id = 'white', text = 'White'}}
ScreenGlobalIllumination.white = {r = 0.88, g = 0.88, b = 0.86, a = 1}
ScreenGlobalIllumination.wallColors = {
    redGreen = {{r = 0.9, g = 0.16, b = 0.12, a = 1}, {r = 0.14, g = 0.72, b = 0.26, a = 1}},
    blueYellow = {{r = 0.15, g = 0.32, b = 0.92, a = 1}, {r = 0.95, g = 0.78, b = 0.14, a = 1}},
    white = {ScreenGlobalIllumination.white, ScreenGlobalIllumination.white},
}

-- The room, which is open toward the camera, the height of the lamp under its ceiling, the size and the turn of the box, whose edge points at the camera, and the parts of the room that the lamp with its patch and the box stay in.
ScreenGlobalIllumination.room = m.vec3(3.2, 2.4, 2.6)
ScreenGlobalIllumination.lampHeight = 2.32
ScreenGlobalIllumination.boxSize = 0.9
ScreenGlobalIllumination.boxTurn = math.pi / 4
ScreenGlobalIllumination.inside = m.box3d({-1.4, 0, -1.1}, {1.4, 2.4, 1.1})
ScreenGlobalIllumination.boxFloor = m.box3d({-0.9, 0, -0.6}, {0.9, 2.4, 0.6})

-- The light of the lamp in candela, and the light of the sky, which shows the shape of the room without bounced light.
ScreenGlobalIllumination.candela = 45
ScreenGlobalIllumination.skyIntensity = 1.6

ScreenGlobalIllumination.code = [[
local bounce = graphics3d.newScreenGlobalIllumination({distance = 4})
graphics3d.addEffect('roomBounce', bounce, {owner = self})
camera.effects = {'roomBounce'}
print(bounce:support().state, graphics3d.tier())]]

function ScreenGlobalIllumination:enter()
    local room = ScreenGlobalIllumination.room
    self:look({bounds = m.box3d({-room.x / 2, 0, -room.z / 2}, {room.x / 2, room.y, room.z / 2}), yaw = ScreenGlobalIllumination.yaw, pitch = ScreenGlobalIllumination.pitch})
    self.lampPoint = m.vec3(0, ScreenGlobalIllumination.lampHeight, -0.3)
    self.target = m.vec3(0, 0, 0.6)
    self.boxPoint = m.vec3(0, ScreenGlobalIllumination.boxSize / 2, -0.3)
    self.whitePaint = graphics3d.newMaterial({baseColor = ScreenGlobalIllumination.white, roughness = 0.9})
    self.leftPaint = graphics3d.newMaterial({roughness = 0.9})
    self.rightPaint = graphics3d.newMaterial({roughness = 0.9})
    self:paintWalls('redGreen')
    self.rooms = {self:build(1), self:build(2)}
    self:aimLamp()

    self.bounce = graphics3d.newScreenGlobalIllumination({distance = 4})
    graphics3d.addEffect('roomBounce', self.bounce, {owner = self})
    self:eye(1).effects = {}
    self:eye(2).effects = {'roomBounce'}
    self:title(1, 'Without bounced light')
    self:title(2, self.bounce:support().state == 'supported' and 'With bounced light' or 'Bounced light falls back to the light of the sky')

    local inside = ScreenGlobalIllumination.inside
    self:addHandle({id = 'lamp', text = 'Lamp', color = Test.warm, box = inside, get = function() return self.lampPoint end, set = function(point) self:moveLamp(point) end})
    self:addHandle({id = 'target', text = 'Patch', color = Test.accent, box = inside, get = function() return self.target end, set = function(point) self:pointAt(point) end})
    self:addHandle({id = 'box', text = 'Box', color = Test.green, box = ScreenGlobalIllumination.boxFloor, get = function() return self.boxPoint end, set = function(point) self:moveBox(point) end})
    self:frame({
        hint = 'The lamp of the ceiling lights the floor and the walls, and none of its light reaches the sides of the box or the ceiling. On the left they stay in the gray light of the sky. On the right the side of the box that faces the red wall turns red, the side that faces the green wall turns green, and the ceiling and the corners take the light of the floor. Drag the box toward a wall and its color grows, and paint the walls white to see the colors go. On the portable tier the global illumination falls back to the light of the sky, so both rooms look alike.',
        act = 'Point the lamp at a point of the floor',
        controls = {
            ui.formField{label = 'Walls', ui.stepper{id = 'walls', items = ScreenGlobalIllumination.wallItems, selected = 'redGreen', loop = true, onChange = function(event) self:paintWalls(event.selected) end}},
            ui.formField{label = 'Ray distance in meters', ui.slider{id = 'distance', min = 0.25, max = 6, step = 0.25, value = self.bounce.distance, showValue = true, onChange = function(event) self.bounce.distance = event.value end}},
            ui.formField{label = 'Lamp brightness in candela', ui.slider{id = 'intensity', min = 0, max = 120, step = 5, value = ScreenGlobalIllumination.candela, showValue = true, decimals = 0, onChange = function(event) self:setBrightness(event.value) end}},
        },
    })
end

-- Builds the room of a pane, whose walls show only their inner sides, with its box and its lamp, which lights the room with a faint sky and no sun.
function ScreenGlobalIllumination:build(pane)
    local rig = self:rig(pane)
    rig.sun.visible = false
    rig.sky.intensity = ScreenGlobalIllumination.skyIntensity

    local world = self:renderWorld(pane)
    local room = ScreenGlobalIllumination.room
    local level = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(room.x, room.z)}))
    local back = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(room.x, room.y)}))
    local side = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(room.y, room.z)}))
    world:add({mesh = level, materials = {self.whitePaint}})
    world:add({mesh = level, materials = {self.whitePaint}, transform = m.compose({0, room.y, 0}, m.fromAxisAngle(m.right(), math.pi))})
    world:add({mesh = back, materials = {self.whitePaint}, transform = m.compose({0, room.y / 2, -room.z / 2}, m.fromAxisAngle(m.right(), math.pi / 2))})
    world:add({mesh = side, materials = {self.leftPaint}, transform = m.compose({-room.x / 2, room.y / 2, 0}, m.fromAxisAngle(m.forward(), math.pi / 2))})
    world:add({mesh = side, materials = {self.rightPaint}, transform = m.compose({room.x / 2, room.y / 2, 0}, m.fromAxisAngle(m.forward(), -math.pi / 2))})

    local size = m.vec3(1, 1, 1) * ScreenGlobalIllumination.boxSize
    local mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = size, radius = 0.03, segments = 3}))
    local box = world:add({mesh = mesh, materials = {self.whitePaint}, transform = self:boxPlace()})
    local lamp = world:addLight({type = 'spot', intensity = ScreenGlobalIllumination.candela, range = 8, innerConeAngle = 0.9, outerConeAngle = 1.3, castsShadows = true})
    return {box = box, lamp = lamp}
end

function ScreenGlobalIllumination:paintWalls(id)
    local colors = ScreenGlobalIllumination.wallColors[id]
    self.leftPaint.baseColor = colors[1]
    self.rightPaint.baseColor = colors[2]
end

function ScreenGlobalIllumination:setBrightness(candela)
    for _, room in ipairs(self.rooms) do
        room.lamp.intensity = candela
    end
end

-- The lamp hangs at its height and turns toward the patch it points at.
function ScreenGlobalIllumination:moveLamp(point)
    self.lampPoint = m.vec3(point.x, ScreenGlobalIllumination.lampHeight, point.z)
    self:aimLamp()
end

function ScreenGlobalIllumination:pointAt(point)
    self.target = m.vec3(point.x, 0, point.z)
    self:aimLamp()
end

function ScreenGlobalIllumination:aimLamp()
    for _, room in ipairs(self.rooms) do
        room.lamp.position = self.lampPoint
        room.lamp.direction = (self.target - self.lampPoint):normalized()
    end
end

function ScreenGlobalIllumination:moveBox(point)
    self.boxPoint = m.vec3(point.x, ScreenGlobalIllumination.boxSize / 2, point.z)
    for _, room in ipairs(self.rooms) do
        room.box.transform = self:boxPlace()
    end
end

function ScreenGlobalIllumination:boxPlace()
    return m.compose(self.boxPoint, m.fromAxisAngle(m.up(), ScreenGlobalIllumination.boxTurn))
end

-- A tap or the action button points the lamp at the point of the floor that it meets.
function ScreenGlobalIllumination:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.up(), m.vec3(0, 0, 0)))
    if hit then
        local inside = ScreenGlobalIllumination.inside
        self:pointAt(m.vec3(m.clamp(hit.point.x, inside.min.x, inside.max.x), 0, m.clamp(hit.point.z, inside.min.z, inside.max.z)))
    end
end

-- The card follows the options on screen, written again only when a value it shows changes.
function ScreenGlobalIllumination:showCode()
    local at, target = self.lampPoint, self.target
    local lines = {
        string.format('lamp.position = m.vec3(%.2f, %.2f, %.2f)', at.x, at.y, at.z),
        string.format('lamp.direction = (m.vec3(%.2f, 0, %.2f) - lamp.position):normalized()', target.x, target.z),
        string.format('local bounce = graphics3d.newScreenGlobalIllumination({distance = %.2f})', self.bounce.distance),
        "graphics3d.addEffect('roomBounce', bounce, {owner = self})",
        "camera.effects = {'roomBounce'}",
        'print(bounce:support().state, graphics3d.tier())',
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ScreenGlobalIllumination:update(dt)
    ScreenGlobalIllumination.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Distance %.2f m, tier %s, global illumination %s, effects %d, passes %d', self.bounce.distance, graphics3d.tier(), self.bounce:support().state, rendering.effects3D or 0, rendering.passes or 0))
end

return ScreenGlobalIllumination
