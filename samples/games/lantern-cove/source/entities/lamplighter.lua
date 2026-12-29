-- The player: a lamplighter who walks, jumps, swims, rides the boat, carries barrels and strikes with the pole of the lantern.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Shape = require('world.shape')
local config = require('config')
local sound = require('systems.sound')

local Lamplighter = haylen.class('Lamplighter')

Lamplighter.height = 1.48
Lamplighter.radius = 0.3

-- The bones that a layer over the legs moves.
Lamplighter.arms = {UpperArmL = 1, ForearmL = 1, HandL = 1, UpperArmR = 1, ForearmR = 1, HandR = 1}
Lamplighter.upperBody = {Spine = 0.8, Head = 0.5, UpperArmL = 1, ForearmL = 1, HandL = 1, UpperArmR = 1, ForearmR = 1, HandR = 1}

Lamplighter.legs = {
    {upper = 'ThighL', middle = 'ShinL', ['end'] = 'FootL', pole = {0, 0, 1}},
    {upper = 'ThighR', middle = 'ShinR', ['end'] = 'FootR', pole = {0, 0, 1}},
}

-- How the pole stands in the space of the player: leaning forward in the hand, across the back while the hands are busy and, for each share of a strike, the direction that its lantern points.
Lamplighter.poleLean = m.vec3(-0.12, 1, 0.22):normalized()
Lamplighter.poleBack = {position = m.vec3(0, 0.55, -0.24), direction = m.vec3(0.45, 1, 0):normalized()}
Lamplighter.swing = {{0, m.vec3(-0.12, 1, 0.22)}, {0.25, m.vec3(-0.9, 0.55, -0.1)}, {0.5, m.vec3(0, 0.12, 1)}, {0.72, m.vec3(0.85, 0.1, 0.45)}, {1, m.vec3(-0.12, 1, 0.22)}}

-- The layer that only the player has. The lamp of the pole hangs so near that it would wash the yellow out of the coat, so it leaves the player out, who takes a light of the lamp from `lampAway` meters off the chest instead, as far as the ground around is from the lamp. That light is paler and has a share of the strength of the lamp, since the orange of the flame turns the yellow of the coat into salmon.
Lamplighter.layer = 2
Lamplighter.lampAway = 1.4
Lamplighter.lampShare = 0.5
Lamplighter.chest = 0.75

function Lamplighter:init(cove)
    self.cove = cove
    local capsule = physics3d.newCapsule(Lamplighter.height, Lamplighter.radius)
    self.character = cove.physics:addCharacter({
        shape = physics3d.newCompound({{shape = capsule, position = {0, Lamplighter.height / 2, 0}}}),
        position = {0, 10, 0},
        stepHeight = 0.45,
        maxSlopeAngle = math.rad(config.player.slope),
        strength = 260,
        category = 'player',
    })
    self.node = assets.load('models/lamplighter.glb'):instantiate(cove.tree, {name = 'lamplighter'})
    self.animator = animation3d.animator(self.node:component('animator3d'))
    self.animator.clip = 'idle'
    self.animator:addLayer('carry', {clip = 'carry', weight = 0, mask = Lamplighter.arms})
    self.animator:addModifier('feet', {kind = 'footPlacement', legs = Lamplighter.legs, hips = 'Hips', ground = {'ground', 'props'}, height = 0.45, depth = 0.4, smoothing = 0.08})

    local pole = assets.load('models/pole.glb')
    self.pole = cove.world:add({mesh = pole.meshes[1], materials = cove.props:materials(pole)})
    self.node:find('Body Mesh'):component('mesh3d'):set('layers', Lamplighter.layer)
    self.lamp = cove.world:addLight({type = 'point', color = '#FFFFB45E', intensity = 0, range = 9, layers = 0xFFFFFFFF & ~Lamplighter.layer})
    self.shine = cove.world:addLight({type = 'point', color = '#FFFFE3A0', intensity = 0, range = 9, layers = Lamplighter.layer})
    self:restart()
end

-- Puts the player back at the camp, rested.
function Lamplighter:restart()
    self.health = config.player.hearts
    self.mercy = 0
    self.rest = 0
    self:wakeAt(config.start.x, config.start.z)
end

function Lamplighter:wakeAt(x, z)
    self.boat = nil
    self.carried = nil
    self.swimming = false
    self.strikeTime = nil
    self.walked = 0
    self.speed = 0
    self.angle = 0
    self.airTime = 0
    self.poleShare = 0
    self.character.enabled = true
    self.character.gravity = true
    self.character.position = m.vec3(x, Shape.height(x, z) + 0.05, z)
    self.character.velocity = m.vec3(0, 0, 0)
    self.position = self.character.position
end

-- The way the player looks along the ground.
function Lamplighter:facing()
    return m.vec3(math.sin(self.angle), 0, math.cos(self.angle))
end

function Lamplighter:isAlive()
    return self.health > 0
end

-- Whether the hands are free to strike or to take a barrel.
function Lamplighter:handsFree()
    return not (self.boat or self.carried or self.swimming or self.strikeTime)
