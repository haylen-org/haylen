-- The queries of a world over a pile of crates, a ball and a sensor: a ray that finds the first body it meets with the point and normal of the hit, a ball cast that stops where it first touches, and a sphere that lists every body it overlaps, with or without sensors. The person drags where the ray and the ball start, the point they both aim at and the sphere, changes the sizes of the ball and the sphere, and grabs and throws the crates or throws balls into the pile, and every query answers in the same frame. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')
local Test = require('harness.test')

local Queries = haylen.class('Queries3D', PhysicsView3D)

-- How far the ray reaches and how long the normal of its hit draws, in meters.
Queries.rayLength = 25
Queries.normalLength = 0.8

function Queries:enter()
    self.rayStart = m.vec3(-5.2, 3.2, 0)
    self.castStart = m.vec3(-5.2, 4.6, 1.2)
    self.aim = m.vec3(0, 1, 0)
    self.center = m.vec3(4.6, 1.2, 0)
    self.radius = 1.2
    self.ballRadius = 0.4
    self.found = {}
    self.filter = {sensors = true, results = self.found}
    self.inside = {}
    self.castShape = physics3d.newSphere(self.ballRadius)
    self.direction = m.vec3(1, 0, 0)

    local world = physics3d.world(scene.world(self))
    self.world = world
    self.statics = {world:addBody({type = 'static', shape = physics3d.newBox({12, 0.2, 6}), position = {0, -0.1, 0}})}
    self.zone = world:addBody({type = 'static', sensor = true, shape = physics3d.newBox({2.4, 2, 2}), position = {4.6, 1, 0}})
    self.bodies = {}
    for column = 0, 4 do
        for row = 0, 4 - column do
            self.bodies[#self.bodies + 1] = world:addBody({shape = physics3d.newBox({0.8, 0.8, 0.8}), position = {-2 + column * 0.85 + row * 0.42, 0.4 + row * 0.82, 0}})
        end
    end
    self.bodies[#self.bodies + 1] = world:addBody({shape = physics3d.newSphere(0.5), position = {2.6, 0.5, 0}})
    -- Each body keeps its number in its data, by which the sphere marks what it found, since a query hands back new values of the bodies that compare equal to them.
    self.zone.data = 0
    for index, body in ipairs(self.bodies) do
        body.data = index
    end
    self:showAll(self.statics, {color = 'ground'})
    self:show(self.zone, {color = function(body) return self.inside[body.data] and 'accent' or 'water' end, castsShadows = false})
    self:showAll(self.bodies, {color = function(body) return self:paint(body) end})
    self:reach(world)

    -- The ray, the normal of its hit, the path of the ball cast with the ball where it stops, and the sphere of the query, which the test moves in every frame.
    self.ray = self:showLine(m.vec3(0, 0, 0), m.vec3(1, 0, 0), 'good')
    self.normal = self:showLine(m.vec3(0, 0, 0), m.vec3(1, 0, 0), 'bad')
    self.path = self:showLine(m.vec3(0, 0, 0), m.vec3(1, 0, 0), 'soft')
    local unit = self:meshOf(physics3d.newSphere(1))
    self.stop = self:addMesh(unit, 'soft', {opacity = 0.55})
    self.probe = self:addMesh(unit, 'accent', {opacity = 0.3})
    self:look({yaw = math.rad(-20), bounds = m.box3d({-5.8, 0, -2.6}, {5.9, 5.2, 2.6})})
    self:legend({{'good', 'Ray hit'}, {'soft', 'Ball stop'}, {'accent', 'In the sphere'}})
    self:label({text = 'Sensor', at = m.vec3(4.6, 2, 0), around = m.box3d({3.4, 0, -1}, {5.8, 2, 1})})

    local box = m.box3d({-5.8, 0.2, -2.8}, {5.8, 6, 2.8})
    self:addHandle({id = 'ray', text = 'Ray', plane = 'wall', box = box, color = Test.green, get = function() return self.rayStart end, set = function(point) self.rayStart = point end})
    self:addHandle({id = 'ball', text = 'Ball', plane = 'wall', box = box, color = Test.violet, get = function() return self.castStart end, set = function(point) self.castStart = point end})
    self:addHandle({id = 'aim', text = 'Aim', plane = 'wall', box = box, color = Test.accent, get = function() return self.aim end, set = function(point) self.aim = point end})
    self:addHandle({id = 'sphere', text = 'Sphere', box = box, color = Test.warm, get = function() return self.center end, set = function(point) self.center = point end})
    self:query()
    self:frame({
        code = self:codeText(),
        hint = 'The ray and the ball start at their rings and head for Aim. The ray hits the first body on its line, the ball stops at the first body it would touch, and the sphere lists every body it overlaps. Press a crate and drag it to grab and throw it into a query.',
        controls = {
            ui.formField{label = 'Radius of the ball', ui.slider{id = 'ballRadius', value = self.ballRadius, min = 0.1, max = 1, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:setBallRadius(event.value) end}},
            ui.formField{label = 'Radius of the sphere', ui.slider{id = 'radius', value = self.radius, min = 0.2, max = 3, step = 0.1, showValue = true, decimals = 1, onChange = function(event) self.radius = event.value end}},
            ui.toggle{id = 'sensors', text = 'The sphere finds sensors', checked = true, onChange = function(event) self.filter.sensors = event.checked end},
        },
    })
end

function Queries:setBallRadius(value)
    self.ballRadius = value
    self.castShape = physics3d.newSphere(value)
end

-- The body that the ray hits draws in the color of the ray, the body that stops the ball in the color of the ball, and the bodies inside the sphere in the color of the sphere.
function Queries:paint(body)
    if self.hit and self.hit.body == body then
        return 'good'
    end
    if self.cast and self.cast.body == body then
        return 'soft'
    end
    return self.inside[body.data] and 'accent' or 'body'
end

function Queries:fixedUpdate(step)
    self.world:step(step)
end

-- Runs the three queries from where the rings stand now.
function Queries:query()
    -- A ray whose start sits on its aim has no direction, so it keeps the one it had.
    local toAim = self.aim - self.rayStart
    if toAim:length() > 1.0e-3 then
        self.direction = toAim:normalized()
    end
    self.hit = self.world:raycast(m.ray3d(self.rayStart, self.direction, Queries.rayLength))
    self.motion = self.aim - self.castStart
    self.cast = self.world:castShape(self.castShape, self.castStart, self.motion)
    self.world:querySphere(m.sphere3d(self.center, self.radius), self.filter)
    for key in pairs(self.inside) do
        self.inside[key] = nil
    end
    for _, body in ipairs(self.found) do
        if body.data then
            self.inside[body.data] = true
        end
    end
end

function Queries:update(dt)
    Queries.super.update(self, dt)
    self:query()
    self:placeQueries()
    self:setCode(self:codeText())
    local hitText = self.hit and string.format('Ray hit at %.2f m', self.hit.distance) or 'Ray hits nothing'
    local castText = self.cast and string.format('ball stopped at %.0f %% of its path', self.cast.fraction * 100) or 'ball touches nothing'
    self:status(string.format('%s, %s, sphere holds %d bodies.', hitText, castText, #self.found))
end

-- The ray runs from its start to its hit, or for its whole length, the normal leaves the hit, the path of the cast ends where the ball stops and the sphere of the query takes its radius.
function Queries:placeQueries()
    if self.hit then
        self:placeRod(self.ray, self.rayStart, self.hit.point, PhysicsView3D.lineRadius)
        self:placeRod(self.normal, self.hit.point, self.hit.point + self.hit.normal * Queries.normalLength, PhysicsView3D.lineRadius)
    else
        self:placeRod(self.ray, self.rayStart, self.rayStart + self.direction * Queries.rayLength, PhysicsView3D.lineRadius)
        self.normal.visible = false
    end
    local stop = self.castStart + self.motion * (self.cast and self.cast.fraction or 1)
    self:placeRod(self.path, self.castStart, stop, PhysicsView3D.lineRadius)
    self.stop.transform = m.compose(stop, nil, {self.ballRadius, self.ballRadius, self.ballRadius})
    self.probe.transform = m.compose(self.center, nil, {self.radius, self.radius, self.radius})
end

-- The card shows the three queries with where they start, the sizes on screen and what each one found.
function Queries:codeText()
    local start, aim, center = self.rayStart, self.aim, self.center
    local hitNote = self.hit and string.format('Hits a body %.2f m away.', self.hit.distance) or 'Hits nothing.'
    local castNote = self.cast and string.format('Stops at %.0f %% of the path.', self.cast.fraction * 100) or 'Touches nothing.'
    return table.concat({
        string.format('local start, aim = m.vec3(%.2f, %.2f, %.2f), m.vec3(%.2f, %.2f, %.2f)', start.x, start.y, start.z, aim.x, aim.y, aim.z),
        string.format('local hit = world:raycast(m.ray3d(start, (aim - start):normalized(), 25))  -- %s', hitNote),
        string.format('local stop = world:castShape(physics3d.newSphere(%.2f), from, aim - from)  -- %s', self.ballRadius, castNote),
        string.format('local center = m.vec3(%.2f, %.2f, %.2f)', center.x, center.y, center.z),
        string.format('world:querySphere(m.sphere3d(center, %.1f), {sensors = %s, results = found})  -- Finds %d bodies.', self.radius, tostring(self.filter.sensors), #self.found),
    }, '\n')
end

return Queries
