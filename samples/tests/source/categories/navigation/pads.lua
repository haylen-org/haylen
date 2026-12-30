-- A graph of waypoints in 3D: landing pads at different heights, joined by the lanes that a drone may fly, one of them one way. The drone flies the cheapest path to the pad closest to the goal that the person drags or taps, where a step costs its length in meters, height included, times the weight of the pad it enters. The person closes the tall pad and makes the low one busy, so the path takes another way. The code card shows the calls with the values on screen.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Pads = haylen.class('Pads', Stage3D)

Pads.yaw = math.rad(-20)
Pads.pitch = math.rad(18)

-- The places of the pads in meters, whose ids are their places in the list, and the pairs of pads that a lane joins, both ways unless it says otherwise.
Pads.places = {{-7, 1, 2}, {-3, 5, -1}, {-3, 1.5, 3}, {1, 8, -2}, {1, 2, 1.5}, {4, 5.5, -3}, {5, 3, 3}, {8, 6, 0}, {8, 1, -3}}
Pads.lanes = {{1, 2}, {1, 3}, {2, 4}, {2, 5}, {3, 5}, {4, 6}, {4, 8}, {5, 6}, {5, 7}, {7, 8}, {6, 9}, {8, 9, oneWay = true}}
Pads.bounds = {{-8, 0, -4}, {9, 9, 4}}

-- The pad that the person closes, the one that the person makes busy, and the weight of a busy pad.
Pads.tall = 4
Pads.low = 5
Pads.busyWeight = 3

-- The radius of a pad, how far above its pad the drone hovers, how fast it flies in meters per second and how fast its rotors turn in radians per second.
Pads.radius = 0.7
Pads.hover = 0.45
Pads.speed = 3.5
Pads.spin = 24

-- The names of the palette of the stage that paint the pads, the lanes, the path and the drone.
Pads.paints = {open = 'stone', goal = 'good', busy = 'wood', closed = 'bad', lane = 'resting', path = 'accent', drone = 'body'}

function Pads:enter()
    self.closed, self.busy = false, false
    self.target = m.vec3(8, 7, 0)
    self:connectPads()
    self:showWorld()
    self.at = 1
    self.position = self:above(1)
    self.heading, self.angle = 0, 0
    self:plan()

    self:look({bounds = m.box3d(Pads.bounds[1], Pads.bounds[2])})
    self:ground({size = m.vec2(18, 9), center = m.vec2(0.5, 0)})
    self:label({text = 'Tall pad', at = self.graph:position(Pads.tall), size = Pads.radius})
    self:label({text = 'Low pad', at = self.graph:position(Pads.low), size = Pads.radius})
    self:label({text = 'One way down', at = (self.graph:position(8) + self.graph:position(9)) * 0.5, size = 0.4})
    self:legend({{Pads.paints.drone, 'Drone'}, {Pads.paints.path, 'Path'}, {Pads.paints.goal, 'Goal pad'}, {Pads.paints.busy, 'Busy'}, {Pads.paints.closed, 'Closed'}})
    self:addHandle({id = 'goal', text = 'Goal', color = Test.red, plane = 'wall', box = m.box3d(Pads.bounds[1], Pads.bounds[2]), get = function() return self.target end, set = function(point) self:aim(point) end})
    self:frame({
        hint = 'The drone flies to the pad closest to the goal. A climb costs as much as the same way along the ground, a busy pad counts as three times as far, and no path passes a closed pad.',
        act = 'Send the drone to the pad closest to where you point',
        code = self:source(),
        controls = {
            ui.toggle{id = 'closed', text = 'Close the tall pad', checked = false, onChange = function(event) self:setClosed(event.checked) end},
            ui.toggle{id = 'busy', text = 'Make the low pad busy', checked = false, onChange = function(event) self:setBusy(event.checked) end},
        },
    })
end

function Pads:connectPads()
    self.graph = navigation3d.newGraph()
    for id, place in ipairs(Pads.places) do
        self.graph:addPoint(id, place)
    end
    for _, lane in ipairs(Pads.lanes) do
        self.graph:connect(lane[1], lane[2], {bidirectional = not lane.oneWay})
    end
