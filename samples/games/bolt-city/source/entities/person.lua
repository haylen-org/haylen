-- Somebody who lives in the city: strolls over the sidewalks, stops to look around, and runs away from shots, robots and cars that come too fast.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local config = require('config')
local sound = require('systems.sound')

local Person = haylen.class('Person')

Person.up = m.up()
Person.height = 1.5
Person.radius = 0.3

-- How long somebody runs after a fright and then crouches, and how far a run goes.
Person.fleeTime = {3.5, 6}
Person.cowerTime = 3
Person.fleeReach = 24

-- The meters that somebody walks between two looks at the ground.
Person.pace = 0.35

function Person:init(city, model)
    self.city = city
    self.node = assets.load('models/people/' .. model .. '.glb'):instantiate(city.tree, {name = 'person', visible = false})
    self.animator = animation3d.animator(self.node:component('animator3d'))
    self.animator.clip = 'idle'
    self.shape = physics3d.newCompound({{shape = physics3d.newCapsule(Person.height, Person.radius), position = {0, Person.height / 2, 0}}})
    self.alive = false
end

function Person:appear(place)
    self.alive = true
    self.position = place
    self.angle = math.random() * 2 * math.pi
    self.state = 'idle'
    self.time = math.random() * 3
    self.speed = 0
    self.push = nil
    self.grounded = nil
    self.agent = self.city.paths.crowd:addAgent({position = place, radius = Person.radius, height = Person.height, maxSpeed = config.people.walk, maxAcceleration = 9, separation = true, separationWeight = 2, filter = self.city.paths.careful})
    self.node.visible = true
    self.body = self.city.physics:addBody({type = 'kinematic', shape = self.shape, position = place, category = 'people', mask = {'player', 'bolts'}})
    self.body.data = {person = self}
end

-- Stands still at a place, such as a citizen who waits with a task, and looks along an angle.
function Person:stand(place, angle)
    self:appear(place)
    self.city.paths.crowd:removeAgent(self.agent)
    self.agent = nil
    self.state = 'waiting'
    self.body.mask = {'player', 'bolts', 'cars'}
    self.angle = angle
end

function Person:vanish()
    if not self.alive then
        return
    end
    self.alive = false
    self.node.visible = false
    if self.agent then
        self.city.paths.crowd:removeAgent(self.agent)
        self.agent = nil
    end
    self.body:destroy()
end

function Person:setSpeed(speed)
    self.city.paths.crowd:setAgent(self.agent, {maxSpeed = speed})
end

-- Runs away from a point that frightens.
function Person:startle(from)
    if self.state == 'waiting' then
        self.fright = Person.cowerTime
        return
    end
    if self.state ~= 'fleeing' then
        sound.play('gasp', self.position)
    end
    local away = m.vec3(self.position.x - from.x, 0, self.position.z - from.z)
    away = away:length() > 0.1 and away:normalized() or m.vec3(math.sin(self.angle), 0, math.cos(self.angle))
    local refuge = self.city.paths:near(self.position + away * Person.fleeReach, 10)
    self.state = refuge and 'fleeing' or 'cowering'
    self.time = refuge and m.lerp(Person.fleeTime[1], Person.fleeTime[2], math.random()) or Person.cowerTime
    if refuge then
        self:setSpeed(config.people.flee)
        self.city.paths.crowd:setTarget(self.agent, refuge)
    else
        self.city.paths.crowd:clearTarget(self.agent)
    end
end

-- Leaps out of the way of a car, along the ground.
function Person:dodge(direction, speed)
    self.push = direction * speed
end

function Person:stroll()
    local goal = self.city.paths:randomWalk(self.position, 12, 45)
    if goal then
        self.state = 'strolling'
        self.time = 40
        self:setSpeed(config.people.walk)
        self.city.paths.crowd:setTarget(self.agent, goal)
        self.goal = goal
    else
        self:pause()
    end
