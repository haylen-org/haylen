-- The city as a whole: it builds the districts and everyone in them, moves them from frame to frame and holds the rules of the game.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')

local Arsenal = require('systems.arsenal')
local Car = require('entities.car')
local Clock = require('systems.clock')
local Crowns = require('world.crowns')
local Debris = require('systems.debris')
local Districts = require('world.districts')
local Effects = require('systems.effects')
local Lights = require('world.lights')
local Mechanic = require('entities.mechanic')
local Missions = require('systems.missions')
local Paths = require('systems.paths')
local People = require('systems.people')
local Rain = require('world.rain')
local Robots = require('systems.robots')
local Saves = require('systems.saves')
local Sea = require('world.sea')
local Signals = require('world.signals')
local Sky = require('world.sky')
local Traffic = require('systems.traffic')
local View = require('systems.view')
local Weapon = require('weapons.weapon')
local Weather = require('systems.weather')
local config = require('config')
local preferences = require('systems.preferences')
local sound = require('systems.sound')

local City = haylen.class('City')

-- The meters that a muzzle keeps from what stands before it.
City.muzzleRoom = 0.05

-- The seconds of a faint: the picture darkens, a neighbor carries the mechanic to the kiosk and the picture comes back.
City.faintTime = 3.4
City.carryTime = 1.7

-- The seconds between the last relay and the ending.
City.triumphTime = 5

-- The seconds between two saves of a game that goes on.
City.saveTime = 45

-- Takes the saved game, or the place where a new one starts, which is the kiosk without one.
function City:init(nodesWorld, saved, owner, start)
    self.owner = owner
    self.saved = saved
    self.start = start or config.start
    self.world = graphics3d.renderWorld(nodesWorld)
    self.tree = nodes3d.tree(nodesWorld)
    self.physics = physics3d.world(nodesWorld)
    self.nodesWorld = nodesWorld
    self.clock = Clock()
    self.weather = Weather()
    self.cars = {}
    self.repair = 0
end

