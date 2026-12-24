-- The story of the city: in each district a citizen asks for help, and once the task is done the relay of the district can be repaired. The fourth relay ends the storm.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Person = require('entities.person')
local Runaway = require('entities.runaway')
local config = require('config')
local sound = require('systems.sound')

local Missions = haylen.class('Missions')

-- Where a citizen stands before the kiosk, and who does in each district.
Missions.before = m.vec3(0, 0, 2.7)
Missions.citizens = {['old-town'] = 'baker', harbor = 'sailor', downtown = 'student', park = 'gardener'}

-- How far around a relay the mechanic can work on it.
Missions.relayReach = 3.9

-- The meters from the place of a task within which its robots come out.
Missions.near = 85

function Missions:init(city, saved)
    self.city = city
    self.index = saved and saved.index or 1
    self.stage = saved and saved.stage or 'meet'
    self.left = 0
    self.parcels = {}
    self.citizens = {}
    for _, district in ipairs(config.districts) do
        local kiosk = self:mark(district.name, 'kiosk')
        local person = Person(city, Missions.citizens[district.name])
        person:stand(kiosk + Missions.before, 0)
        self.citizens[district.name] = person
    end
    self:loadRelay()
    if self.stage == 'task' then
        self.stage = 'meet'
    end
end

-- The two looks of the relays: the light of the model once it works, and a dark one before.
function Missions:loadRelay()
    local model = assets.load('models/buildings/relay.glb')
    self.relayMesh = model.meshes[1]
    self.lit = model:meshMaterials(1)
    self.dark = model:meshMaterials(1)
    self.dark[model:findMaterialSlot(1, 'relay')] = graphics3d.newMaterial({baseColor = '#3A4260', roughness = 0.5})
    self.city.districts:on('loaded', function(name, parts) self:showRelay(name, parts) end)
    for name, parts in pairs(self.city.districts.parts) do
        self:showRelay(name, parts)
    end
end

function Missions:showRelay(name, parts)
    graphics3d.setMesh(parts.relay:find('Relay'):component('mesh3d'), self.relayMesh, self:isCalm(name) and self.lit or self.dark)
end

function Missions:mark(district, name)
    return m.vec3(table.unpack(self.city.districts.map.marks[district][name]))
end

function Missions:district()
    return config.districts[self.index]
end

function Missions:isOver()
    return self.index > #config.districts
end

-- Whether the relay of a district works again.
function Missions:isCalm(name)
    for index = 1, self.index - 1 do
        if config.districts[index].name == name then
            return true
        end
    end
    return false
end

function Missions:repaired()
    return self.index - 1
end

function Missions:save()
    return {index = self.index, stage = self.stage}
end

-- The place that the map and the marks point at, and the name of its icon, or `nil` once everything is done.
function Missions:goal()
    if self:isOver() then
        return nil
    end
    local name = self:district().name
    if self.stage == 'meet' then
        return self.citizens[name].position, 'person'
    elseif self.stage == 'repair' then
        return self:mark(name, 'relay'), 'relay'
    end
    local task = self:district().task
    if task == 'delivery' then
        local stop = config.tasks.delivery.stops[self.stop]
        return m.vec3(stop[1], 0.15, stop[2]), 'parcel'
    elseif task == 'chase' then
        return self.runaway.position, 'truck'
    end
    return self:mark(name, task == 'clear' and 'square' or 'relay'), 'robot'
end

