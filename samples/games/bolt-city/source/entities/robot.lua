-- A runaway robot. It patrols its corner of the city, looks into noises, chases the mechanic that it sees and, when it is a coward or badly damaged, runs away.
local ai = require('haylen.ai')
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Bubble = require('weapons.bubble')
local config = require('config')
local sound = require('systems.sound')

local Robot = haylen.class('Robot')

-- The seconds between two thoughts, and those for which a hit stops a robot.
Robot.thinkTime = 0.15
Robot.stunTime = 0.35

-- How near a robot comes to a point that it goes to, and how long it looks around there.
Robot.arrival = 1.6
Robot.lookTime = 2.2

-- How far a robot runs away in one go, and for how long at most.
Robot.fleeReach = 22
Robot.fleeTime = 6

-- How near a robot outside of the picture comes to the mechanic, for how long it waits there to be seen before it strikes, and how far it must fall back before it waits again.
Robot.courtesy = {distance = 4.5, seconds = 2.5, away = 9}

-- The light of the eye in each mood, and the materials that each kind of robot shows in it, which all its robots share.
Robot.eyes = {patrol = '#8FD3FF', search = '#FFD76A', chase = '#FF5A48', flee = '#C9A7FF'}
Robot.looks = {}

-- How a robot hangs in a bubble: how high, how much it rocks and how fast, and the damage of its fall. A robot of ice takes a hit as many times as strong, and the share of the cold that leaves it in a second.
Robot.bubble = {height = 1.5, rock = 0.22, speed = 2.6, fall = 2, room = 1.12}
Robot.ice = {factor = 3, thaw = 0.35, color = '#BFE8FF'}

function Robot:init(city, kind)
    self.city = city
    self.kind = kind
    self.values = config.robots.kinds[kind]
    self.model = assets.load(self.values.model)
    self.node = self.model:instantiate(city.tree, {name = kind, visible = false})
    self.shell = self.node:find('Body Mesh'):component('mesh3d')
    Robot.looks[kind] = Robot.looks[kind] or Robot.newLooks(self.model)
    self.animator = animation3d.animator(self.node:component('animator3d'))
    self.animator.clip = 'idle'
    self.alive = false
    self.tree = ai.newBehaviorTree(self:plan(), {})
end

-- The materials of a model in each mood, which differ in the eye alone.
function Robot.newLooks(model)
    local looks = {}
    for mood, color in pairs(Robot.eyes) do
        looks[mood] = model:meshMaterials(1)
        looks[mood][model:findMaterialSlot(1, 'eye')] = graphics3d.newMaterial({baseColor = '#2A2A3A', roughness = 0.4, emissiveColor = color, emissiveStrength = 1.6})
    end

    -- A robot of ice is one clear blue all over, whose paint only tints it.
    looks.ice = model:meshMaterials(1)
    for slot in ipairs(looks.ice) do
        looks.ice[slot] = graphics3d.newMaterial({baseColor = Robot.ice.color, roughness = 0.12, emissiveColor = '#3F9FDC', emissiveStrength = 0.35})
    end
    return looks
end

function Robot:setMood(mood)
    if self.mood ~= mood then
        self.mood = mood
        graphics3d.setMesh(self.shell, self.model.meshes[1], Robot.looks[self.kind][mood])
    end
end

-- What the robot does, the most urgent first. Every branch but the attack answers at once, so the robot changes its mind with every thought.
function Robot:plan()
    return ai.selector({
        ai.sequence({ai.condition(function() return self:isAfraid() end), ai.action(function() return self:flee() end)}),
        ai.sequence({ai.condition(function() return self:canStrike() end), ai.action(function(_, dt) return self:strike(dt) end)}),
        ai.sequence({ai.condition(function() return self:seesPlayer() end), ai.action(function() return self:chase() end)}),
        ai.sequence({ai.condition(function() return self.clue ~= nil end), ai.action(function(_, dt) return self:investigate(dt) end)}),
        ai.action(function(_, dt) return self:patrol(dt) end),
    })
end

-- Starts to walk at a place of the navigation mesh. The points are the corners of its patrol, and the table `task` belongs to the mission that called it.
function Robot:appear(place, points, task)
    self.alive = true
    self.health = self.values.health
    self.position = place
    self.angle = math.random() * 2 * math.pi
    self.points = points
    self.corner = 1
    self.task = task
    self.clue = nil
    self:setMood('patrol')
    self.wait, self.stun, self.think, self.afraid, self.unseen = 0, 0, math.random() * Robot.thinkTime, 0, 0
    self.striking = nil
    self.push = nil
    self.held = nil
    self.falls = false
    self.lift, self.drop, self.cold = 0, 0, 0
    self.tree:reset()
    self.node.visible = true
    self.agent = self.city.paths.crowd:addAgent({position = place, radius = self.values.radius, height = self.values.height, maxSpeed = self.values.speed, maxAcceleration = 12, separation = true, separationWeight = 3})
    self:buildBody()
