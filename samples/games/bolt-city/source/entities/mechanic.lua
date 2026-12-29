-- The player: the mechanic of the city, who walks, sprints, jumps, swims, drives, aims the launcher and repairs.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local config = require('config')
local sound = require('systems.sound')

local Mechanic = haylen.class('Mechanic')

Mechanic.height = 1.42
Mechanic.radius = 0.3

-- The bones that a layer over the legs moves.
Mechanic.upperBody = {Spine = 0.7, Head = 0.5, UpperArmL = 1, ForearmL = 1, HandL = 1, UpperArmR = 1, ForearmR = 1, HandR = 1}

Mechanic.legs = {
    {upper = 'ThighL', middle = 'ShinL', ['end'] = 'FootL', pole = {0, 0, 1}},
    {upper = 'ThighR', middle = 'ShinR', ['end'] = 'FootR', pole = {0, 0, 1}},
}

-- The seconds for which the launcher stays raised after a shot.
Mechanic.aimRest = 1.1

-- The height of the grip of the launcher over the feet while it aims, how far it lies to the right and ahead, and how far its muzzle lies before the grip.
Mechanic.grip = {up = 1.02, right = 0.2, ahead = 0.34}
Mechanic.barrel = 0.4

-- How the launcher hangs in the hand while nobody aims it, as the way it points in the space of the mechanic.
Mechanic.lowered = m.vec3(0.05, -0.75, 0.65):normalized()

-- The model of each weapon.
Mechanic.models = {bolt = 'launcher', bubble = 'horn', frost = 'blower', rocket = 'tube'}

-- The color that comes and goes over the mechanic while a blow gives mercy, and how many times in a second.
Mechanic.hurtColor = {r = 1, g = 0.45, b = 0.42}
Mechanic.hurtBeat = 2.5

-- What the mechanic bumps into on foot.
Mechanic.touches = {'world', 'props', 'cars', 'robots', 'people'}

-- The meters that a stride covers.
Mechanic.stride = {walk = 0.95, run = 1.6}

function Mechanic:init(city)
    self.city = city
    local capsule = physics3d.newCapsule(Mechanic.height, Mechanic.radius)
    self.character = city.physics:addCharacter({
        shape = physics3d.newCompound({{shape = capsule, position = {0, Mechanic.height / 2, 0}}}),
        position = {0, 10, 0},
        stepHeight = 0.4,
        maxSlopeAngle = math.rad(46),
        strength = 320,
        category = 'player',
        mask = Mechanic.touches,
    })
    self.character.body.data = {player = true}
    self.node = assets.load('models/people/mechanic.glb'):instantiate(city.tree, {name = 'mechanic'})
    self.shell = self.node:find('Body Mesh'):component('mesh3d')
    self.animator = animation3d.animator(self.node:component('animator3d'))
    self.animator.clip = 'idle'
    self.animator:addLayer('aim', {clip = 'aim', weight = 0, mask = Mechanic.upperBody})
    self.animator:addModifier('feet', {kind = 'footPlacement', legs = Mechanic.legs, hips = 'Hips', ground = {'world'}, height = 0.4, depth = 0.4, smoothing = 0.08})

    self.tools = {}
    for name, model in pairs(Mechanic.models) do
        local tool = assets.load('models/props/' .. model .. '.glb')
        self.tools[name] = city.world:add({mesh = tool.meshes[1], materials = tool.materials, visible = false})
    end
    self:hold('bolt')
    self:restart()
end

-- Takes a weapon into the hand.
function Mechanic:hold(name)
    if self.launcher then
        self.launcher.visible = false
    end
    self.launcher = self.tools[name]
end

-- Rests the mechanic for a new start.
function Mechanic:restart()
    self.hearts = config.player.hearts
    self.mercy = 0
    self.rest = 0
    self.cheering = false
    self.repairing = false
    self.leaping = false
    local start = self.city.start
    self:wakeAt(start.x, start.y or 0.2, start.z, start.angle)