end

-- The point where the drone hovers over a pad.
function Pads:above(id)
    return self.graph:position(id) + m.vec3(0, Pads.hover, 0)
end

-- The pads on their posts, the lanes between them with an arrow on the one that goes one way, the path and the drone.
function Pads:showWorld()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    local box = shapes.box(1)
    local disc = graphics3d.newMesh(primitives.cylinder({topRadius = Pads.radius, bottomRadius = Pads.radius * 0.8, height = 0.2, radialSegments = 48}))
    local post = graphics3d.newMesh(primitives.cylinder({topRadius = 0.09, bottomRadius = 0.09, height = 1, radialSegments = 24}))
    self.discs = {}
    for id in ipairs(Pads.places) do
        local place = self.graph:position(id)
        self.discs[id] = world:add({mesh = disc, materials = {self:material(Pads.paints.open)}, transform = m.compose(place - m.vec3(0, 0.1, 0))})
        local height = place.y - 0.2
        world:add({mesh = post, materials = {self:material('metal')}, transform = m.compose({place.x, height / 2, place.z}, nil, {1, height, 1})})
    end

    local lane = self:material(Pads.paints.lane)
    for _, pair in ipairs(Pads.lanes) do
        local from, to = self:above(pair[1]), self:above(pair[2])
        NavDrawing.stretch(world:add({mesh = box, materials = {lane}, castsShadows = false}), from, to, 0.05)
        if pair.oneWay then
            local arrow = graphics3d.newMesh(primitives.cylinder({topRadius = 0, bottomRadius = 0.2, height = 0.5, radialSegments = 32}))
            world:add({mesh = arrow, materials = {lane}, transform = m.compose((from + to) * 0.5, m.rotationBetween(m.up(), (to - from):normalized())), castsShadows = false})
        end
    end
    self.line = NavDrawing.Line(world, box, self:material(Pads.paints.path, {emissive = 1}), 0.12)
    self.parts = self:buildDrone(world)
end

-- The parts of the drone, each with its place in the drone: a rounded body with a dark camera at its front, two crossed arms and a rotor at each end, whose blades turn.
function Pads:buildDrone(world)
    local primitives = graphics3d.primitives
    local paint, dark = self:material(Pads.paints.drone), self:material('rubber')
    local parts = {}
    local function add(mesh, material, place, turn, spins)
        parts[#parts + 1] = {instance = world:add({mesh = mesh, materials = {material}}), place = place, turn = turn, spins = spins}
    end
    add(graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.42, 0.18, 0.56), radius = 0.08})), paint, m.vec3(0, 0, 0))
    add(graphics3d.newMesh(primitives.sphere({radius = 0.08, widthSegments = 24, heightSegments = 12})), dark, m.vec3(0, -0.04, -0.28))
    local arm = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1.1, 0.06, 0.08), radius = 0.03}))
    local hub = graphics3d.newMesh(primitives.cylinder({topRadius = 0.05, bottomRadius = 0.07, height = 0.14, radialSegments = 24}))
    local blades = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.56, 0.02, 0.06), radius = 0.009}))
    for _, side in ipairs({1, -1}) do
        local turn = m.fromAxisAngle(m.up(), side * m.pi / 4)
        add(arm, dark, m.vec3(0, 0.02, 0), turn)
        for _, ending in ipairs({1, -1}) do
            local tip = turn:rotate({ending * 0.52, 0, 0})
            add(hub, paint, tip + m.vec3(0, 0.06, 0))
            add(blades, dark, tip + m.vec3(0, 0.14, 0), nil, side * ending)
        end
    end
    return parts
end

-- The goal is the open pad closest to where the person points, wherever that is.
function Pads:aim(point)
    self.target = point
    if self.graph:closestPoint(point) ~= self.goal then
        self:plan()
    end
end