end

-- Moves the player by one step of the physics, before the world takes it, toward the direction along the ground whose length is the share of the full speed.
function Lamplighter:step(step, direction, jump)
    if self.boat then
        return
    end
    self:enterWater()
    local character = self.character
    local velocity = character.velocity
    local speed = config.player.speed
    if self.swimming then
        speed = config.player.swimSpeed
    elseif self.carried then
        speed = config.player.carrySpeed
    end
    if self.strikeTime then
        speed = speed * 0.45
    end

    local grip = (character.onGround or self.swimming) and 12 or 4
    local share = m.dampFactor(grip, step)
    local x = m.lerp(velocity.x, direction.x * speed, share)
    local z = m.lerp(velocity.z, direction.z * speed, share)
    local y = velocity.y
    if self.swimming then
        y = m.clamp((self.waterDepth - config.player.swimDepth) * 4, -2, 2)
    elseif jump and character.onGround and not self.carried then
        y = config.player.jump
        sound.play('swing', self.position)
    end
    character.velocity = m.vec3(x, y, z) + self:shoreDrift()
end

-- Swims while the water stands over the waist. Leaving takes shallower water than entering, so the waves never switch it back and forth.
function Lamplighter:enterWater()
    local position = self.character.position
    self.waterDepth = self.cove.sea:heightAt(position) - position.y
    local least = config.player.swimDepth - (self.swimming and 0.25 or 0)
    local swimming = self.waterDepth > least
    if swimming == self.swimming then
        return
    end
    self.swimming = swimming
    self.character.gravity = not swimming
    if swimming then
        self.cove.effects:splash(m.vec3(position.x, 0, position.z))
        sound.play('splash', position)
        if self.carried then
            self.cove:dropBarrel()
        end
    end
end

-- A current that carries a swimmer back at the edge of the cove.
function Lamplighter:shoreDrift()
    local position = self.character.position
    local far = math.sqrt(position.x * position.x + position.z * position.z) - config.boat.limit
    if far <= 0 then
        return m.vec3(0, 0, 0)
    end
    return m.vec3(position.x, 0, position.z):normalized() * -math.min(far * 0.5, 4)
end

-- Starts a strike and returns whether it did. The player turns to the angle `aim` during the strike, or strikes ahead without one.
function Lamplighter:strike(aim)
    if not self:handsFree() then
        return false
    end
    self.aim = aim
    self.strikeTime = 0
    self.struck = false
    self.animator:addLayer('strike', {clip = 'strike', mask = Lamplighter.upperBody, loop = 'once', holding = false})
    sound.play('swing', self.position)
    return true
end

function Lamplighter:updateStrike(dt)
    if not self.strikeTime then
        return
    end
    self.strikeTime = self.strikeTime + dt
    if not self.struck and self.strikeTime >= config.player.strikeHit then
        self.struck = true
        self.cove:strikeFrom(self.position, self:facing())
    end
    if self.strikeTime >= config.player.strikeTime then
        self:endStrike()
    end
end

function Lamplighter:endStrike()
    if self.strikeTime then
        self.strikeTime = nil
        self.animator:removeLayer('strike')
    end
end

function Lamplighter:lift(barrel)
    self.carried = barrel
    self.animator:fadeLayer('carry', 1, 0.2)
end

-- Lets go of the barrel and returns it.
function Lamplighter:letGo()
    local barrel = self.carried
    self.carried = nil
    self.animator:fadeLayer('carry', 0, 0.2)
    return barrel
end

-- Sits down in the boat, which carries the player from then on.
function Lamplighter:board(boat)
    self:endStrike()
    self.boat = boat
    self.swimming = false
    self.character.enabled = false
    self.character.gravity = true
end

-- Steps off the boat to a place, looking where the step goes.
function Lamplighter:leaveBoat(place)
    self.boat = nil
    self.angle = math.atan(place.x - self.position.x, place.z - self.position.z)
    self.character.enabled = true
    self.character.position = place
    self.character.velocity = m.vec3(0, 0, 0)
end

-- Takes a hit from a point and returns whether it hurt, since a hit gives a moment of mercy.
function Lamplighter:hurt(from)
    if self.mercy > 0 or not self:isAlive() then
        return false
    end
    self.health = self.health - config.crabs.damage
    self.mercy = config.player.mercy
    self.rest = 0
    local apart = m.vec3(self.position.x - from.x, 0, self.position.z - from.z)
    local away = apart:length() > 0.05 and apart:normalized() or self:facing() * -1
    self.character.velocity = m.vec3(away.x * 6, 3, away.z * 6)
    sound.play('hurt', self.position)
    return true
end

-- A quiet while gives back a heart.
function Lamplighter:recover(dt)
    self.mercy = math.max(0, self.mercy - dt)
    self.rest = self.rest + dt
    if self.rest >= config.player.rest and self.health < config.player.hearts then
        self.rest = 0
        self.health = self.health + 1
    end
end