end

function Robot:buildBody()
    local values = self.values
    local middle = m.vec3(0, values.height / 2, 0)
    self.body = self.city.physics:addBody({
        type = 'kinematic',
        shape = physics3d.newCompound({{shape = physics3d.newCapsule(math.max(values.height, values.radius * 2 + 0.05), values.radius), position = middle}}),
        position = self.position,
        category = 'robots',
        mask = {'player', 'props', 'bolts'},
    })
    self.body.data = {robot = self}
    self.memory = ai.newPerception({forgetAfter = config.robots.forget})
    self.body:addSight({perception = self.memory, angle = math.rad(130), range = values.sight, loseRange = values.sight * 1.3, eye = middle * 1.5, forward = m.vec3(0, 0, 1), mask = 'player', occluders = 'world'})
    self.body:addHearing({perception = self.memory, range = 40, occlusion = 0.5, occluders = 'world'})
    self.memory:on('perceived', function(record) self:notice(record) end)
    self.memory:on('lost', function(record) self.clue = record.position end)
end

-- What the senses report. A noise that is no sight becomes a clue to look into.
function Robot:notice(record)
    if record.sense == 'sight' then
        if self.mood ~= 'chase' and self.city.player:isAlive() then
            sound.play('alert', self.position)
        end
    elseif not self:seesPlayer() then
        self.clue = record.position
    end
end

function Robot:seesPlayer()
    local player = self.city.player
    if not player:isAlive() or self.city.triumph or player.swimming then
        return false
    end
    for _, record in ipairs(self.memory:records()) do
        if record.sensed then
            return true
        end
    end
    return false
end

function Robot:isAfraid()
    return self.afraid > 0
end

function Robot:isAttacking()
    return self.alive and not self.held and self.mood == 'chase'
end

function Robot:distanceToPlayer()
    local player = self.city.player
    if player.car then
        return player.car:distanceTo(self.position)
    end
    return self.position:distance(player.position)
end

function Robot:canStrike()
    return self.striking ~= nil or (self:seesPlayer() and not self:isWaiting() and self:distanceToPlayer() < self.values.reach)
end

-- Whether the robot stands near the mechanic, outside of the picture, and still gives time to turn around.
function Robot:isWaiting()
    return self.unseen > 0 and self.unseen < Robot.courtesy.seconds
end

-- Counts the seconds that the robot spends near the mechanic without being in the picture. One approach has one wait, which ends as soon as the picture shows the robot.
function Robot:hide(dt)
    local distance = self:distanceToPlayer()
    if distance > Robot.courtesy.away then
        self.unseen = 0
        return
    end
    if self.unseen == 0 and distance > Robot.courtesy.distance then
        return
    end
    local middle = self:middle()
    self.unseen = self.city.view:shows(middle) and Robot.courtesy.seconds or self.unseen + dt
end

function Robot:go(target, speed)
    self.city.paths.crowd:setTarget(self.agent, target)
    self:setSpeed(speed)
end

function Robot:setSpeed(speed)
    if self.topSpeed ~= speed then
        self.topSpeed = speed
        self.city.paths.crowd:setAgent(self.agent, {maxSpeed = speed})
    end
end

function Robot:halt()
    self.city.paths.crowd:clearTarget(self.agent)
end

function Robot:flee()
    self:setMood('flee')
    local from = self.city.player.position
    local away = m.vec3(self.position.x - from.x, 0, self.position.z - from.z)
    if self.afraid > Robot.fleeTime - Robot.thinkTime * 1.5 or not self.refuge or self.position:distance(self.refuge) < Robot.arrival then
        local way = away:length() > 0.1 and away:normalized() or m.vec3(1, 0, 0)
        self.refuge = self.city.paths:near(self.position + way * Robot.fleeReach, 12) or self.position
    end
    self:go(self.refuge, self.values.chase * 1.1)
    return 'success'
end

function Robot:chase()
    self:setMood('chase')
    self.clue = self.city.player.position
    if self:isWaiting() then
        self:halt()
    else
        self:go(self.city.player.position, self.values.chase)
    end
    return 'success'
end