end

function Mechanic:wakeAt(x, y, z, angle)
    self.car = nil
    self.swimming = false
    self.walked = 0
    self.walk = m.vec3(0, 0, 0)
    self.speed = 0
    self.airTime = 0
    self.aimTime = 0
    self.angle = angle or 0
    self.aimShare = 0
    self.pitch = 0
    self.character.gravity = true
    self:stand(m.vec3(x, y, z))
    self.position = self.character.position
end

-- The way the mechanic looks along the ground.
function Mechanic:facing()
    return m.vec3(math.sin(self.angle), 0, math.cos(self.angle))
end

function Mechanic:isAlive()
    return self.hearts > 0
end

function Mechanic:canShoot()
    return self:isAlive() and not (self.car or self.swimming or self.repairing or self.cheering)
end

function Mechanic:isAiming()
    return self.aimTime > 0
end

-- Raises the launcher toward a direction for `seconds`, or for a moment after a shot.
function Mechanic:aim(direction, seconds)
    self.aimTime = math.max(self.aimTime, seconds or Mechanic.aimRest)
    self.aimAngle = math.atan(direction.x, direction.z)
    self.pitch = math.asin(m.clamp(direction.y, -1, 1))
end

-- The middle of the mechanic at the height of the launcher.
function Mechanic:chest()
    return self.position + m.vec3(0, Mechanic.grip.up, 0)
end

-- Where the hand holds the launcher for a direction.
function Mechanic:gripToward(direction)
    local ahead = m.vec3(direction.x, 0, direction.z):normalized()
    local grip = Mechanic.grip
    return self.position + m.vec3(-ahead.z * grip.right, grip.up, ahead.x * grip.right) + ahead * grip.ahead
end

-- Where a bolt leaves the launcher for a direction.
function Mechanic:muzzleToward(direction)
    return self:gripToward(direction) + direction * Mechanic.barrel
end

-- Where the muzzle of the launcher in the hand is in the picture.
function Mechanic:muzzle()
    return self.launcher.transform:apply(m.forward() * Mechanic.barrel)
end

-- Moves the mechanic by one step of the physics, before the world takes it. The intent holds the direction along the ground, whose length is the share of the full speed, and whether the player sprints and jumps.
function Mechanic:step(step, intent)
    self.walk = intent.direction
    if self.car then
        -- The robots see the driver, whose body rides along and touches nothing.
        self.character.position = self.position
        return
    end
    self:enterWater()
    local character = self.character
    local velocity = character.velocity
    local speed = self:wantedSpeed(intent)
    local grip = (character.onGround or self.swimming) and 12 or 3.5
    local share = m.dampFactor(grip, step)
    local x = m.lerp(velocity.x, intent.direction.x * speed, share)
    local z = m.lerp(velocity.z, intent.direction.z * speed, share)
    local y = velocity.y
    if self.swimming then
        y = m.clamp((self.depth - config.player.swimDepth) * 4, -2, 2)
        if intent.jump then
            y = self:climbOut() or y
        end
    elseif intent.jump and character.onGround then
        y = config.player.jump
        sound.play('jump', self.position)
    end
    character.velocity = m.vec3(x, y, z) + self:shoreDrift()
end

function Mechanic:wantedSpeed(intent)
    if self.swimming then
        return config.player.swimSpeed
    elseif self:isAiming() then
        return config.player.aimSpeed
    end
    return intent.sprint and config.player.sprint or config.player.run
end

-- Swims while the water stands over the chest. Leaving takes shallower water than entering, so the waves never switch it back and forth.
function Mechanic:enterWater()
    local position = self.character.position
    self.depth = position.y < 0.05 and self.city.sea:heightAt(position) - position.y or -1
    -- A leap onto a quay rises through the last of the water.
    self.leaping = self.leaping and self.character.velocity.y > 0
    if self.leaping then
        return
    end
    local least = config.player.swimDepth - (self.swimming and 0.25 or 0)
    local swimming = self.depth > least
    if swimming == self.swimming then
        return
    end
    self.swimming = swimming
    self.character.gravity = not swimming
    if swimming then
        self.city.effects:splash(m.vec3(position.x, position.y + self.depth, position.z))
        sound.play('splash', position)
    end
