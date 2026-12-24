-- A crab of the night: it digs itself out of the sand, runs after the player, strikes with its claws and digs itself in again at dawn.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')

local Barrel = require('entities.barrel')
local config = require('config')
local sound = require('systems.sound')

local Crab = haylen.class('Crab')

-- How deep a crab hides under the sand and how long it takes to come out.
Crab.depth = 0.9
Crab.digTime = 0.8
Crab.tumbleTime = 0.7

-- How near a crab takes hold of a barrel, how fast and how long it drags it, and where the barrel lies behind it.
Crab.grip = 1.5
Crab.dragSpeed = 1.8
Crab.dragTime = 3.5
Crab.dragPlace = m.compose(m.vec3(0, Barrel.radius, -1), m.fromAxisAngle(m.forward(), math.pi / 2))

function Crab:init(cove)
    self.cove = cove
    self.node = assets.load('models/crab.glb'):instantiate(cove.tree, {name = 'crab', visible = false})
    self.animator = animation3d.animator(self.node:component('animator3d'))
    self.animator.clip = 'idle'
    self.alive = false
end

-- Comes out of the sand at a point of the navigation mesh.
function Crab:appear(position)
    self.alive = true
    self.health = config.crabs.health
    self.position = position
    self.angle = 0
    self.think = 0
    self.hunting = false
    self:enter('rising')
    self.node.visible = true
    self.agent = self.cove.raid.crowd:addAgent({position = position, radius = 0.55, height = 0.9, maxSpeed = config.crabs.speed, maxAcceleration = 14, separation = true, separationWeight = 3})
    self.cove.effects:sand(position)
    sound.play('claws', position)
end

-- Enters a state, whose time starts over: `rising`, `chasing`, `striking`, `fetching`, `dragging`, `digging` or `tumbling`.
function Crab:enter(state)
    self.state = state
    self.time = 0
end

function Crab:play(clip, speed, loop)
    if self.animator.clip ~= clip then
        self.animator.loop = loop or 'loop'
        self.animator:crossfade(clip, {seconds = 0.12})
    end
    self.animator.speed = speed or 1
end

-- Takes a strike of the pole and returns whether it ended the crab.
function Crab:hurt(from)
    self.health = self.health - 1
    local apart = m.vec3(self.position.x - from.x, 0, self.position.z - from.z)
    self:dropPrey()
    self.push = apart:length() > 0.05 and apart:normalized() * 6 or m.vec3(0, 0, 6)
    self.cove.effects:hit(self.position + m.vec3(0, 0.5, 0))
    sound.play('hit', self.position)
    if self.health > 0 then
        self:enter('chasing')
        self.stunned = 0.35
        return false
    end
    self:letGo()
    self:enter('tumbling')
    self:play('tumble', 1, 'once')
    sound.play('beaten', self.position)
    return true
end

function Crab:canBeHit()
    return self.alive and self.state ~= 'tumbling' and self.state ~= 'digging'
end

-- Digs itself in, at dawn or when the player left the island.
function Crab:dig()
    if self.alive and self.state ~= 'digging' and self.state ~= 'tumbling' then
        self:letGo()
        self:enter('digging')
        self.cove.effects:sand(self.position)
    end
end

function Crab:letGo()
    if self.agent then
        self.cove.raid.crowd:removeAgent(self.agent)
        self.agent = nil
    end
end

-- Goes for a barrel that nobody guards.
function Crab:fetch(barrel)
    self.prey = barrel
    self:enter('fetching')
end

-- Lets go of the barrel, which lies where the crab stands.
function Crab:dropPrey()
    local barrel = self.prey
    self.prey = nil
    if barrel and barrel.state == Barrel.states.dragged then
        if self.agent then
            self.cove.raid.crowd:setAgent(self.agent, {maxSpeed = config.crabs.speed})
        end
        barrel:free(self.position + m.vec3(0, Barrel.radius + 0.1, 0), m.fromAxisAngle(m.forward(), math.pi / 2))
    end
end

-- Where the barrel lies that the crab drags, which sinks with it into the sand.
function Crab:dragTransform()
    return m.compose(self.node.position, self.node.rotation) * Crab.dragPlace
end

function Crab:vanish()
    self:letGo()
    if self.prey and self.prey.state == Barrel.states.dragged then
        self.cove:buryBarrel(self.prey)
    end
    self.prey = nil
    self.alive = false
    self.node.visible = false