-- Builds everything over several frames, inside the load of the scene, and tells the share that is done.
function City:loadAsync(progress)
    local saved = self.saved
    self.sky = Sky(self.world)
    self.rain = Rain(self.world)
    self.effects = Effects(self.world, self.physics)
    self.districts = Districts(self.nodesWorld, self.owner, saved and saved.districts)
    self.sea = Sea(self.world, self.physics, self.districts.map.pond)
    self.districts:loadAsync(self:startPoint(), self.owner, function(share) progress(share * 0.55) end)

    self.paths = Paths(self.districts.map, self.physics)
    self.paths:bakeAsync(self.owner)
    progress(0.8)

    self.lights = Lights(self.districts)
    self.crowns = Crowns(self.districts)
    self.signals = Signals(self.districts)
    self.debris = Debris(self.world, self.physics)
    self.arsenal = Arsenal(self)
    self.player = Mechanic(self)
    self:parkCars()
    self.view = View(self)
    self.robots = Robots(self)
    self.people = People(self)
    self.traffic = Traffic(self)
    self.missions = Missions(self, saved and saved.story)
    self.weather:reset(self.missions:repaired() / #config.districts)
    self:restore(saved)
    self.physics:on('contactBegin', function(contact) Weapon.touch(contact.first, contact.second) end, {owner = self.owner})
    progress(0.9)

    self:setDetail(preferences.get('detail') == 'rich')
    self:move(0)
    self.view:drift(0)
    self:show(0)
    graphics3d.prepareAsync(self.world, self.view.camera, {owner = self.owner}):await()
    progress(1)
end

function City:startPoint()
    local saved = self.saved
    if saved then
        return m.vec3(table.unpack(saved.place))
    end
    return m.vec3(self.start.x, self.start.y or 0.2, self.start.z)
end

function City:parkCars()
    self.van = Car(self, 'van', config.van)
    self.cars[1] = self.van
    for _, place in ipairs(config.parked) do
        self.cars[#self.cars + 1] = Car(self, place.kind, place)
    end
end

-- Puts everybody where the saved game left them.
function City:restore(saved)
    if not saved then
        return
    end
    self.clock.hour = saved.hour
    for index, car in ipairs(self.cars) do
        car:load(saved.cars[index])
    end
    self.player.hearts = saved.hearts
    self.robots.beaten = saved.beaten
    self.arsenal:take(saved.weapon)
    self.player:wakeAt(saved.place[1], saved.place[2] + 0.1, saved.place[3], saved.angle)
end

-- Saves the game: on foot where the mechanic stands, and in a car beside its door.
function City:save()
    local player = self.player
    if not player:isAlive() or self.faint then
        return
    end
    local place = player.car and player.car:doorPlace() or player.position
    if player.swimming then
        place = self.missions:mark(Districts.at(place), 'square')
    end
    local cars = {}
    for index, car in ipairs(self.cars) do
        cars[index] = car:save()
    end
    self.untilSave = City.saveTime
    Saves.write({
        story = self.missions:save(),
        place = {place.x, place.y, place.z},
        angle = player.angle,
        hearts = player.hearts,
        weapon = self.arsenal.index,
        beaten = self.robots.beaten,
        cars = cars,
        hour = self.clock.hour,
        districts = self.districts:overrides(),
    }, self.owner)
end

-- Applies the rich or the plain picture to every part that has both.
function City:setDetail(rich)
    self.rich = rich
    for _, part in ipairs({self.view, self.sky, self.sea, self.lights, self.effects, self.people, self.traffic}) do
        part:setDetail(rich)
    end
end

function City:notify(key)
    if self.onNotice then
        self.onNotice(key)
    end
end

-- The noise of a shot or of a burst: robots look for its place, and people run from it.
function City:noise(place, range)
    self.physics:reportNoise(place, {range = range, loudness = 1})
    self.people:hear(place, range * 0.5)
end

-- A charged bolt, a rocket or a machine bursts: it hurts robots by at most `damage`, throws what is loose and breaks what is wooden.
function City:burst(place, damage)
    local values = config.burst
    damage = damage or values.damage
    self.effects:burst(place)
    sound.play('burst', place)
    self:noise(place, values.noise)
    for _, robot in ipairs(self.robots.robots) do
        local chest = robot.alive and robot:middle()
        local distance = chest and chest:distance(place)
        if distance and distance < values.radius then
            robot:hurt(math.ceil(damage * (1 - distance / values.radius * 0.6)), chest - place)
        end
    end
    local runaway = self.missions.runaway
    if runaway and runaway.alive and runaway.position:distance(place) < values.radius then
        runaway:hurt(2)
    end
    local thrown = self.physics:explode({center = place, radius = values.radius, impulse = values.impulse, falloff = 'linear', mask = {'props', 'cars', 'bolts'}})
    self:breakWood(place, thrown)
    self.view:knock(0.5 * m.saturate(1 - place:distance(self.player.position) / 25))
end

-- The crates and the barrels nearest to a burst fall to pieces.
function City:breakWood(place, thrown)
    for _, hit in ipairs(thrown) do
        local node = physics3d.node(hit.body)
        if node and node.worldPosition:distance(place) < config.burst.radius * 0.5 then
            sound.play('crunch', hit.point)
            self.debris:shatter(node, place)
        end
    end
end

-- Lets a robot fall to pieces.
function City:breakRobot(robot, place)
    self.effects:breakdown(place)
    self.debris:scatter(place, robot.kind == 'lifter' and 14 or 9, 5, self.view.camera.position)
    sound.play('breakdown', place)
    self.robots:finish(robot)
    self.missions:robotBeaten(robot)
end

-- A robot strikes the mechanic, or the car around the mechanic, which only shakes.
function City:hurtPlayer(robot)
    local player = self.player
    if player.car then
        local away = (player.car.position - robot.position):normalized()
        player.car.body:applyImpulse(away * (player.car.body.mass * 1.4))
        sound.play('bump', robot.position)
        self.view:knock(0.4)
        return
    end
    if self.triumph or not player:hurt(robot.position, robot.values.throw) then
        return
    end
    self.arsenal:release()
    self.view:knock(0.6)
    self.effects:sparks(player.position + m.vec3(0, 0.9, 0))
    if not player:isAlive() then
        self.faint = 0
    end
end

-- How dark a faint makes the picture, from 0 to 1.
function City:veil()
    if not self.faint then
        return 0
    end
    local carry = City.carryTime
    return self.faint < carry and m.smoothstep(0.4, carry - 0.1, self.faint) or 1 - m.smoothstep(carry + 0.2, City.faintTime, self.faint)
end

-- Carries a mechanic who fainted to the square of the district and starts the task again.
function City:updateFaint(dt)
    if not self.faint then
        return
    end
    local before = self.faint
    self.faint = before + dt
    if before < City.carryTime and self.faint >= City.carryTime then
        local district = Districts.at(self.player.position)
        local place = self.missions:mark(district, 'kiosk') + m.vec3(-4.5, 0.05, 7)
        if self.missions.stage == 'task' then
            self.missions:fail()
        end
        self.robots:restart()
        self.arsenal:restart()
        self.player:restart()
        self.player:wakeAt(place.x, place.y, place.z, 2.7)
        self.view:startBehind()
        self:notify('carried')
    elseif self.faint >= City.faintTime then
        self.faint = nil
    end
end

-- What the action button does at this moment, `talk`, `repair`, `drive`, `upright` or `leave`, with the thing it acts on, or `nil`.
function City:findAct()
    local player = self.player
    if not player:isAlive() or self.faint or self.triumph then
        return nil
    end
    if player.car then
        if player.car:isStuck() then
            return 'upright', player.car
        end
        return player.car.speed < 4 and 'leave' or nil, player.car
    end
    local story, thing = self.missions:findAct()
    if story then
        return story, thing
    end
    local nearest, reach = nil, config.player.reach
    for _, car in ipairs(self.cars) do
        local distance = car:distanceTo(player.position)
        if distance < reach then
            nearest, reach = car, distance
        end
    end
    if nearest then
        return 'drive', nearest
    end
end

function City:act()
    local action, thing = self:findAct()
    if action == 'talk' then
        self.missions:begin()
    elseif action == 'drive' then
        self:board(thing)
    elseif action == 'leave' then
        self:leaveCar()
    elseif action == 'upright' then
        thing:upright()
    end
end

function City:board(car)
    self.arsenal:release()
    self.player:board(car)
    car:setDriven(true)
    sound.play('door', car.position)
end

function City:leaveCar()
    local car = self.player.car
    local forward = car:forward()
    self.player:leaveCar(car:doorPlace(), math.atan(forward.x, forward.z))
    car:setDriven(false)
    sound.play('door', car.position)
end

-- Repairs the relay while the action is held, and loses the work slowly when it is let go.
function City:updateRepair(dt, held)
    local player = self.player
    local action, relay = self:findAct()
    local works = action == 'repair' and held
    if works ~= player.repairing then
        player.repairing = works
        player.repairAt = works and relay or nil
        if works then
            self.drill = sound.loop('loops/repair.ogg', {bus = 'sfx', volume = 0.6, position = relay})
        end
    end
    if not works and self.drill then
        sound.stop(self.drill)
        self.drill = nil
    end
    if works then
        self.repair = self.repair + dt / config.tasks.repair
        self.effects:pour('sparks', self, relay + (player.position - relay) * 0.72 + m.vec3(0, 1, 0), 26 * dt)
        if self.repair >= 1 then
            self.repair = 0
            self.missions:finishRepair()
            self:celebrate()
        end
    else
        self.repair = math.max(0, self.repair - dt * 0.12)
    end
end

function City:celebrate()
    self.view:knock(0.35)
    self.player.cheering = true
    self.cheer = 1.8
    if self.missions:isOver() then
        self.triumph = 0
    end
end

function City:updateCheer(dt)
    if self.cheer then
        self.cheer = self.cheer - dt
        if self.cheer <= 0 and not self.triumph then
            self.cheer = nil
            self.player.cheering = false
        end
    end
end

-- Moves what the physics move by one step. The intent holds the direction along the ground, the sprint and the jump of the mechanic, and the gas, the brake, the steering and the hand brake of the car.
function City:step(step, intent)
    local player = self.player
    local still = self.faint or self.triumph or player.repairing or player.cheering
    if still then
        intent = {direction = m.vec3(0, 0, 0), gas = 0, brake = 0, steering = 0, handBrake = true}
    end
    player:step(step, intent)
    if player.car then
        player.car:steer(intent.gas, intent.brake, intent.steering, intent.handBrake)
    end
    self.robots:step(step)
    self.people:step(step)
    self.traffic:step(step)
    self.missions:step(step)
    self.physics:step(step)
end

-- Plays a frame of the game.
function City:update(dt, intent)
    self:updateFaint(dt)
    self:updateCheer(dt)
    self:move(dt)
    self.missions:update(dt)
    self.robots:update(dt)
    if intent.act then
        self:act()
    end
    self:updateRepair(dt, intent.acting)
    self:updateArsenal(dt, intent)
    if intent.horn and self.player.car then
        self.player.car:honk()
        self.people:hear(self.player.car.position, 9)
    end
    self.prompt = self:findAct()
    self:returnCars()
    sound.updateMusic(dt, self.robots:anyAttacks() or self.missions.stage == 'task')
    if self.triumph then
        self.triumph = self.triumph + dt
    end
    self.untilSave = (self.untilSave or City.saveTime) - dt
    if self.untilSave <= 0 then
        self:save()
    end
end

-- Where a shot leaves the launcher for a direction. A robot that stands closer than the launcher is long would have the muzzle inside of it or behind it, so its shot leaves before what stands there.
function City:findMuzzle(direction)
    local muzzle = self.player:muzzleToward(direction)
    local chest = self.player:chest()
    local way = muzzle - chest
    local hit = self.physics:raycast(m.ray3d(chest, way:normalized(), way:length() + City.muzzleRoom), {mask = Weapon.targets})
    return hit and hit.point - way:normalized() * City.muzzleRoom or muzzle
end

-- Lets the player change the weapon and use the one in the hand.
function City:updateArsenal(dt, intent)
    local player = self.player
    if self.faint or self.triumph or not player:canShoot() then
        self.arsenal:release()
        return
    end
    if intent.weapon then
        self.arsenal:select(intent.weapon)
    elseif intent.nextWeapon then
        self.arsenal:cycle(intent.nextWeapon)
    end
    local direction = self.view:aim()
    if intent.aim or intent.fire or intent.firing then
        player:aim(direction, intent.aim and 0.1 or nil)
    end
    if self.arsenal:current():pull(dt, intent.fire, intent.firing, self:findMuzzle(direction), direction) then
        player:kick()
    end
end

-- Takes a car that fell into the water back to where the map parks it.
function City:returnCars()
    for _, car in ipairs(self.cars) do
        if car.position.y < config.sea - 1 then
            if self.player.car == car then
                self.effects:splash(m.vec3(car.position.x, config.sea, car.position.z))
                self.player:leaveCar(car.position + m.vec3(0, 1.8, 0), self.player.angle)
                car:setDriven(false)
            end
            car:moveHome()
        end
    end
end

-- Moves everything that lives by itself, in a game and behind the title.
function City:move(dt)
    self.clock:update(dt)
    local darkness = self.clock:darkness()
    if self.weather:update(dt) then
        sound.play('thunder', nil, 0.9)
    end
    self.districts:update(self.player.position, dt)
    self.signals:update(dt)
    self.paths:step(dt)
    for _, car in ipairs(self.cars) do
        -- A district that is not there has no ground, so a car in it rests until the district comes back.
        car:rest(not self.districts:isLoaded(Districts.at(car.position)))
        car:update(dt, darkness)
    end
    self.traffic:update(dt)
    self.people:update(dt)
    self.player:update(dt)
    self.arsenal:update(dt)
    self.debris:update(dt)
end

-- The share of the day in what the light tints by itself, which a storm dims.
function City:daylight()
    return m.lerp(1, 0.3, self.clock:darkness()) * m.lerp(1, 0.7, self.weather.storm)
end

-- Places what follows the bones and the camera once everything else moved, and shows the surroundings from the eye.
function City:show(dt)
    local darkness = self.clock:darkness()
    local eye = self.view.camera.position
    local light = self:daylight()
    self.player:placeLauncher()
    self.arsenal:show(self.player:muzzle())
    self.sky:update(self.clock.hour, darkness, self.weather.storm, self.weather.flash)
    self.rain:update(self.view.camera.position, self.sky.horizon, self.weather.storm, self.weather.flash, dt)
    self.sea:update(eye, light)
    self.lights:update(dt, math.max(darkness, self.weather.storm * 0.6), eye)
    self.effects:rain(self.view.camera, self.player.position.y, self.weather.storm, dt)
    self.effects:update(dt, light)
end

function City:render()
    graphics3d.render(self.world, self.view.camera, {order = -1})
end

-- Ends the sounds that play on by themselves and lets the districts go, as the scene leaves.
function City:unload()
    for _, car in ipairs(self.cars) do
        car:hush()
    end
    self.traffic:hush()
    self.missions:clean()
    if self.drill then
        sound.stop(self.drill)
    end
    self.districts:unload()
end

return City