end

function Person:pause()
    self.state = 'idle'
    self.time = 1.5 + math.random() * 5
    self.greets = math.random() < 0.3
    self.city.paths.crowd:clearTarget(self.agent)
end

function Person:update(dt)
    if self.agent then
        self:live(dt)
    end
    self:turn(dt)
    self:animate(dt)
    self:place()
end

-- Moves the model to where somebody went, and leaves it alone while nothing changed.
function Person:place()
    if self.placed == self.position and self.faced == self.angle then
        return
    end
    self.node.position = self.position
    if self.faced ~= self.angle then
        self.rotation = m.fromAxisAngle(Person.up, self.angle)
        self.node.rotation = self.rotation
    end
    self.placed, self.faced = self.position, self.angle
end

function Person:live(dt)
    self:walk()
    self.time = self.time - dt
    if self.state == 'strolling' and self.position:distance(self.goal) < 1.2 then
        self:pause()
    elseif self.time <= 0 then
        if self.state == 'idle' then
            self:stroll()
        elseif self.state == 'fleeing' and math.random() < 0.6 then
            self.state = 'cowering'
            self.time = Person.cowerTime
            self.city.paths.crowd:clearTarget(self.agent)
        else
            self:pause()
        end
    end
    if self.push then
        self:slide(dt)
    end
end

-- Follows the agent of the crowd. The ground under somebody who walks changes little, so a new look at it waits for a few steps, and somebody who stands needs none.
function Person:walk()
    local place = self.city.paths.crowd:position(self.agent)
    local grounded = self.grounded
    if not grounded or math.abs(place.x - grounded.x) + math.abs(place.z - grounded.z) > Person.pace then
        grounded = self.city.paths:onGround(place)
        self.grounded = grounded
    end
    if place.x ~= self.position.x or place.z ~= self.position.z or math.abs(self.position.y - grounded.y) > 0.01 then
        self.position = m.vec3(place.x, m.lerp(self.position.y, grounded.y, 0.3), place.z)
    end
end

function Person:slide(dt)
    self.push = self.push * (1 - m.dampFactor(7, dt))
    local moved = self.city.paths.mesh:moveAlongSurface(self.position, self.position + self.push * dt)
    if moved then
        self.position = self.city.paths:onGround(moved.position)
        self.city.paths.crowd:setPosition(self.agent, self.position)
    end
    if self.push:length() < 0.3 then
        self.push = nil
    end
end

function Person:turn(dt)
    if not self.agent then
        return
    end
    local velocity = self.city.paths.crowd:velocity(self.agent)
    self.speed = velocity:length()
    if self.speed > 0.2 then
        self.angle = self.angle + m.wrapAngle(math.atan(velocity.x, velocity.z) - self.angle) * m.dampFactor(8, dt)
    end
end

function Person:animate(dt)
    self.fright = math.max(0, (self.fright or 0) - dt)
    local clip, speed = 'idle', 1
    if self.state == 'cowering' or self.fright > 0 then
        clip = 'cower'
    elseif self.state == 'waiting' then
        clip = self.calls and 'wave' or 'idle'
    elseif self.speed > 2.4 then
        clip, speed = 'run', self.speed / config.people.flee
    elseif self.speed > 0.2 then
        clip, speed = 'walk', self.speed / config.people.walk
    elseif self.greets then
        clip = 'wave'
    end
    local animator = self.animator
    if animator.clip ~= clip then
        animator:crossfade(clip, {seconds = 0.18})
    end
    animator.speed = speed
end

function Person:step(step)
    if self.stepped == self.position and self.stepFaced == self.angle and self.still then
        return
    end
    self.still = self.stepped == self.position and self.stepFaced == self.angle
    self.stepped, self.stepFaced = self.position, self.angle
    self.body:moveTo(self.position, self.rotation or m.fromAxisAngle(Person.up, self.angle), step)
end

return Person
