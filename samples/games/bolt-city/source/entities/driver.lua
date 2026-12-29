-- A car of the traffic. It follows the lanes of the map from crossing to crossing, waits at red lights and stops for whatever stands before it.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local config = require('config')
local sound = require('systems.sound')

local Driver = haylen.class('Driver')

-- The meters per second that a driver gains and loses in a second.
Driver.gain = 4
Driver.brake = 11

-- How far before the end of a lane the car stops for a red light.
Driver.line = 1.2

-- The seconds between two looks ahead, after which a driver that waits for somebody honks, and after which one that nobody sees leaves, and the meters before the car that people leave free after the horn.
Driver.look = 0.12
Driver.patience = 5
Driver.stuck = 12
Driver.clear = 2

-- How a driver gives way to a car that stands in the way for `after` seconds, longer than a red light lasts, or for `again` seconds once it gave way on the same lane, and up to `spread` more: it goes `back` meters back at a speed, and passes a car left on the lane on its other side, `aside` meters from its own line for `along` meters, when nobody comes within `sight` meters.
Driver.yield = {after = 13, again = 4, spread = 5, back = 6, speed = 2.2, aside = 3.1, along = 24, sight = 30, slope = 0.6}

-- The up of the city and the axle of a wheel.
Driver.up = m.up()
Driver.axle = m.vec3(1, 0, 0)

-- The points into which the turn over a crossing is cut to measure it.
Driver.cuts = 8

function Driver:init(city, kind, color, siren)
    self.city = city
    self.values = config.cars[kind]
    self.siren = siren
    self.node = assets.load(self.values.model):instantiate(city.tree, {name = 'driver', visible = false})
    self.wheels = {}
    for index = 1, 4 do
        self.wheels[index] = self.node:children()[1]:find('wheel' .. index)
    end
    self:paint(kind, color)
    local width, height, length = table.unpack(self.values.size)
    self.shape = physics3d.newCompound({{shape = physics3d.newBox({width, height, length}), position = {0, self.values.lift, 0}}})
    self.length = length
    self.width = width
    self.alive = false
end

-- Paints the body of the car in a color.
function Driver:paint(kind, color)
    local model = assets.load(self.values.model)
    local materials = model:meshMaterials(1)
    materials[model:findMaterialSlot(1, 'body')] = graphics3d.newMaterial({baseColor = color, roughness = 0.3})
    local name = kind:sub(1, 1):upper() .. kind:sub(2)
    graphics3d.setMesh(self.node:find(name):component('mesh3d'), model.meshes[1], materials)
end

-- Starts to drive on a lane at a share of its length.
function Driver:appear(lane, share)
    self.alive = true
    self.turning = nil
    self.speed = config.traffic.speed * 0.6
    self.limit = config.traffic.speed
    self.spin = 0
    self.think = math.random() * Driver.look
    self.waited = 0
    self.yields = false
    self.back = 0
    self.passing = 0
    self.aside = 0
    self.lean = 0
    self.placed = false
    self:enter(lane)
    self.done = self.reach * share
    self:follow()
    self.node.visible = true
    self.body = self.city.physics:addBody({type = 'kinematic', shape = self.shape, position = self.position, rotation = self.rotation, category = 'cars', mask = {'player', 'props', 'cars', 'bolts'}, friction = 0.4})
    if self.siren then
        self.voice = sound.loop('loops/siren.ogg', {bus = 'sfx', volume = 0.5, position = self.position, reach = 9})
    end
end

function Driver:vanish()
    if not self.alive then
        return
    end
    self.alive = false
    self.node.visible = false
    self.body:destroy()
    if self.voice then
        sound.stop(self.voice)
        self.voice = nil
    end
end

