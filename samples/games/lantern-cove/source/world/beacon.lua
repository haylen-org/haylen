-- A beacon of the cove: a stone tower with a bowl of logs that burns once the player brings a barrel of oil, whose light keeps the crabs away.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Shape = require('world.shape')
local config = require('config')
local sound = require('systems.sound')

local Beacon = haylen.class('Beacon')

-- The heights of the bowl of the fire and of the light over the ground of the tower, in meters.
Beacon.fireHeight = 3.45
Beacon.lightHeight = 4.6

function Beacon:init(cove, spot)
    self.cove = cove
    self.spot = spot
    self.position = m.vec3(spot.x, Shape.height(spot.x, spot.z), spot.z)
    self.fire = self.position + m.vec3(0, Beacon.fireHeight, 0)
    self.lit = false
    self.glow = 0
    local model = assets.load('models/beacon.glb')
    cove.world:add({mesh = model.meshes[1], materials = model.materials, transform = m.compose(self.position)})
    local tower = physics3d.newCompound({
        {shape = physics3d.newCylinder(3.8, 0.92), position = {0, 0.9, 0}},
        {shape = physics3d.newCylinder(0.3, 1.2), position = {0, 1.1, 0}},
    })
    cove.physics:addBody({type = 'static', shape = tower, position = self.position, friction = 0.8, category = 'props'})
    self.light = cove.world:addLight({type = 'point', color = '#FFFFA648', intensity = 0, range = config.beacon.light * 1.6, position = self.position + m.vec3(0, Beacon.lightHeight, 0)})
end

-- Lights the fire. The oil flares up for a moment before the flames settle.
function Beacon:ignite()
    self.lit = true
    self.flare = 1
    self.cove.effects:ignite(self.fire)
    sound.play('ignite', self.fire)
    self.crackle = sound.loop('loops/fire.ogg', {volume = 0.8, position = self.fire})
end

function Beacon:restart()
    self.lit = false
    self.glow = 0
    self:hush()
end

function Beacon:hush()
    if self.crackle then
        sound.stop(self.crackle)
        self.crackle = nil
    end
end

-- Whether a point stands in the light of the fire.
function Beacon:protects(point)
    return self.lit and point:distance(self.position) < config.beacon.light
end

function Beacon:isNear(point)
    return point:distance(self.position) < config.beacon.reach
end

function Beacon:update(dt, darkness)
    self.glow = m.moveToward(self.glow, self.lit and 1 or 0, dt / 1.5)
    self.flare = math.max(0, (self.flare or 0) - dt / 1.2)
    local flicker = 0.92 + 0.08 * math.sin(haylen.elapsed() * 11 + self.spot.x) * math.sin(haylen.elapsed() * 7.3)
    self.light.intensity = self.glow * flicker * (m.lerp(25, 95, darkness) + 120 * self.flare)
    if self.lit then
        self.cove.effects:burn(self.fire, dt)
    end
end

-- Adds the tower to the geometry of the navigation mesh.
function Beacon:addTo(geometry)
    geometry:addCylinder(self.position - m.vec3(0, 0.6, 0), self.position + m.vec3(0, 3, 0), 1.25)
end

return Beacon