-- Goes to where something was heard or last seen, and looks around there for a moment.
function Robot:investigate(dt)
    self:setMood('search')
    self:go(self.clue, self.values.speed * 1.4)
    if self.position:distance(self.clue) < Robot.arrival or self.city.paths.crowd:velocity(self.agent):length() < 0.2 then
        self.wait = self.wait + dt
        if self.wait > Robot.lookTime then
            self.wait = 0
            self.clue = nil
        end
    end
    return 'success'
end

-- Walks from corner to corner of its patrol.
function Robot:patrol(dt)
    self:setMood('patrol')
    local goal = m.vec3(self.points[self.corner][1], self.position.y, self.points[self.corner][2])
    self.wait = self.wait + dt
    if self.position:distance(goal) < Robot.arrival or self.wait > 14 then
        self.wait = 0
        self.corner = self.corner % #self.points + 1
    end
    self:go(goal, self.values.speed)
    return 'success'
end

-- Winds up, strikes what still stands in its reach and rests a moment.
function Robot:strike(dt)
    self:setMood('chase')
    if not self.striking then
        self.striking = {time = 0}
        self:halt()
        self.animator.loop = 'once'
        self.animator:crossfade('attack', {seconds = 0.08})
    end
    local striking = self.striking
    striking.time = striking.time + dt
    if not striking.done and striking.time >= self.values.windUp then
        striking.done = true
        if self:distanceToPlayer() < self.values.reach + 0.4 then
            self.city:hurtPlayer(self)
        end
    end
    if striking.time < self.values.windUp + self.values.recover then
        return 'running'
    end
    self.striking = nil
    return 'success'
end

-- The middle of the robot, which hangs higher in a bubble.
function Robot:middle()
    return self.position + m.vec3(0, self.lift + self.values.height * 0.55, 0)
end

-- Catches the robot in a bubble for some seconds, and returns whether it did, since a robot of ice or in a bubble takes no other one.
function Robot:trap(seconds)
    if not self.alive or self.held then
        return false
    end
    self:hold('bubble', seconds)
    self.held.radius = math.sqrt((self.values.radius * 1.2) ^ 2 + (self.values.height / 2) ^ 2) * Robot.bubble.room
    self.held.instance = self.city.arsenal:newBubble()
    self.animator.loop = 'loop'
    self.animator:crossfade('move', {seconds = 0.1})
    return true
end

-- Cools the robot by a share, which turns to ice for some seconds once it is cold through.
function Robot:chill(share, seconds)
    if self.held or self.falls then
        return
    end
    self.cold = self.cold + share
    if self.cold >= 1 then
        self.cold = 0
        self:hold('ice', seconds)
        self:setMood('ice')
        self.city.effects:freeze(self:middle())
        sound.play('freeze', self.position)
    end
end

-- Takes the robot out of the game for some seconds.
function Robot:hold(kind, seconds)
    self.held = {kind = kind, left = seconds, age = 0}
    self.striking = nil
    self.push = nil
    self.falls = false
    self.tree:reset()
    self:halt()
end

-- Lets the robot go, which falls out of its bubble or shakes off its ice.
function Robot:letGo()
    local held = self.held
    self.held = nil
    if held.kind == 'bubble' then
        self.city.world:remove(held.instance)
        self.city.effects:pop(self:middle())
        sound.play('pop', self.position)
        self.drop = 0
        self.falls = true
    else
        self.city.effects:shatter(self:middle())
        sound.play('shatter', self.position)
        self:setMood('search')
    end
end

-- Hangs the robot in its bubble or stands it still in its ice, until its time ends.
function Robot:updateHeld(dt)
    local held = self.held
    held.age = held.age + dt
    held.left = held.left - dt
    self.speed = 0
    if held.kind == 'ice' then
        self.animator.speed = 0
        self.node.position = self.position
    else
        local bubble = Robot.bubble
        self.animator.speed = 1.6
        self.lift = m.lerp(self.lift, bubble.height + math.sin(held.age * bubble.speed) * 0.12, m.dampFactor(3, dt))
        self.node.position = self.position + m.vec3(0, self.lift, 0)
        self.node.rotation = m.fromAxisAngle(m.up(), self.angle + held.age * 0.7) * m.fromAxisAngle(m.vec3(1, 0, 0), math.sin(held.age * bubble.speed * 0.8) * bubble.rock)
        held.instance.transform = m.compose(self.position + m.vec3(0, self.lift + self.values.height * 0.42, 0), nil, Bubble.wobbling(held.age, held.radius * m.lerp(0.3, 1, m.smoothstep(0, 0.25, held.age))))
    end
    if held.left <= 0 then
        self:letGo()
    end