end

-- The leap that takes a swimmer onto a quay ahead, or `nil` where the water is open.
function Mechanic:climbOut()
    local ahead = self:facing()
    local above = self.position + ahead * 0.8 + m.vec3(0, 3.2, 0)
    local hit = self.city.physics:raycast(m.ray3d(above, m.vec3(0, -1, 0), 3), {mask = {'world', 'props'}})
    if not hit then
        return nil
    end
    self.swimming = false
    self.leaping = true
    self.character.gravity = true
    local rise = hit.point.y - self.character.position.y + 0.35
    return math.sqrt(2 * 9.81 * math.max(rise, 0.4))
end

-- A current that carries a swimmer back at the edge of the bay.
function Mechanic:shoreDrift()
    local position = self.character.position
    local far = math.max(math.abs(position.x), math.abs(position.z)) - config.player.limit
    if far <= 0 then
        return m.vec3(0, 0, 0)
    end
    return m.vec3(position.x, 0, position.z):normalized() * -math.min(far * 0.5, 4)
end

-- Sits down in a car, which carries the mechanic from then on.
function Mechanic:board(car)
    self.car = car
    self.swimming = false
    self.aimTime = 0
    self.character.enabled = false
    self.character.gravity = true
    self.character.body.mask = 0
end

function Mechanic:leaveCar(place, angle)
    self.car = nil
    self.angle = angle
    self:stand(place)
end

function Mechanic:stand(place)
    self.character.enabled = true
    self.character.body.mask = Mechanic.touches
    self.character.position = place
    self.character.velocity = m.vec3(0, 0, 0)
end

-- Takes a blow from a point, which costs one heart and throws the mechanic away at a speed, and returns whether it hurt, since a blow gives a moment of mercy.
function Mechanic:hurt(from, speed)
    if self.mercy > 0 or not self:isAlive() then
        return false
    end
    self.hearts = self.hearts - 1
    self.mercy = config.player.mercy
    self.rest = 0
    if not self.car then
        local apart = m.vec3(self.position.x - from.x, 0, self.position.z - from.z)
        local away = apart:length() > 0.05 and apart:normalized() or self:facing() * -1
        self.character.velocity = m.vec3(away.x * speed, 2.6, away.z * speed)
        self:playOver('stagger')
    end
    sound.play('hurt', self.position)
    return true
end

-- A quiet while gives back a heart.
function Mechanic:recover(dt)
    self.mercy = math.max(0, self.mercy - dt)
    self.rest = self.rest + dt
    if self.rest >= config.player.rest and self.hearts < config.player.hearts and self:isAlive() then
        self.rest = 0
        self.hearts = self.hearts + 1
    end
end

function Mechanic:update(dt)
    self:recover(dt)
    self.aimTime = math.max(0, self.aimTime - dt)
    self:place()
    self:showHurt()
    self:turn(dt)
    self:animate(dt)
    self:countSteps(dt)
end

-- Lets the color of a blow come and go while the mercy lasts, from its strongest at the blow to nothing at the end.
function Mechanic:showHurt()
    local since = config.player.mercy - self.mercy
    local share = self.mercy > 0 and 0.5 + 0.5 * math.cos(since * Mechanic.hurtBeat * 2 * math.pi) or 0
    if share ~= self.hurtShare then
        self.hurtShare = share
        local color = Mechanic.hurtColor
        self.shell:set('tint', {r = m.lerp(1, color.r, share), g = m.lerp(1, color.g, share), b = m.lerp(1, color.b, share), a = 1})
    end
end

