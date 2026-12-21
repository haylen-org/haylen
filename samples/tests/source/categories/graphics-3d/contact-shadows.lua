-- Contact shadows: blocks, a ball and thin posts standing on the plinth of the stage under a low sun, shown without contact shadows on the left of a line that the person drags and with them on the right. The person drags the sun across the sky and the ball across the floor, sets the length and the thickness of the rays, turns the shadow maps of the sun on and off, and a tap rolls the ball to where it lands, so each object sits on the floor with a short shadow on the side away from the sun that the shadow maps alone draw thin or not at all. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')
local WipeStage = require('categories.graphics-3d.wipe-stage')

local ContactShadows = haylen.class('ContactShadows', WipeStage)

ContactShadows.yaw = math.rad(-35)
ContactShadows.pitch = math.rad(30)

-- The point the sun turns around, how far from it the handle of the sun stands, the radius of the ball, the part of the floor the ball stays on and the box of the scene that the camera frames, which holds the sun as it starts.
ContactShadows.center = m.vec3(0, 0.3, 0.2)
ContactShadows.sunReach = 2.4
ContactShadows.ballRadius = 0.3
ContactShadows.floor = m.box3d({-2.5, 0, -2}, {2.5, 0, 2.5})
ContactShadows.bounds = m.box3d({-1.8, 0, -1}, {2.2, 1.2, 1.5})

ContactShadows.code = [[
sun.contactShadows = true
local contact = graphics3d.newContactShadows({length = 0.25, thickness = 0.1})
graphics3d.addEffect('groundContact', contact, {owner = self})
camera.effects = {'groundContact'}
sun.castsShadows = true]]

function ContactShadows:enter()
    self:look({bounds = ContactShadows.bounds, yaw = ContactShadows.yaw, pitch = ContactShadows.pitch})
    self:ground()
    local world = self:renderWorld()
    local rig = self:rig()
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.5, 0.5, 0.5), radius = 0.02, segments = 3}))
    for index = 0, 2 do
        world:add({mesh = block, materials = {self:material('wood')}, transform = m.compose({-1.4 + index * 1.1, 0.25, -0.6 + index * 0.4}, m.fromAxisAngle(m.up(), index * 0.5))})
    end
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.06, bottomRadius = 0.06, height = 1.2, radialSegments = 24}))
    for index = 0, 3 do
        world:add({mesh = post, materials = {self:material('scenery')}, transform = m.compose({-1.2 + index * 0.55, 0.6, 1.2})})
    end
    self.ballPoint = m.vec3(0.9, ContactShadows.ballRadius, 0.9)
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = ContactShadows.ballRadius, widthSegments = 48, heightSegments = 24}))
    self.ball = world:add({mesh = ball, materials = {self:material('accent')}, transform = m.compose(self.ballPoint)})

    -- A low sun over a dimmer sky, where the shadow maps miss the most and a contact shadow shows clearly.
    self.sun = rig.sun
    self.sun.contactShadows = true
    self.sun.shadowCascades = 2
    self.sun.shadowDistance = 12
    self:moveSun(ContactShadows.center - m.vec3(-1, -0.35, -0.4):normalized() * ContactShadows.sunReach)
    rig.sky.intensity = 1.8
    self.contact = graphics3d.newContactShadows({length = 0.25, thickness = 0.1})
    graphics3d.addEffect('groundContact', self.contact, {owner = self})
    self:eye().effects = {'groundContact'}
    self:setLabels('Without contact shadows', 'With contact shadows')

    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = ContactShadows.center, color = Test.warm, get = function() return self.sunPoint end, set = function(point) self:moveSun(point) end})
    self:addHandle({id = 'ball', text = 'Ball', color = Test.accent, get = function() return self.ballPoint end, set = function(point) self:moveBall(point) end})
    self:frame({
        hint = 'With contact shadows each block, the ball and every post sit on the floor with a short dark shadow where they meet it on the side away from the sun. Bring the sun down low, where the shadow maps miss the most. A longer ray reaches farther from each object, and without shadow maps only the contact shadows ground the objects.',
        act = 'Roll the ball to a point of the floor',
        controls = {
            ui.formField{label = 'Length in meters', ui.slider{id = 'length', min = 0.05, max = 1, step = 0.05, value = 0.25, showValue = true, onChange = function(event) self.contact.length = event.value end}},
            ui.formField{label = 'Thickness in meters', ui.slider{id = 'thickness', min = 0.02, max = 0.5, step = 0.02, value = 0.1, showValue = true, onChange = function(event) self.contact.thickness = event.value end}},
            ui.toggle{id = 'maps', text = 'Shadow maps', checked = true, onChange = function(event) self.sun.castsShadows = event.checked end},
        },
    })
end

-- The sun shines from its handle toward the middle of the scene.
function ContactShadows:moveSun(point)
    self.sunPoint = point
    self.sun.direction = (ContactShadows.center - point):normalized()
end

function ContactShadows:moveBall(point)
    local area, radius = ContactShadows.floor, ContactShadows.ballRadius
    self.ballPoint = m.vec3(m.clamp(point.x, area.min.x, area.max.x), radius, m.clamp(point.z, area.min.z, area.max.z))
    self.ball.transform = m.compose(self.ballPoint)
end

-- A tap or the action button rolls the ball to the point of the floor that it meets.
function ContactShadows:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:moveBall(hit.point)
    end
end

-- The card follows the options on screen, written again only when a value it shows changes.
function ContactShadows:showCode()
    local direction = self.sun.direction
    local lines = {
        string.format('sun.direction = m.vec3(%.2f, %.2f, %.2f)', direction.x, direction.y, direction.z),
        'sun.contactShadows = true',
        string.format('sun.castsShadows = %s', tostring(self.sun.castsShadows)),
        string.format('local contact = graphics3d.newContactShadows({length = %.2f, thickness = %.2f})', self.contact.length, self.contact.thickness),
        "graphics3d.addEffect('groundContact', contact, {owner = self})",
        "camera.effects = {'groundContact'}",
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function ContactShadows:update(dt)
    ContactShadows.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Length %.2f m, thickness %.2f m, shadow maps %s, effects %d, passes %d, tier %s', self.contact.length, self.contact.thickness, self.sun.castsShadows and 'on' or 'off', rendering.effects3D or 0, rendering.passes or 0, graphics3d.tier()))
end

return ContactShadows
