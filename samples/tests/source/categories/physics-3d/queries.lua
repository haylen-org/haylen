-- The queries of a world over a pile of bodies and a sensor: a ray that finds the first body it meets with the point and normal of the hit, a ball cast along a path that stops where it first touches, and a sphere that lists every body it overlaps, with or without sensors.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Queries = haylen.class('Queries3D', PhysicsView3D)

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
    self.inside = {}
    self:showAll(self.statics)
    self:show(self.zone, {color = function(body) return self.inside[body] and 'hot' or 'water' end})
    self:showAll(self.bodies, {color = function(body) return self:paint(body) end})
    -- The ray, the normal of its hit, the path of the ball cast with the ball where it stops, and the sphere of the query, which the test moves in every frame.
    self.ray = self:showLine(m.vec3(0, 0, 0), m.vec3(1, 0, 0), 'good')
    self.normal = self:showLine(m.vec3(0, 0, 0), m.vec3(1, 0, 0), 'bad')
    self.path = self:showLine(m.vec3(0, 0, 0), m.vec3(1, 0, 0), 'soft')
    local unit = self:meshOf(physics3d.newSphere(1))
    self.stop = self:addMesh(unit, {r = 0.79, g = 0.63, b = 1, a = 0.55})
    self.probe = self:addMesh(unit, {r = 0.95, g = 0.7, b = 0.23, a = 0.3})
    self:look({yaw = math.rad(-20), pitch = math.rad(18)})
end

-- The body that the ray hits draws in the color of the ray, and the bodies inside the sphere in the color of the sphere.
function Queries:paint(body)
    if self.hit and self.hit.body == body then
        return 'good'
    end
    return self.inside[body] and 'hot' or 'body'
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
    self.inside = {}
    for _, body in ipairs(self.found) do
        self.inside[body] = true
    end
    self:placeQueries(direction)
    local hitText = self.hit and string.format('The ray hits a body %.2f m away.', self.hit.distance) or 'The ray hits nothing.'
    self:status(string.format('%s The sphere overlaps %d bodies.', hitText, #self.found))
end

-- The ray runs from its eye to its hit, or for its whole length, the normal leaves the hit, the path of the cast ends where the ball stops and the sphere of the query takes its radius.
function Queries:placeQueries(direction)
    local eye = m.vec3(Queries.eye[1], Queries.eye[2], 0)
    if self.hit then
        self:placeRod(self.ray, eye, self.hit.point, PhysicsView3D.lineRadius)
        self:placeRod(self.normal, self.hit.point, self.hit.point + self.hit.normal * 0.8, PhysicsView3D.lineRadius)
    else
        self:placeRod(self.ray, eye, eye + direction * 20, PhysicsView3D.lineRadius)
        self.normal.visible = false
    end
    local start = m.vec3(Queries.castStart[1], Queries.castStart[2], 0)
    local stop = start + m.vec3(Queries.castMotion[1], Queries.castMotion[2], 0) * (self.cast and self.cast.fraction or 1)
    self:placeRod(self.path, start, stop, PhysicsView3D.lineRadius)
    self.stop.transform = m.compose(stop, nil, {0.4, 0.4, 0.4})
    self.probe.transform = m.compose(self.center, nil, {self.radius, self.radius, self.radius})
end

return Queries