-- The text of the task for the display: its key, its numbers and the seconds left, if it has a limit.
function Missions:status()
    if self:isOver() then
        return 'done', {}
    elseif self.stage ~= 'task' then
        return self.stage .. '.' .. self:district().name, {}
    end
    local task = self:district().task
    if task == 'delivery' then
        return 'task.delivery', {stop = self.stop, all = #config.tasks.delivery.stops}, self.left
    elseif task == 'chase' then
        return 'task.chase', {hits = math.min(self.runaway.hits, config.tasks.chase.hits), all = config.tasks.chase.hits}, self.left
    end
    return 'task.' .. task, {beaten = self.beaten, all = #config.tasks[task].robots}
end

-- What the action button does for the story at this moment, `talk` or `repair`, or `nil`.
function Missions:findAct()
    local player = self.city.player
    if self:isOver() or player.car or player.swimming then
        return nil
    end
    local name = self:district().name
    if self.stage == 'meet' and player.position:distance(self.citizens[name].position) < config.tasks.reach then
        return 'talk'
    elseif self.stage == 'repair' and self.city.districts:isLoaded(name) then
        local relay = self:mark(name, 'relay')
        if player.position:distance(relay) < Missions.relayReach then
            return 'repair', relay
        end
    end
end

-- Takes the task that the citizen gives.
function Missions:begin()
    local task = self:district().task
    self:takeParcels()
    self.stage = 'task'
    self.beaten = 0
    self.called = 0
    self.pause = 0
    if task == 'delivery' then
        self.stop = 1
        self.left = config.tasks.delivery.seconds
    elseif task == 'chase' then
        self.left = config.tasks.chase.seconds
        self.runaway = self.runaway or Runaway(self.city)
        self:releaseRunaway()
    elseif task == 'storm' then
        self.city.weather:hold(true)
    end
    sound.play('task')
    self.city:notify('task.' .. task)
end

-- Lets the stolen truck start on a street of the district at a fair distance.
function Missions:releaseRunaway()
    local player = self.city.player.position
    local best, lane = math.huge, nil
    for _, candidate in ipairs(self.city.traffic.lanes) do
        local x, z = candidate.from[1], candidate.from[2]
        local apart = math.abs(m.vec3(x, 0, z):distance(player) - 45)
        if x > 20 and z < -20 and apart < best then
            best, lane = apart, candidate
        end
    end
    self.runaway:appear(lane, 0.1)
end

function Missions:succeed()
    self.stage = 'repair'
    self:clean()
    sound.play('confirm')
    self.city:notify('ready')
    self.city:save()
end

function Missions:fail()
    self.stage = 'meet'
    self:clean()
    sound.play('failed')
    self.city:notify('failed')
end

-- Takes away what a task brought.
function Missions:clean()
    self.city.robots:dismiss('task')
    if self.runaway then
        self.runaway:vanish()
    end
end

-- Lights the relay, calms the district and goes on to the next one.
function Missions:finishRepair()
    local name = self:district().name
    self.index = self.index + 1
    self.stage = 'meet'
    self.city.weather:hold(false)
    self.city.weather:setRepaired(self:repaired() / #config.districts)
    self:showRelay(name, self.city.districts.parts[name])
    self.city.robots:calm(name)
    self.city.effects:burst(self:mark(name, 'relay') + m.vec3(0, 12, 0))
    sound.play('relay')
    self.city:notify(self:isOver() and 'won' or 'repaired')
    self.city:save()
end

-- Tells the story that a robot is beaten.
function Missions:robotBeaten(robot)
    if robot.task == 'task' and self.stage == 'task' then
        self.beaten = self.beaten + 1
        self.pause = config.tasks[self:district().task].pause
        if self.beaten >= #config.tasks[self:district().task].robots then
            self:succeed()
        end
    end
end

function Missions:update(dt)
    for name, person in pairs(self.citizens) do
        person.calls = not self:isOver() and self.stage == 'meet' and self:district().name == name
        person:update(dt)
    end
    if self.stage == 'task' and not self:isOver() then
        self['play' .. self:district().task:gsub('^%l', string.upper)](self, dt)
    end
    local goal, icon = self:goal()
    if goal and icon ~= 'truck' and goal:distance(self.city.player.position) < 90 then
        self.city.effects:mark(goal, dt)
    end
end

function Missions:countDown(dt)
    self.left = self.left - dt
    if self.left <= 0 then
        self:fail()
        return true
    end
    return false
end

function Missions:playDelivery(dt)
    if self:countDown(dt) then
        return
    end
    if self:goal():distance(self.city.player.position) < config.tasks.delivery.reach then
        self:leaveParcel(self:goal())
        self.stop = self.stop + 1
        if self.stop > #config.tasks.delivery.stops then
            self:succeed()
        else
            sound.play('stop')
        end
    end
end

-- Leaves a parcel on the sidewalk before a door, where it stays until the next task.
function Missions:leaveParcel(place)
    local model = assets.load('models/props/parcel.glb')
    local transform = m.compose(place, m.fromAxisAngle(m.up(), math.random() * math.pi))
    table.insert(self.parcels, self.city.world:add({mesh = model.meshes[1], materials = model.materials, transform = transform}))
end

function Missions:takeParcels()
    for _, parcel in ipairs(self.parcels) do
        self.city.world:remove(parcel)
    end
    self.parcels = {}
end

function Missions:playChase(dt)
    if self:countDown(dt) then
        return
    end
    self.runaway:update(dt)
    if self.runaway.hits >= config.tasks.chase.hits then
        local place = self.runaway.position
        self.city:burst(place + m.vec3(0, 1.5, 0))
        self.city.debris:scatter(place + m.vec3(0, 2, 0), 12, 6, self.city.view.camera.position)
        self:succeed()
    end
end

-- Calls the robots of a task, a few at a time with a pause after each one that falls, and again those that were left behind.
function Missions:playWaves(dt)
    self.pause = math.max(0, self.pause - dt)
    local values = config.tasks[self:district().task]
    local center = self:goal()
    if center:distance(self.city.player.position) > Missions.near then
        return
    end
    local alive = 0
    for _, robot in ipairs(self.city.robots.robots) do
        if robot.alive and robot.task == 'task' then
            alive = alive + 1
        end
    end
    local wanted = math.min(values.together, #values.robots - self.beaten)
    if alive < wanted and self.pause == 0 then
        self.called = self.called % #values.robots + 1
        self.city.robots:call(values.robots[self.called], center, 'task')
    end
end

Missions.playClear = Missions.playWaves
Missions.playStorm = Missions.playWaves

function Missions:step(step)
    for _, person in pairs(self.citizens) do
        person:step(step)
    end
    if self.runaway and self.runaway.alive then
        self.runaway:step(step)
    end
end

return Missions