end

function Crab:update(dt)
    self.time = self.time + dt
    self.lift = 0

    -- The crowd moves its agent in every state, such as while a crab slows down to strike or a neighbor pushes it.
    if self.agent then
        self.position = self.cove.raid.crowd:position(self.agent)
    end
    self[self.state](self, dt)
    if self.alive then
        self:place(dt)
    end
end

function Crab:rising()
    self:play('idle')
    self.lift = -Crab.depth * (1 - m.smoothstep(0, 1, self.time / Crab.digTime))
    if self.time >= Crab.digTime then
        self:enter('chasing')
    end
end

function Crab:digging()
    self:play('idle')
    self.lift = -Crab.depth * m.smoothstep(0, 1, self.time / Crab.digTime)
    if self.time >= Crab.digTime then
        self:vanish()
    end
end

function Crab:tumbling()
    if self.time >= Crab.tumbleTime then
        self.cove.effects:puff(self.position + m.vec3(0, 0.3, 0))
        self:vanish()
    end
end

-- Runs after the player over the ground of the navigation mesh, away from the light of a burning beacon.
function Crab:chasing(dt)
    local raid = self.cove.raid
    self.stunned = math.max(0, (self.stunned or 0) - dt)
    self.think = self.think - dt
    if self.think <= 0 then
        self.think = 0.25
        raid:guide(self)
        if self.state ~= 'chasing' then
            return
        end
    end

    local velocity = raid.crowd:velocity(self.agent)
    local speed = velocity:length()
    self:play(speed > 0.3 and 'scuttle' or 'idle', math.max(0.6, speed / config.crabs.speed))
    if self.stunned <= 0 and raid:canStrike(self) then
        raid.crowd:clearTarget(self.agent)
        self:enter('striking')
        self.struck = false
        self:play('strike', 1, 'once')
    end
end

-- Runs to its barrel and takes hold of it, unless the player, the light or the boat has it by then.
function Crab:fetching()
    local raid, barrel = self.cove.raid, self.prey
    if not raid:isLoose(barrel) then
        self.prey = nil
        self:enter('chasing')
        return
    end
    raid.crowd:setTarget(self.agent, barrel.position)
    self:play('scuttle')
    if self.position:distance(barrel.position) < Crab.grip then
        barrel.thief = self
        barrel:take(Barrel.states.dragged)
        raid.crowd:setAgent(self.agent, {maxSpeed = Crab.dragSpeed})
        raid.crowd:setTarget(self.agent, raid:hideout(self))
        self:enter('dragging')
        sound.play('claws', self.position)
    end
end

-- Drags the barrel away and digs itself in with it.
function Crab:dragging()
    self:play('scuttle', 0.8)
    if self.time >= Crab.dragTime then
        self:dig()
    end
end

-- Winds up, strikes what still stands before it and rests a moment.
function Crab:striking()
    if not self.struck and self.time >= config.crabs.windUp then
        self.struck = true
        self.cove.raid:strike(self)
    end
    if self.time >= config.crabs.windUp + config.crabs.recover then
        self:enter('chasing')
        self.think = 0
    end
end

-- Slides a crab that was hit back over the ground, turns it to the player or, with a barrel in mind, to where it goes, and draws it.
function Crab:place(dt)
    if self.push then
        self.push = self.push * (1 - m.dampFactor(9, dt))
        if self.agent then
            local pushed = self.cove.raid.mesh:moveAlongSurface(self.position, self.position + self.push * dt)
            self.position = pushed and pushed.position or self.position
            self.cove.raid.crowd:setPosition(self.agent, self.position)
        else
            self.position = self.position + self.push * dt
        end
        if self.push:length() < 0.2 then
            self.push = nil
        end
    end

    if self.state ~= 'tumbling' then
        local toward = self.cove.player.position - self.position
        if self.prey then
            toward = self.agent and self.cove.raid.crowd:velocity(self.agent) or m.vec3(math.sin(self.angle), 0, math.cos(self.angle))
        end
        local target = math.atan(toward.x, toward.z)
        self.angle = self.angle + m.wrapAngle(target - self.angle) * m.dampFactor(8, dt)
    end
    local ground = self.cove.island:heightAt(self.position.x, self.position.z)
    self.node.position = m.vec3(self.position.x, ground + self.lift, self.position.z)
    self.node.rotation = m.fromAxisAngle(m.up(), self.angle)
end

return Crab
