-- Global illumination of the screen: a white room with two colored walls and a box, lit by a spot light on its floor, shown without the global illumination of the screen on the left of a line that the person drags and with it on the right. The person drags the spot along the ceiling, the patch it lights across the floor and the box, paints the walls in other colors, sets how far the rays travel and how bright the spot shines, and a tap points the spot at where it lands, so the walls, the floor and the box take the colored light that the lit surfaces bounce onto them on the modern tier, and keep the light of the sky alone on the portable tier. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')
local WipeStage = require('categories.graphics-3d.wipe-stage')
local shapes = require('categories.graphics-3d.shapes')

local ScreenGlobalIllumination = haylen.class('ScreenGlobalIllumination', WipeStage)

ScreenGlobalIllumination.yaw = 0
ScreenGlobalIllumination.pitch = math.rad(20)

-- The colors of the left and the right walls for each choice of the walls.
ScreenGlobalIllumination.wallItems = {{id = 'redGreen', text = 'Red and green'}, {id = 'blueYellow', text = 'Blue and yellow'}, {id = 'white', text = 'White'}}
ScreenGlobalIllumination.wallColors = {
    redGreen = {{r = 0.85, g = 0.15, b = 0.12, a = 1}, {r = 0.15, g = 0.7, b = 0.25, a = 1}},
    blueYellow = {{r = 0.15, g = 0.3, b = 0.9, a = 1}, {r = 0.95, g = 0.8, b = 0.15, a = 1}},
    white = {{r = 0.85, g = 0.85, b = 0.82, a = 1}, {r = 0.85, g = 0.85, b = 0.82, a = 1}},
}

-- The height of the spot under the open top of the room, the part of the room that the spot and its patch stay in, the part of the floor that the box stays on, and the size of the box.
ScreenGlobalIllumination.spotHeight = 3.6
ScreenGlobalIllumination.inside = m.box3d({-1.7, 0, -1.7}, {1.7, 4, 1.9})
ScreenGlobalIllumination.boxFloor = m.box3d({-1.4, 0, -1.4}, {1.4, 4, 1.9})
ScreenGlobalIllumination.boxSize = 0.8

ScreenGlobalIllumination.code = [[
local bounce = graphics3d.newScreenGlobalIllumination({distance = 2})
graphics3d.addEffect('roomBounce', bounce, {owner = self})
camera.effects = {'roomBounce'}
print(bounce:support().state, graphics3d.tier())]]

