-- Contact shadows: blocks, a ball and thin posts standing on a floor under a low sun, shown without contact shadows on the left of a line that the person drags and with them on the right. The person drags the sun across the sky and the ball across the floor, sets the length and the thickness of the rays, turns the shadow maps of the sun on and off, and a tap rolls the ball to where it lands, so each object sits on the floor with a short shadow on the side away from the sun that the shadow maps alone draw thin or not at all. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')
local WipeStage = require('categories.graphics-3d.wipe-stage')
local shapes = require('categories.graphics-3d.shapes')

local ContactShadows = haylen.class('ContactShadows', WipeStage)

ContactShadows.yaw = math.rad(-35)
ContactShadows.pitch = math.rad(30)

-- The point the sun turns around, the radius of the ball and the part of the floor the ball stays on.
ContactShadows.center = m.vec3(0, 0.3, 0.2)
ContactShadows.ballRadius = 0.3
ContactShadows.floor = m.box({-2.5, 0, -2}, {2.5, 0, 2.5})

ContactShadows.code = [[
sun.contactShadows = true
local contact = graphics3d.newContactShadows({length = 0.25, thickness = 0.1})
graphics3d.addEffect('groundContact', contact, {owner = self})
camera.effects = {'groundContact'}
sun.castsShadows = true]]

function ContactShadows:enter()
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local ground = graphics3d.newMaterial({baseColor = {r = 0.72, g = 0.7, b = 0.64, a = 1}, roughness = 0.9})
    local clay = graphics3d.newMaterial({baseColor = {r = 0.8, g = 0.48, b = 0.32, a = 1}, roughness = 0.8})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.52, g = 0.6, b = 0.7, a = 1}, roughness = 0.6})
    world:add({mesh = shapes.floor(10), materials = {ground}})
    local block = shapes.box(0.5)
    for index = 0, 2 do
        world:add({mesh = block, materials = {clay}, transform = m.compose({-1.4 + index * 1.1, 0.25, -0.6 + index * 0.4}, m.fromAxisAngle(m.up(), index * 0.5))})
    end
    local post = shapes.box(0.12)
    for index = 0, 3 do
        world:add({mesh = post, materials = {stone}, transform = m.compose({-1.2 + index * 0.55, 0.6, 1.2}, nil, {1, 10, 1})})
    end
    self.ballPoint = m.vec3(0.9, ContactShadows.ballRadius, 0.9)
    self.ball = world:add({mesh = shapes.sphere(ContactShadows.ballRadius), materials = {stone}, transform = m.compose(self.ballPoint)})

    self.sun = pane.sun
    self.sun.contactShadows = true
    self.sun.direction = m.vec3(-1, -0.35, -0.4)
    self.sunPoint = ContactShadows.center - self.sun.direction:normalized() * 4
    pane.sky.intensity = 0.7
    self.contact = graphics3d.newContactShadows({length = 0.25, thickness = 0.1})
    graphics3d.addEffect('groundContact', self.contact, {owner = self})
    self:eye().effects = {'groundContact'}
    self:setLabels('Without contact shadows', 'With contact shadows')
    self.orbit:frame(m.box({-1.8, 0, -1}, {1.4, 1.2, 1.4}))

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
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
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
