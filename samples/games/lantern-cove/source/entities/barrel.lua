-- A barrel of oil: it rolls, floats, rides in the hands of the player or in the hold of the boat, burns up in a beacon and, when a crab gets hold of it, goes under the sand for a day.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local sound = require('systems.sound')

local Barrel = haylen.class('Barrel')

Barrel.height = 0.8
Barrel.radius = 0.34

-- The places of a barrel: free in the world, in the hands, in the hold of the boat, used up in a beacon, behind a crab that drags it or under the sand.
Barrel.states = {free = 'free', held = 'held', stowed = 'stowed', burned = 'burned', dragged = 'dragged', buried = 'buried'}

function Barrel:init(cove, home, turn)
    self.cove = cove
    self.home = home
    self.turn = turn
    self.state = Barrel.states.free
    self.body = cove.physics:addBody({
        shape = physics3d.newCylinder(Barrel.height, Barrel.radius, {density = 300}),
        position = home,
        rotation = turn,
        friction = 0.7,
        angularDamping = 0.6,
        category = 'cargo',
        hitEvents = true,
    })
    self.body.data = self
    local model = assets.load('models/barrel.glb')
    self.instance = cove.world:add({mesh = model.meshes[1], materials = model.materials})
end

function Barrel:restart()
    self:free(self.home, self.turn)
end

-- Gives the barrel back to the physics at a place, with a velocity when something throws it.
function Barrel:free(position, rotation, velocity)
    self.state = Barrel.states.free
    self.position = position
    self.body.enabled = true
    self.body:setTransform(position, rotation)
    self.body.linearVelocity = velocity or m.vec3(0, 0, 0)
    self.body.angularVelocity = m.vec3(0, 0, 0)
    self.instance.visible = true
end

-- Takes the barrel out of the physics, for the hands, the hold, a fire or a crab.
function Barrel:take(state)
    self.state = state
    self.body.enabled = false
    self.instance.visible = state ~= Barrel.states.burned and state ~= Barrel.states.buried
end

function Barrel:isFree()
    return self.state == Barrel.states.free
end

-- Sounds a thud as hard as the barrel hits, and none for the small contacts of a roll.
function Barrel:hit(speed)
    if speed > 1.4 then
        sound.play('thud', self.body.position, m.clamp(speed / 8, 0.2, 0.9))
    end
end

-- Draws the barrel where the physics, the hands or the hold have it.
function Barrel:update()
    local states = Barrel.states
    if self.state == states.free then
        local position, rotation = self.body:renderTransform()
        self.instance.transform = m.compose(position, rotation)
        self.position = position
    elseif self.state == states.held then
        self.instance.transform = self.cove.player:handsTransform()
        self.position = self.cove.player.position
    elseif self.state == states.stowed then
        self.instance.transform = self.cove.boat:berthTransform(self)
        self.position = self.cove.boat.position
    elseif self.state == states.dragged then
        self.position = self.thief.node.position
        self.instance.transform = self.thief:dragTransform()
    end
end

return Barrel