end

-- Lets the robot fall back to the ground, where the fall hurts it.
function Robot:fall(dt)
    self.drop = self.drop + 9.81 * dt
    self.lift = math.max(0, self.lift - self.drop * dt)
    if self.lift == 0 then
        self.falls = false
        self.city.effects:dust(self.position)
        self:hurt(Robot.bubble.fall, m.vec3(0, 1, 0))
    end
end

-- Takes a hit of `damage` that came along a direction. Ice breaks with the first one, which counts more, and a bubble pops.
function Robot:hurt(damage, direction)
    if not self.alive then
        return
    end
    if self.held then
        damage = self.held.kind == 'ice' and damage * Robot.ice.factor or damage
        self:letGo()
    end
    self.health = self.health - damage
    self.push = m.vec3(direction.x, 0, direction.z) * 5
    self.stun = Robot.stunTime
    self.striking = nil
    self.tree:reset()
    self.clue = self.city.player.position
    local chest = self:middle()
    self.city.effects:sparks(chest)
    sound.play('clang', chest)
    if self.health <= 0 then
        self.city:breakRobot(self, chest)
        return
    end
    self.animator.loop = 'once'
    self.animator:crossfade('hit', {seconds = 0.05})
    if self.values.coward or self.health == 1 and self.kind ~= 'lifter' then
        self.afraid = Robot.fleeTime
        self.refuge = nil
    end
end

function Robot:vanish()
    if not self.alive then
        return
    end
    self.alive = false
    if self.held and self.held.instance then
        self.city.world:remove(self.held.instance)
    end
    self.held = nil
    self.falls = false
    self.node.visible = false
    self.city.paths.crowd:removeAgent(self.agent)
    self.agent = nil
    self.topSpeed = nil
    self.memory:clear()
    self.body:destroy()
end

function Robot:update(dt)
    self.position = self.city.paths:placeOf(self.agent)
    self.afraid = math.max(0, self.afraid - dt)
    self.stun = math.max(0, self.stun - dt)
    self.cold = math.max(0, self.cold - Robot.ice.thaw * dt)
    if self.held then
        self:updateHeld(dt)
        return
    end
    if self.falls then
        self:fall(dt)
    end
    if not self.alive then
        return
    end
    self:hide(dt)
    if self.stun > 0 or self.falls then
        self:halt()
    else
        self.think = self.think + dt
        if self.think >= Robot.thinkTime then
            self.tree:tick(self.think)
            self.think = 0
        end
    end
    if not self.alive then
        return
    end
    self:slide(dt)
    self:turn(dt)
    self:animate()
    self.node.position = self.position + m.vec3(0, self.lift, 0)
    self.node.rotation = m.fromAxisAngle(m.up(), self.angle)
end

-- Slides a robot that was hit back over the ground.
function Robot:slide(dt)
    if not self.push then
        return
    end
    self.push = self.push * (1 - m.dampFactor(8, dt))
    local moved = self.city.paths.mesh:moveAlongSurface(self.position, self.position + self.push * dt)
    if moved then
        self.position = self.city.paths:onGround(moved.position)
        self.city.paths.crowd:setPosition(self.agent, self.position)
    end
    if self.push:length() < 0.2 then
        self.push = nil
    end
end

function Robot:turn(dt)
    local velocity = self.city.paths.crowd:velocity(self.agent)
    self.speed = velocity:length()
    local target
    if self.striking then
        local player = self.city.player.position
        target = math.atan(player.x - self.position.x, player.z - self.position.z)
    elseif self.speed > 0.3 then
        target = math.atan(velocity.x, velocity.z)
    end
    if target then
        self.angle = self.angle + m.wrapAngle(target - self.angle) * m.dampFactor(9, dt)
    end
end

function Robot:animate()
    local animator = self.animator
    if self.striking or self.stun > 0 or self.falls then
        animator.speed = 1
        return
    end
    local clip = self.speed > 0.3 and 'move' or 'idle'
    if animator.clip ~= clip then
        animator.loop = 'loop'
        animator:crossfade(clip, {seconds = 0.14})
    end
    animator.speed = clip == 'move' and math.max(0.6, self.speed / self.values.speed) or 1
end

-- Moves the body of the robot with it, before the physics take a step.
function Robot:step(step)
    self.body:moveTo(self.position + m.vec3(0, self.lift, 0), m.fromAxisAngle(m.up(), self.angle), step)
end

return Robot
