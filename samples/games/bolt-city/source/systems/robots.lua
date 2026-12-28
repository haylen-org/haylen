-- The robots of the city: which of their posts are manned around the player, and the ones that a mission calls.
local haylen = require('haylen')
local m = require('haylen.math')

local Districts = require('world.districts')
local Robot = require('entities.robot')
local config = require('config')

local Robots = haylen.class('Robots')

-- The seconds between two looks at the posts.
Robots.look = 0.6

function Robots:init(city)
    self.city = city
    self.robots = {}
    self.posts = {}
    for index, patrol in ipairs(city.districts.map.patrols) do
        local first = patrol.points[1]
        local place = m.vec3(first[1], 0.15, first[2])
        self.posts[index] = {kind = patrol.kind, points = patrol.points, place = place, district = Districts.at(place), rest = 0}
    end
    self.wait = 0
    self.beaten = 0
end

-- Clears the streets after a faint.
function Robots:restart()
    for _, robot in ipairs(self.robots) do
        self:remove(robot)
    end
    for _, post in ipairs(self.posts) do
        post.rest = 0
    end
end

function Robots:remove(robot)
    if robot.post then
        robot.post.robot = nil
        robot.post = nil
    end
    robot:vanish()
end

-- A hidden robot of a kind, or a new one.
function Robots:take(kind)
    for _, robot in ipairs(self.robots) do
        if not robot.alive and robot.kind == kind then
            return robot
        end
    end
    local robot = Robot(self.city, kind)
    self.robots[#self.robots + 1] = robot
    return robot
end

function Robots:count()
    local count = 0
    for _, robot in ipairs(self.robots) do
        if robot.alive then
            count = count + 1
        end
    end
    return count
end

function Robots:anyAttacks()
    for _, robot in ipairs(self.robots) do
        if robot:isAttacking() then
            return true
        end
    end
    return false
end

-- Calls a robot for a mission to a place, around which it patrols.
function Robots:call(kind, center, task)
    local paths = self.city.paths
    local place = paths:randomWalk(center, 5, 16) or paths:near(center, 12)
    local points = {}
    for index = 1, 4 do
        local angle = index / 4 * 2 * math.pi
        points[index] = {center.x + math.cos(angle) * 9, center.z + math.sin(angle) * 9}
    end
    local robot = self:take(kind)
    robot:appear(place, points, task)
    self.city.effects:burst(place + m.vec3(0, 0.6, 0))
    return robot
end

-- Sends the robots of a mission away.
function Robots:dismiss(task)
    for _, robot in ipairs(self.robots) do
        if robot.alive and robot.task == task then
            self:remove(robot)
        end
    end
end

-- Mans the posts near the player and leaves those that are far or whose district is calm again.
function Robots:manPosts()
    local player = self.city.player.position
    for _, robot in ipairs(self.robots) do
        if robot.alive and robot.position:distance(player) > config.robots.gone then
            self:remove(robot)
        end
    end
    local room = config.robots.most - self:count()
    for _, post in ipairs(self.posts) do
        local distance = post.place:distance(player)
        if room > 0 and not post.robot and post.rest <= 0 and distance > config.robots.near and distance < config.robots.far and not self.city.missions:isCalm(post.district) then
            local place = self.city.paths:near(post.place, 4)
            if place then
                local robot = self:take(post.kind)
                robot:appear(place, post.points)
                robot.post = post
                post.robot = robot
                room = room - 1
            end
        end
    end
end

-- Lets a beaten robot go. Its post stays empty for a while.
function Robots:finish(robot)
    self.beaten = self.beaten + 1
    if robot.post then
        robot.post.rest = config.robots.respawn
    end
    self:remove(robot)
end

-- Sends the robots of a district away once its relay works again.
function Robots:calm(district)
    for _, robot in ipairs(self.robots) do
        if robot.alive and Districts.at(robot.position) == district then
            self.city.effects:breakdown(robot.position + m.vec3(0, 0.6, 0))
            self:remove(robot)
        end
    end
end

function Robots:update(dt)
    for _, post in ipairs(self.posts) do
        post.rest = math.max(0, post.rest - dt)
    end
    self.wait = self.wait - dt
    if self.wait <= 0 then
        self.wait = Robots.look
        self:manPosts()
    end
    for _, robot in ipairs(self.robots) do
        if robot.alive then
            robot:update(dt)
        end
    end
    self:ram()
end

-- What the car of the mechanic does to the robots before it: a fast one throws them off, and a slow one pushes them aside.
function Robots:ram()
    local car = self.city.player.car
    if not car then
        return
    end
    for _, robot in ipairs(self.robots) do
        if robot.alive and robot.stun <= 0 and robot.lift < 0.6 and car:distanceTo(robot.position) < robot.values.radius then
            local away = m.vec3(robot.position.x - car.position.x, 0, robot.position.z - car.position.z):normalized()
            if car.speed > 4 then
                car.body:applyImpulse(car.body.linearVelocity * (-0.12 * car.body.mass))
                robot:hurt(math.ceil(car.speed / 4), (away + car.body.linearVelocity * 0.1):normalized())
            else
                robot.push = away * 3
            end
        end
    end
end

function Robots:step(step)
    for _, robot in ipairs(self.robots) do
        if robot.alive then
            robot:step(step)
        end
    end
end

return Robots