-- Draws the mechanic where the physics has the character between its steps, or on the seat of the car.
function Mechanic:place()
    local rotation = m.fromAxisAngle(m.up(), self.angle)
    if self.car then
        self.position, rotation = self.car:seat()
    else
        self.position = self.character.body:renderTransform()
    end
    self.rotation = rotation
    self.node.position = self.position
    self.node.rotation = rotation
end

-- Turns toward where the player walks, never toward where a blow throws the mechanic, or toward the target while the launcher aims.
function Mechanic:turn(dt)
    local velocity = self.character.velocity
    self.speed = self.car and 0 or math.sqrt(velocity.x * velocity.x + velocity.z * velocity.z)
    local target
    if self:isAiming() then
        target = self.aimAngle
    elseif self.repairAt then
        target = math.atan(self.repairAt.x - self.position.x, self.repairAt.z - self.position.z)
    elseif self.speed > 0.4 and self.walk:length() > 0.05 then
        target = math.atan(self.walk.x, self.walk.z)
    end
    if target then
        self.angle = self.angle + m.wrapAngle(target - self.angle) * m.dampFactor(self:isAiming() and 22 or 10, dt)
    end
end

-- The clip of the moment and its speed. The feet go as fast as the ground under them.
function Mechanic:pickClip()
    if self.car then
        return 'sit', 1
    elseif self.swimming then
        return 'swim', m.lerp(0.6, 1.2, m.saturate(self.speed / config.player.swimSpeed))
    elseif self.cheering then
        return 'cheer', 1
    elseif self.repairing then
        return 'repair', 1
    elseif self.airTime > 0.14 then
        return 'leap', 1
    elseif self.speed > 3 then
        return 'run', m.clamp(self.speed / config.player.run, 0.7, 1.5)
    elseif self.speed > 0.35 then
        return 'walk', m.clamp(self.speed / config.player.walk, 0.5, 1.3)
    end
    return 'idle', 1
end

function Mechanic:animate(dt)
    local grounded = self.character.onGround
    self.airTime = (grounded or self.car) and 0 or self.airTime + dt
    local clip, speed = self:pickClip()
    local animator = self.animator
    if animator.clip ~= clip then
        animator:crossfade(clip, {seconds = 0.16})
        local standing = clip == 'idle' or clip == 'cheer' or clip == 'repair'
        animator:fadeModifier('feet', standing and 1 or 0, 0.12)
    end
    animator.speed = speed
    self.aimShare = m.moveToward(self.aimShare, self:isAiming() and 1 or 0, dt / 0.12)
    animator:fadeLayer('aim', self.aimShare, 0)
end

-- Plays a clip once over the arms and the chest, from its start.
function Mechanic:playOver(name)
    self.animator:removeLayer(name)
    self.animator:addLayer(name, {clip = name, mask = Mechanic.upperBody, loop = 'once', holding = false})
end

-- The kick of a shot through the arms.
function Mechanic:kick()
    self:playOver('fire')
end

-- Sounds a step for each stride over the ground.
function Mechanic:countSteps(dt)
    if self.car or self.swimming or not self.character.onGround then
        return
    end
    self.walked = self.walked + self.speed * dt
    if self.walked >= (self.speed > 3 and Mechanic.stride.run or Mechanic.stride.walk) then
        self.walked = 0
        sound.play('step', self.position)
        if self.speed > 6 then
            self.city.effects:dust(self.position)
        end
    end
end

-- Places the launcher in the right hand once the animator moved the bones: it hangs there, and points where the mechanic aims.
function Mechanic:placeLauncher()
    local held = not (self.car or self.swimming or self.repairing or self.cheering)
    self.launcher.visible = held
    if not held then
        return
    end
    local hand = self.animator:modelMatrix('HandR'):translation()
    local ahead = m.vec3(0, math.sin(self.pitch), math.cos(self.pitch))
    local way = Mechanic.lowered:lerp(ahead, m.smoothstep(0, 1, self.aimShare)):normalized()
    self.launcher.transform = m.compose(self.position, self.rotation) * m.compose(hand, m.lookRotation(way, m.up()))
end

return Mechanic