function ScreenGlobalIllumination:enter()
    self:look({bounds = m.box3d({-2, 0, -2}, {2, 3.6, 2}), yaw = ScreenGlobalIllumination.yaw, pitch = ScreenGlobalIllumination.pitch})
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local white = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.85, b = 0.82, a = 1}, roughness = 0.9})
    self.leftWall = graphics3d.newMaterial({roughness = 0.9})
    self.rightWall = graphics3d.newMaterial({roughness = 0.9})
    local wall = shapes.floor(4)
    world:add({mesh = wall, materials = {white}})
    world:add({mesh = wall, materials = {white}, transform = m.compose({0, 2, -2}, m.fromAxisAngle(m.right(), math.pi / 2))})
    world:add({mesh = wall, materials = {self.leftWall}, transform = m.compose({-2, 2, 0}, m.fromAxisAngle(m.forward(), math.pi / 2))})
    world:add({mesh = wall, materials = {self.rightWall}, transform = m.compose({2, 2, 0}, m.fromAxisAngle(m.forward(), -math.pi / 2))})
    self.boxPoint = m.vec3(0.4, ScreenGlobalIllumination.boxSize / 2, -0.6)
    self.box = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1) * ScreenGlobalIllumination.boxSize, radius = 0.04, segments = 3})), materials = {white}, transform = m.compose(self.boxPoint, m.fromAxisAngle(m.up(), 0.4))})
    self:paintWalls('redGreen')

    -- The spot lights the room almost alone, with a faint sky and no sun.
    pane.sun.visible = false
    pane.sky.intensity = 0.08
    self.spot = world:addLight({type = 'spot', intensity = 120, position = m.vec3(0, ScreenGlobalIllumination.spotHeight, 0.6), range = 8, outerConeAngle = 0.7, innerConeAngle = 0.4, castsShadows = true})
    self.target = m.vec3(-0.7, 0, -0.4)
    self:aimSpot()
    self.bounce = graphics3d.newScreenGlobalIllumination({distance = 2})
    graphics3d.addEffect('roomBounce', self.bounce, {owner = self})
    self:eye().effects = {'roomBounce'}
    self:setLabels('Without bounced light', 'With bounced light')

    local inside = ScreenGlobalIllumination.inside
    self:addHandle({id = 'spot', text = 'Spot', color = Test.warm, box = inside, get = function() return self.spot.position end, set = function(point) self:moveSpot(point) end})
    self:addHandle({id = 'target', text = 'Patch', color = Test.accent, box = inside, get = function() return self.target end, set = function(point) self:pointAt(point) end})
    self:addHandle({id = 'box', text = 'Box', color = Test.green, box = ScreenGlobalIllumination.boxFloor, get = function() return self.boxPoint end, set = function(point) self:moveBox(point) end})
    self:frame({
        hint = 'With bounced light the floor near a colored wall and the side of the box that faces it take the color of that wall, and the shadowed corners lighten with the light of the lit floor, while without it they keep the faint light of the sky. Move the patch toward a colored wall to flood the room with its color. On the portable tier the global illumination falls back to the light of the sky, which the status says.',
        act = 'Point the spot at a point of the floor',
        controls = {
            ui.formField{label = 'Walls', ui.stepper{id = 'walls', items = ScreenGlobalIllumination.wallItems, selected = 'redGreen', wrap = true, onChange = function(event) self:paintWalls(event.value) end}},
            ui.formField{label = 'Ray distance in meters', ui.slider{id = 'distance', min = 0.25, max = 6, step = 0.25, value = 2, showValue = true, onChange = function(event) self.bounce.distance = event.value end}},
            ui.formField{label = 'Spot brightness in candela', ui.slider{id = 'intensity', min = 0, max = 300, step = 10, value = 120, showValue = true, decimals = 0, onChange = function(event) self.spot.intensity = event.value end}},
        },
    })
end

function ScreenGlobalIllumination:paintWalls(id)
    local colors = ScreenGlobalIllumination.wallColors[id]
    self.leftWall.baseColor = colors[1]
    self.rightWall.baseColor = colors[2]
end

-- The spot hangs at its height and turns toward the patch it lights.
function ScreenGlobalIllumination:moveSpot(point)
    self.spot.position = m.vec3(point.x, ScreenGlobalIllumination.spotHeight, point.z)
    self:aimSpot()
end

function ScreenGlobalIllumination:pointAt(point)
    self.target = m.vec3(point.x, 0, point.z)
    self:aimSpot()
end

function ScreenGlobalIllumination:aimSpot()
    self.spot.direction = (self.target - self.spot.position):normalized()
end

function ScreenGlobalIllumination:moveBox(point)
    self.boxPoint = m.vec3(point.x, ScreenGlobalIllumination.boxSize / 2, point.z)
    self.box.transform = m.compose(self.boxPoint, m.fromAxisAngle(m.up(), 0.4))
end

-- A tap or the action button points the spot at the point of the floor that it meets.
function ScreenGlobalIllumination:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        local inside = ScreenGlobalIllumination.inside
        self:pointAt(m.vec3(m.clamp(hit.point.x, inside.min.x, inside.max.x), 0, m.clamp(hit.point.z, inside.min.z, inside.max.z)))
    end
end

-- The card follows the options on screen, written again only when a value it shows changes.
function ScreenGlobalIllumination:showCode()
    local at, target = self.spot.position, self.target
    local lines = {
        string.format('spot.position = m.vec3(%.2f, %.2f, %.2f)', at.x, at.y, at.z),
        string.format('spot.direction = (m.vec3(%.2f, 0, %.2f) - spot.position):normalized()', target.x, target.z),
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
