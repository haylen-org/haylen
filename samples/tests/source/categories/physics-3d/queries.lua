-- The queries of a world over a pile of bodies and a sensor: a ray that finds the first body it meets with the point and normal of the hit, a ball cast along a path that stops where it first touches, and a sphere that lists every body it overlaps, with or without sensors.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local SideView = require('categories.physics-3d.side-view')

local Queries = haylen.class('Queries3D', SideView)

Queries.code = [[
local hit = world:raycast(m.ray3d(eye, direction, 20))
if hit then print(hit.body, hit.point, hit.normal, hit.distance) end
local stop = world:castShape(ball, start, motion)
-- A results table that the query fills again allocates nothing.
world:querySphere(m.sphere(center, radius), {sensors = true}, found)]]

Queries.eye = {-9, 6.5, 0}
Queries.castStart = {-8, 7.5, 0}
Queries.castMotion = {16, -6, 0}

function Queries:enter()
    self:frame{
        code = Queries.code,
        hint = 'The ray turns with the slider, the sphere sweeps across the pile and lists what it overlaps, and the ball cast stops at the first body on its path.',
        controls = {
            ui.label{text = 'Angle of the ray in degrees', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'angle', value = -25, min = -70, max = 10, step = 1, showValue = true, decimals = 0, onChange = function(event) self.angle = math.rad(event.value) end},
            ui.label{text = 'Radius of the sphere in meters', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'radius', value = 1.2, min = 0.2, max = 3, step = 0.1, showValue = true, decimals = 1, onChange = function(event) self.radius = event.value end},
            ui.checkbox{id = 'sensors', text = 'The sphere finds sensors', checked = true, onChange = function(event) self.filter.sensors = event.checked end},
        },
        focus = 'angle',
    }
    self.angle = math.rad(-25)
    self.radius = 1.2
    self.filter = {sensors = true}
    self.found = {}
    self.ball = physics3d.newSphere(0.4)
    self.world = physics3d.newWorld({owner = self})
    self.statics = {self.world:addBody({type = 'static', shape = physics3d.newBox({20, 0.2, 4}), position = {0, -0.1, 0}})}
    self.zone = self.world:addBody({type = 'static', sensor = true, shape = physics3d.newBox({3, 2, 2}), position = {6, 1, 0}})
    self.bodies = {}
    for column = 0, 4 do
        for row = 0, 4 - column do
            self.bodies[#self.bodies + 1] = self.world:addBody({shape = physics3d.newBox({0.8, 0.8, 0.8}), position = {-2 + column * 0.85 + row * 0.42, 0.4 + row * 0.82, 0}})
        end
    end
    self.bodies[#self.bodies + 1] = self.world:addBody({shape = physics3d.newSphere(0.5), position = {3, 0.5, 0}})
    self.clock = 0
end

function Queries:fixedUpdate(step)
    self.clock = self.clock + step
    self.world:step(step)
end

function Queries:update(dt)
    Queries.super.update(self, dt)
    local direction = m.vec3(math.cos(self.angle), math.sin(self.angle), 0)
    self.hit = self.world:raycast(m.ray3d(Queries.eye, direction, 20))
    self.cast = self.world:castShape(self.ball, Queries.castStart, Queries.castMotion)
    self.center = m.vec3(math.sin(self.clock * 0.5) * 7, 1.2, 0)
    self.world:querySphere(m.sphere(self.center, self.radius), self.filter, self.found)
    local hitText = self.hit and string.format('The ray hits a body %.2f m away.', self.hit.distance) or 'The ray hits nothing.'
    self:status(string.format('%s The sphere overlaps %d bodies.', hitText, #self.found))
end

function Queries:draw()
    local inside = {}
    for _, body in ipairs(self.found) do
        inside[body] = true
    end
    self:drawBodies(self.statics, 0)
    self:drawBody(self.zone, inside[self.zone] and SideView.colors.hot or SideView.colors.water, 0)
    self:drawBodies(self.bodies, 0, function(body)
        if self.hit and self.hit.body == body then
            return SideView.colors.good
        end
        return inside[body] and SideView.colors.hot or SideView.colors.body
    end)

    local scale = self.scale or SideView.scale
    local eyeX, eyeY = self:project(m.vec3(Queries.eye[1], Queries.eye[2], 0), 0)
    if self.hit then
        local x, y = self:project(self.hit.point, 0)
        graphics2d.drawLine(eyeX, eyeY, x, y, 3, SideView.colors.good, {layer = 4})
        local normal = self.hit.normal
        graphics2d.drawLine(x, y, x + normal.x * scale * 0.8, y - normal.y * scale * 0.8, 3, SideView.colors.bad, {layer = 4})
        graphics2d.drawCircle(x, y, 6, SideView.colors.good, {layer = 4})
    else
        local direction = m.vec3(math.cos(self.angle), math.sin(self.angle), 0)
        local x, y = self:project(m.vec3(Queries.eye[1], Queries.eye[2], 0) + direction * 20, 0)
        graphics2d.drawLine(eyeX, eyeY, x, y, 3, SideView.colors.good, {layer = 4})
    end

    local start = m.vec3(Queries.castStart[1], Queries.castStart[2], 0)
    local motion = m.vec3(Queries.castMotion[1], Queries.castMotion[2], 0)
    local fraction = self.cast and self.cast.fraction or 1
    local startX, startY = self:project(start, 0)
    local stopX, stopY = self:project(start + motion * fraction, 0)
    graphics2d.drawStroke({startX, startY, stopX, stopY}, {width = 2, color = SideView.colors.soft, dashes = {10, 8}, layer = 4})
    graphics2d.drawRing(stopX, stopY, 0.4 * scale, 3, SideView.colors.soft, {layer = 4})

    local centerX, centerY = self:project(self.center, 0)
    graphics2d.drawRing(centerX, centerY, self.radius * scale, 3, SideView.colors.hot, {layer = 4})
end

return Queries
