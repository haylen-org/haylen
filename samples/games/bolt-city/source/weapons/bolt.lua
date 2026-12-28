-- The bolt launcher: quick bolts that hit at once, charged bolts that fly and burst, and the marks that they leave.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Textures = require('world.textures')
local Weapon = require('weapons.weapon')
local sound = require('systems.sound')

local Bolt = haylen.class('Bolt', Weapon)

-- The seconds for which the trace of a quick bolt lasts, which grows thin as it ends.
Bolt.traceTime = 0.16

-- The trace of a quick bolt, one meter long from its start on the muzzle to its end, thin at both: the share of its length and the radius at each point.
Bolt.beam = {m.vec2(0, 0), m.vec2(0.035, 0.12), m.vec2(0.04, 0.3), m.vec2(0.03, 0.8), m.vec2(0, 1)}

-- The color of the light of a shot, and how much more a charged one shines.
Bolt.color = '#7FF6E8'
Bolt.shine = 2.3

-- The most marks that stay on the walls and the ground.
Bolt.marks = 40

function Bolt:init(arsenal)
    self.traces = {}
    self.decals = {}
    self.scorch = Textures.scorch()
    local glow = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1.2, g = 5, b = 4.6, a = 1}})
    self.beam = {mesh = graphics3d.newMesh(graphics3d.primitives.lathe(Bolt.beam, {segments = 12})), materials = {glow}}
    self.orb = {mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.16})), materials = {glow}, shape = physics3d.newSphere(0.16, {density = 2000})}
    Bolt.super.init(self, arsenal, 'bolt')
    self:prepare(self.beam)
    self:prepare(self.orb)
end

function Bolt:restart()
    Bolt.super.restart(self)
    for _, decal in ipairs(self.decals) do
        self.city.world:removeDecal(decal)
    end
    self.decals = {}
end

-- The share of the charge of the next bolt, from 0 to 1.
function Bolt:charge()
    return m.saturate(self.held / self.values.charge)
end

function Bolt:isCharged()
    return self.held >= self.values.charge and self.ammo >= self.values.chargeCost
end

-- Takes the trigger of this frame. A press shoots a quick bolt at once, and one that holds on charges the big one, which leaves with the release.
function Bolt:pull(dt, pressed, down, muzzle, direction)
    local shoots = Bolt.super.pull(self, dt, pressed, down, muzzle, direction)
    if down then
        self.held = self.held + dt
        return shoots
    end
    if self:isCharged() then
        self:launch(muzzle, direction)
        shoots = true
    end
    self.held = 0
    return shoots
end

-- Lets go of a charge, such as while the mechanic falls or sits in a car.
function Bolt:release()
    self.held = 0
end

function Bolt:shoot(muzzle, direction)
    local reach = self.values.range
    local city = self.city
    local hit = city.physics:raycast(m.ray3d(muzzle, direction, reach), {mask = Weapon.targets})
    local finish = hit and hit.point or muzzle + direction * reach
    self:trace(muzzle, finish)
    self.arsenal:light(muzzle, Bolt.color, 1)
    sound.play('shot', muzzle)
    city:noise(muzzle, self.values.noise)
    if hit then
        self:strike(hit, direction)
    end
end

-- What a quick bolt does to what it hits.
function Bolt:strike(hit, direction)
    local city = self.city
    local data = hit.body.data
    city.effects:sparks(hit.point)
    if data and data.robot then
        data.robot:hurt(self.values.damage, direction)
        return
    end
    if data and data.person then
        data.person:startle(hit.point)
        return
    end
    if data and data.runaway then
        data.runaway:hurt(1)
        return
    end
    sound.play('ricochet', hit.point)
    if hit.body.type == 'dynamic' then
        hit.body:applyImpulse(direction * math.min(hit.body.mass * 2.5, 160), hit.point)
    elseif hit.body.type == 'static' then
        self:mark(hit.point, hit.normal, 0.34)
    end
end

function Bolt:trace(from, to)
    if from:distance(to) < 0.2 then
        return
    end
    local instance = self.city.world:add({mesh = self.beam.mesh, materials = self.beam.materials, castsShadows = false})
    self.traces[#self.traces + 1] = {instance = instance, finish = to, left = Bolt.traceTime}
end

-- Draws every trace from the muzzle, which moves with the hand of the mechanic, to where its bolt hit.
function Bolt:showTraces(muzzle)
    for _, trace in ipairs(self.traces) do
        local along = trace.finish - muzzle
        local length = math.max(along:length(), 0.01)
        local thick = trace.left / Bolt.traceTime
        trace.instance.transform = m.compose(muzzle, m.rotationBetween(m.up(), along / length), {thick, length, thick})
    end
end

-- Burns a mark into a surface and takes the oldest one away when there are too many.
function Bolt:mark(point, normal, size)
    local world = self.city.world
    if #self.decals >= Bolt.marks then
        world:removeDecal(table.remove(self.decals, 1))
    end
    self.decals[#self.decals + 1] = world:addDecal({
        position = point,
        rotation = m.rotationBetween(m.vec3(0, 0, 1), normal) * m.fromAxisAngle(m.vec3(0, 0, 1), math.random() * 6),
        size = m.vec3(size, size, 0.4),
        baseColorTexture = self.scorch,
        roughness = 0.95,
        maxDistance = 45,
        fadeDistance = 8,
    })
end

-- Sends a charged bolt on its way, which bursts at the first thing it touches.
function Bolt:launch(muzzle, direction)
    self:spend(self.values.chargeCost)
    self:fly({look = self.orb, speed = self.values.chargeSpeed, gravity = 0.35, life = 3}, muzzle, direction)
    self.arsenal:light(muzzle, Bolt.color, Bolt.shine)
    sound.play('launch', muzzle)
    self.city:noise(muzzle, self.values.noise)
end

function Bolt:follow(flight, dt)
    self.city.effects:trail(flight.place, dt, flight.stream)
end

function Bolt:land(flight)
    self.city:burst(flight.place)
end

function Bolt:update(dt)
    Bolt.super.update(self, dt)
    for index = #self.traces, 1, -1 do
        local trace = self.traces[index]
        trace.left = trace.left - dt
        if trace.left <= 0 then
            self.city.world:remove(trace.instance)
            table.remove(self.traces, index)
        end
    end
end

return Bolt