-- The path starts at the pad that the drone stands on or heads for, or at the open one closest to it once that pad closed.
function Pads:plan()
    self.goal = self.graph:closestPoint(self.target)
    if not self.graph:enabled(self.at) then
        self.at = self.graph:closestPoint(self.position)
    end
    self.route, self.cost = self.graph:findPath(self.at, self.goal)
    self.leg = 1
    for id, disc in ipairs(self.discs) do
        local look = id == self.goal and 'goal' or not self.graph:enabled(id) and 'closed' or self.graph:weight(id) > 1 and 'busy' or 'open'
        disc.materials = {self:material(Pads.paints[look])}
    end
end

function Pads:setClosed(closed)
    self.closed = closed
    self.graph:setEnabled(Pads.tall, not closed)
    self:plan()
end

function Pads:setBusy(busy)
    self.busy = busy
    self.graph:setWeight(Pads.low, busy and Pads.busyWeight or 1)
    self:plan()
end

-- The pad whose middle the ray passes closest to.
function Pads:act(ray)
    local nearest, distance = nil, math.huge
    for _, id in ipairs(self.graph:points()) do
        local offset = self.graph:position(id) - ray.origin
        local aside = (offset - ray.direction * offset:dot(ray.direction)):length()
        if aside < distance then
            nearest, distance = id, aside
        end
    end
    self:aim(self:above(nearest))
end

-- Flies the drone toward the next pad of its path, turned the way it flies, and turns its rotors.
function Pads:fly(dt)
    local id = self.route[self.leg]
    if id then
        self.at = id
        local offset = self:above(id) - self.position
        local distance, step = offset:length(), Pads.speed * dt
        if offset.x * offset.x + offset.z * offset.z > 1.0e-4 then
            local turn = (math.atan(-offset.x, -offset.z) - self.heading + m.pi) % (2 * m.pi) - m.pi
            self.heading = self.heading + turn * math.min(dt * 6, 1)
        end
        if distance <= step then
            self.position = self:above(id)
            self.leg = self.leg + 1
        else
            self.position = self.position + offset / distance * step
        end
    end

    self.angle = self.angle + Pads.spin * dt
    local place = m.compose(self.position, m.fromAxisAngle(m.up(), self.heading))
    for _, part in ipairs(self.parts) do
        local turn = part.spins and m.fromAxisAngle(m.up(), part.spins * self.angle) or part.turn
        part.instance.transform = place * m.compose(part.place, turn)
    end
end

-- The calls with the goal, the weight and the closed pad on screen.
function Pads:source()
    local lines = {
        'local graph = navigation3d.newGraph()',
        string.format('graph:addPoint(5, {1, 2, 1.5}, %d)', self.busy and Pads.busyWeight or 1),
        'graph:connect(5, 7)',
        'graph:connect(8, 9, {bidirectional = false}) -- One way, from pad 8 down to pad 9.',
        string.format('graph:setEnabled(4, %s)', tostring(not self.closed)),
        string.format('local goal = graph:closestPoint(m.vec3(%.1f, %.1f, %.1f))', self.target.x, self.target.y, self.target.z),
        'local route, cost = graph:findPath(1, goal)',
        'local costs = graph:distances(1) -- The cost of reaching every pad from pad 1.',
    }
    return table.concat(lines, '\n')
end

function Pads:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Pads:update(dt)
    Pads.super.update(self, dt)
    self:fly(dt)
    local points = {self.position}
    for leg = self.leg, #self.route do
        points[#points + 1] = self:above(self.route[leg])
    end
    self.line:show(points)
    self:showCode()

    local farthest, most = self.at, 0
    for id, cost in pairs(self.graph:distances(self.at)) do
        if cost > most then
            farthest, most = id, cost
        end
    end
    local way = #self.route > 1 and string.format('The path %s costs %.1f', table.concat(self.route, ' > '), self.cost) or string.format('The drone is at pad %d', self.goal)
    self:status(string.format('%s. From pad %d, pad %d costs the most to reach, %.1f.', way, self.at, farthest, most))
end

return Pads
