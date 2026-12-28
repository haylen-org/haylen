-- The rowing boat with an engine at its stern: it floats on the waves, takes the player to the islets and carries barrels in its hold.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Barrel = require('entities.barrel')
local Shape = require('world.shape')
local config = require('config')
local sound = require('systems.sound')

local Boat = haylen.class('Boat')

-- The hull as boxes in the space of the boat, whose bow points along negative z: a heavy floor low in the water and light sides that keep it upright.
Boat.parts = {
    {size = {1.3, 0.3, 3.2}, position = {0, -0.24, 0}, density = 850},
    {size = {0.16, 0.5, 3}, position = {-0.72, 0.12, 0}, density = 200},
    {size = {0.16, 0.5, 3}, position = {0.72, 0.12, 0}, density = 200},
    {size = {1.1, 0.5, 0.2}, position = {0, 0.12, -1.6}, density = 200},
    {size = {1.3, 0.5, 0.14}, position = {0, 0.12, 1.6}, density = 200},
}

-- The room between the sides, which the sea never fills: boxes from the stern to the bow that narrow with the hull, so none reaches out of it.
Boat.hold = {
    {position = {0, 0.2, 0.75}, size = {1.14, 0.7, 1.5}},
    {position = {0, 0.2, -0.3}, size = {0.96, 0.7, 0.6}},
    {position = {0, 0.2, -0.85}, size = {0.56, 0.7, 0.5}},
    {position = {0, 0.2, -1.25}, size = {0.28, 0.7, 0.3}},
}

-- The ends of the hull, the depth of water that they need under them and how hard the shallows push the boat back for each meter that is missing, for each kilogram of it.
Boat.ends = {bow = m.vec3(0, 0, -1.7), stern = m.vec3(0, 0, 1.7)}
Boat.draft = 0.7
Boat.shoal = 22

Boat.bench = m.vec3(0, 0.24, 1.22)
Boat.lantern = m.vec3(0, 1.06, -1.95)

-- Where barrels lie in the hold, across the boat, one behind the other.
Boat.berths = {m.vec3(0, 0.22, 0.42), m.vec3(0, 0.22, -0.34), m.vec3(0, 0.22, -1.08)}

function Boat:init(cove)
    self.cove = cove
    local parts = {}
    for index, part in ipairs(Boat.parts) do
        parts[index] = {shape = physics3d.newBox(part.size, {density = part.density}), position = part.position}
    end
    self.body = cove.physics:addBody({shape = physics3d.newCompound(parts), position = {0, 0, 0}, friction = 0.4, angularDamping = 0.4, category = 'boat', sleepEnabled = false})
    local model = assets.load('models/boat.glb')
    self.instance = cove.world:add({mesh = model.meshes[1], materials = cove.props:materials(model)})
    self.lamp = cove.world:addLight({type = 'point', color = '#FFFFB45E', intensity = 0, range = 10})
    self.cargo = {}
    self.speed = 0
end

-- Gives the boat its engine once the sea is there.
function Boat:launch(field)
    self.engine = self.cove.physics:addBoat({body = self.body, water = field, thrustPoint = {0, -0.3, 1.7}, maxThrust = config.boat.thrust, maxRudderAngle = 0.3, forwardDrag = 0.5, sideDrag = 2.4, turnDrag = 3})
    self:restart()
end

function Boat:restart()
    self.cargo = {}
    self:moor()
end

-- Ties the boat up at the dock with what lies in its hold.
function Boat:moor()
    local mooring = config.mooring
    self.body:setTransform(m.vec3(mooring.x, 0, mooring.z), m.fromAxisAngle(m.up(), mooring.turn))
    self.body.linearVelocity = m.vec3(0, 0, 0)
    self.body.angularVelocity = m.vec3(0, 0, 0)
    self:steer(0, 0)
    self:hush()
end