function Lamplighter:update(dt)
    self:recover(dt)
    self:updateStrike(dt)
    self:place()
    self:turn(dt)
    self:animate(dt)
    self:countSteps(dt)
end

-- Draws the player where the physics has the character between its steps, or on the bench of the boat.
function Lamplighter:place()
    local rotation = m.fromAxisAngle(m.up(), self.angle)
    if self.boat then
        self.position, rotation = self.boat:seat()
    else
        self.position = self.character.body:renderTransform()
    end
    self.rotation = rotation
    self.node.position = self.position
    self.node.rotation = rotation
end

-- Turns toward where the player walks, or toward the nearest crab as a strike begins.
function Lamplighter:turn(dt)
    local velocity = self.character.velocity
    self.speed = self.boat and 0 or math.sqrt(velocity.x * velocity.x + velocity.z * velocity.z)
    local target = self.strikeTime and self.aim or nil
    if not target and self.speed > 0.4 and self.mercy < config.player.mercy - 0.3 then
        target = math.atan(velocity.x, velocity.z)
    end
    if target then
        self.angle = self.angle + m.wrapAngle(target - self.angle) * m.dampFactor(14, dt)
    end
end

-- The clip of the moment. The run plays as fast as the feet go over the ground.
function Lamplighter:animate(dt)
    local grounded = self.character.onGround
    self.airTime = grounded and 0 or self.airTime + dt
    local clip, speed = 'idle', 1
    if self.boat then
        clip = 'sit'
    elseif self.swimming then
        clip, speed = 'swim', m.lerp(0.6, 1.2, m.saturate(self.speed / config.player.swimSpeed))
    elseif self.cheering then
        clip = 'cheer'
    elseif self.airTime > 0.14 then
        clip = 'leap'
    elseif self.speed > 0.4 then
        clip, speed = 'run', m.clamp(self.speed / config.player.speed, 0.45, 1.15)
    end

    local animator = self.animator
    if animator.clip ~= clip then
        animator:crossfade(clip, {seconds = 0.16})
        local standing = clip == 'idle' or clip == 'cheer'
        animator:fadeModifier('feet', standing and 1 or 0, 0.12)
    end
    animator.speed = speed
end

-- Sounds a step for each stride over the ground, of the planks on the dock.
function Lamplighter:countSteps(dt)
    if self.boat or self.swimming or not self.character.onGround then
        return
    end
    self.walked = self.walked + self.speed * dt
    if self.walked >= 1.55 then
        self.walked = 0
        sound.play(self.cove:isOnPlanks(self.position) and 'plank' or 'step', self.position)
        if self.speed > 3 then
            self.cove.effects:dust(self.position)
        end
    end
end

-- The direction of the pole over a strike, which swings past the front between its keys.
function Lamplighter.swingAt(share)
    local keys = Lamplighter.swing
    for index = 2, #keys do
        if share <= keys[index][1] then
            local from, to = keys[index - 1], keys[index]
            return from[2]:lerp(to[2], m.smoothstep(from[1], to[1], share)):normalized()
        end
    end
    return Lamplighter.poleLean
end

-- Places the pole in the right hand, or on the back while the hands are busy, once the animators moved the bones.
function Lamplighter:placePole(dt, darkness)
    local busy = self.boat or self.carried or self.swimming
    self.poleShare = m.moveToward(self.poleShare, busy and 1 or 0, dt / 0.18)
    local hand = self.animator:modelMatrix('HandR'):translation()
    local direction = self.strikeTime and Lamplighter.swingAt(self.strikeTime / config.player.strikeTime) or Lamplighter.poleLean
    local back = Lamplighter.poleBack
    local share = m.smoothstep(0, 1, self.poleShare)
    local position = hand:lerp(back.position, share)
    direction = direction:lerp(back.direction, share):normalized()
    local transform = m.compose(self.position, self.rotation) * m.compose(position, m.rotationBetween(m.up(), direction))
    self.pole.transform = transform
    self.lamp.position = transform:apply(m.vec3(0, 0.75, 0.35))
    self.lamp.intensity = m.lerp(0, 14, darkness)
    local chest = self.position + m.vec3(0, Lamplighter.chest, 0)
    self.shine.position = chest + (self.lamp.position - chest):normalized() * Lamplighter.lampAway
    self.shine.intensity = self.lamp.intensity * Lamplighter.lampShare

    -- The player blinks during the mercy after a hit.
    local shown = self.mercy <= 0 or math.floor(self.mercy * 12) % 2 == 0
    self.node.visible = shown
    self.pole.visible = shown
end

-- Where the hands hold a barrel, between them in front of the chest.
function Lamplighter:handsTransform()
    local left = self.animator:modelMatrix('HandL'):translation()
    local right = self.animator:modelMatrix('HandR'):translation()
    local middle = (left + right) * 0.5 + m.vec3(0, 0.02, 0.12)
    return m.compose(self.position, self.rotation) * m.compose(middle, m.fromAxisAngle(m.forward(), math.pi / 2))
end

return Lamplighter