-- Takes a lane and picks the one after its crossing.
function Driver:enter(lane)
    self.lane = lane
    self.from = m.vec3(lane.from[1], 0, lane.from[2])
    self.to = m.vec3(lane.to[1], 0, lane.to[2])
    self.reach = self.from:distance(self.to)
    self.way = (self.to - self.from) / self.reach
    self.axis = lane.from[2] == lane.to[2] and 'x' or 'z'
    self.done = 0
    self.patience = Driver.yield.after + math.random() * Driver.yield.spread
    self.after = self.city.traffic.lanes[lane.next[math.random(#lane.next)]]
end

-- Starts the turn over the crossing, a curve from the end of this lane to the start of the next one.
function Driver:cross()
    local start, finish = self.to, m.vec3(self.after.from[1], 0, self.after.from[2])
    local corner = self.axis == 'x' and m.vec3(finish.x, 0, start.z) or m.vec3(start.x, 0, finish.z)
    local same = self.axis == 'x' and self.after.from[2] == self.after.to[2] or self.axis == 'z' and self.after.from[1] == self.after.to[1]
    if same then
        corner = start:lerp(finish, 0.5)
    end
    self.turning = {start = start, corner = corner, finish = finish, straight = same, reach = 0}
    local last = start
    for cut = 1, Driver.cuts do
        local point = Driver.bend(self.turning, cut / Driver.cuts)
        self.turning.reach = self.turning.reach + last:distance(point)
        last = point
    end
    self.done = 0
end

function Driver.bend(turn, share)
    local first = turn.start:lerp(turn.corner, share)
    return first:lerp(turn.corner:lerp(turn.finish, share), share)
end

-- Places the car on its lane or on the curve over the crossing, and to the left of it while it passes another car.
function Driver:follow()
    local way
    if self.turning then
        local share = m.saturate(self.done / self.turning.reach)
        self.position = Driver.bend(self.turning, share)
        way = Driver.bend(self.turning, math.min(share + 0.04, 1.04)) - Driver.bend(self.turning, share - 0.04)
    else
        self.position = self.from + self.way * self.done
        way = self.way
    end
    self.forward = self.turning and way:normalized() or way
    if self.aside == 0 and self.lean == 0 then
        if self.turning or self.heading ~= way then
            self.rotation = m.lookRotation(self.forward, Driver.up)
        end
        self.heading = way
        return
    end
    local left = self:left()
    self.position = self.position + left * self.aside
    self.rotation = m.lookRotation(self.forward + left * self.lean, Driver.up)
    self.heading = nil
end

function Driver:left()
    return m.vec3(self.forward.z, 0, -self.forward.x)
end

-- The speed at which the driver may go on, by the lights, the turn and what stands ahead.
function Driver:allowed()
    local values = config.traffic
    local limit = self.turning and not self.turning.straight and values.turnSpeed or values.speed
    if self.siren then
        limit = limit * 1.45
    end
    if not self.turning then
        local left = self.reach - self.done - self.length / 2 - Driver.line
        if not self.siren and not self.city.signals:isOpen(self.axis) and left > -1 then
            limit = math.min(limit, Driver.speedToStop(left))
        end
    end
    local room, blocker = self.city.traffic:roomAhead(self)
    self.room = room
    self.ahead = blocker
    self.blocked = room < 1.5
    self.blocker = self.blocked and blocker or nil
    return math.min(limit, Driver.speedToStop(room - 1.2))
end

-- The speed from which the brakes still stop the car within a distance.
function Driver.speedToStop(distance)
    return math.sqrt(math.max(0, distance) * 2 * Driver.brake * 0.55)
end

function Driver:update(dt)
    self.think = self.think - dt
    if self.think <= 0 then
        self.think = Driver.look
        self.limit = self:allowed()
        if self.yields then
            self:makeRoom()
        end
    end
    local change = self.limit > self.speed and Driver.gain or Driver.brake
    self.speed = m.moveToward(self.speed, self.limit, change * dt)
    self.done = math.max(0, self.done + self.speed * dt)
    self:pass(dt)
    if self.turning then
        if self.done >= self.turning.reach then
            local over = self.done - self.turning.reach
            self.turning = nil
            self:enter(self.after)
            self.done = over
        end
    elseif self.done >= self.reach then
        self:cross()
    end
    self:complain(dt)
    if self.speed ~= 0 or not self.placed then
        self:follow()
        self:place(dt)
        self.placed = true
    end
end

-- Honks at who stands in the way for long, and gives way in the end. Somebody on foot steps aside after the horn, so a person who stops to look around on the street holds no queue up.
function Driver:complain(dt)
    if math.abs(self.speed) > 0.3 or not self.blocked and not self.yields then
        self.waited = 0
        return
    end
    local before = self.waited
    self.waited = before + dt
    if self.blocked and math.floor(before / Driver.patience) ~= math.floor(self.waited / Driver.patience) then
        sound.play('horn', self.position)
    end
    if self.blocker == 'person' then
        if self.waited > Driver.patience then
            self.city.people:makeWay(self.position, self.forward, self.width, self.length, Driver.clear, false)
        end
    elseif self.blocker and not self.yields and self.waited > self.patience then
        self:giveWay()
    end
end

-- Starts to go back from a car that does not move.
function Driver:giveWay()
    local yield = Driver.yield
    self.waited = 0
    self.patience = yield.again + math.random() * yield.spread
    self.yields = true
    self.back = yield.back
    self.think = 0
end

-- Goes back while there is room to make, and then drives on, around a car that a person left on the lane once nobody comes beside it. A driver whose way back is closed, such as by a queue that reaches the crossing, waits once more and takes the room that it has.
function Driver:makeRoom()
    local yield, traffic = Driver.yield, self.city.traffic
    local parked = self.ahead == 'parked' and not self.turning
    if self.back > 0 and self.room < yield.back + 1.2 and self.waited < self.patience then
        self.limit = traffic:roomBehind(self) > 1 and -yield.speed or 0
    elseif parked and not traffic:isClearBeside(self) then
        self.limit = 0
    else
        self.yields = false
        self.passing = parked and yield.along or 0
    end
end

-- Counts the meters of the way back and of the way around, and moves the car to the side as it drives on.
function Driver:pass(dt)
    local yield = Driver.yield
    if self.yields then
        self.back = self.done > 0 and math.max(0, self.back + math.min(0, self.speed * dt)) or 0
        return
    end
    local moved = math.max(0, self.speed) * dt
    self.passing = math.max(0, self.passing - moved)
    local before = self.aside
    self.aside = m.moveToward(before, self.passing > 0 and yield.aside or 0, moved * yield.slope)
    local lean = moved > 0 and (self.aside - before) / moved or 0
    self.lean = m.moveToward(self.lean, lean, moved * 0.4)
end

function Driver:place(dt)
    self.node.position = self.position
    self.node.rotation = self.rotation
    self.spin = (self.spin + self.speed / self.wheels[1].position.y * dt) % (2 * math.pi)
    local turn = m.fromAxisAngle(Driver.axle, -self.spin)
    for _, wheel in ipairs(self.wheels) do
        wheel.rotation = turn
    end
    if self.voice then
        self.voice.position = self.position
    end
end

function Driver:step(step)
    if self.rests and self.stepped == self.position then
        return
    end
    self.rests = self.stepped == self.position
    self.stepped = self.position
    self.body:moveTo(self.position, self.rotation, step)
end

return Driver