-- Drives the engine and the rudder, from -1 to 1 each. Astern the engine pushes with less than half of its strength.
function Boat:steer(forward, right)
    self.engine.forward = forward < 0 and forward * 0.45 or forward
    self.engine.right = right
end

-- Turns the boat back at the edge of the cove and holds it at the dock while nobody sits in it.
function Boat:step(ridden)
    local position = self.body.position
    local far = math.sqrt(position.x * position.x + position.z * position.z) - config.boat.limit
    if far > 0 then
        local inward = m.vec3(position.x, 0, position.z):normalized() * -1
        self.body:applyForce(inward * (self.body.mass * math.min(far, 6)))
    end
    self:keepAfloat()
    if not ridden then
        local velocity = self.body.linearVelocity
        self.body:applyForce(m.vec3(velocity.x, 0, velocity.z) * -self.body.mass)
    end
end

-- Stops the engine from driving an end of the hull into shallow water and pushes the boat back from there, so it never runs aground.
function Boat:keepAfloat()
    local place, rotation = self.body.position, self.body.rotation
    for name, offset in pairs(Boat.ends) do
        local tip = place + rotation:rotate(offset)
        local missing = self.cove.island:heightAt(tip.x, tip.z) + Boat.draft
        if missing > 0 then
            local island = config.islands[Shape.nearestIsland(tip.x, tip.z)]
            local outward = m.vec3(place.x - island.x, 0, place.z - island.z):normalized()
            self.body:applyForce(outward * (self.body.mass * math.min(missing * Boat.shoal, 9)))
            self.engine.forward = name == 'bow' and math.min(self.engine.forward, 0) or name == 'stern' and math.max(self.engine.forward, 0) or self.engine.forward
        end
    end
end

function Boat:hasRoom()
    return #self.cargo < #Boat.berths
end

function Boat:stow(barrel)
    barrel:take(Barrel.states.stowed)
    self.cargo[#self.cargo + 1] = barrel
    sound.play('thud', self.position, 0.6)
end

-- Takes the last barrel out of the hold and returns it, or `nil` from an empty one.
function Boat:unstow()
    return table.remove(self.cargo)
end

function Boat:transform()
    return m.compose(self.position, self.rotation)
end

-- Where a barrel of the hold lies, which looks up its own berth.
function Boat:berthTransform(barrel)
    for index, stowed in ipairs(self.cargo) do
        if stowed == barrel then
            return self:transform() * m.compose(Boat.berths[index], m.fromAxisAngle(m.forward(), math.pi / 2))
        end
    end
end

-- Where the player sits, looking over the bow.
function Boat:seat()
    local ahead = m.fromAxisAngle(m.up(), math.pi)
    return self.position + self.rotation:rotate(Boat.bench), self.rotation * ahead
end

function Boat:forward()
    local bow = self.rotation:rotate(m.forward())
    return m.vec3(bow.x, 0, bow.z):normalized()
end

function Boat:isNear(point)
    return point:distance(self.position) < config.boat.boarding
end

function Boat:hush()
    if self.wake then
        sound.stop(self.wake)
        self.wake = nil
    end
end

function Boat:update(dt, darkness, ridden)
    self.position, self.rotation = self.body:renderTransform()
    local transform = self:transform()
    self.instance.transform = transform
    self.lamp.position = transform:apply(Boat.lantern)
    self.lamp.intensity = m.lerp(0, 12, darkness)

    local velocity = self.body.linearVelocity
    self.speed = math.sqrt(velocity.x * velocity.x + velocity.z * velocity.z)
    if ridden and not self.wake then
        self.wake = sound.loop('loops/wake.ogg', {volume = 0, position = self.position})
    elseif not ridden then
        self:hush()
    end
    if self.wake then
        self.wake.position = self.position
        self.wake.volume = m.saturate(self.speed / 6) * 0.8
    end
    if self.speed > 1 then
        self.cove.effects:wake(transform:apply(m.vec3(0, -0.05, 1.8)), self.speed, dt)
    end
end

return Boat
