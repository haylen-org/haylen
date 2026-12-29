-- The cove as a whole: it builds the islands, the sea and everyone in them, moves them from frame to frame and holds the rules of the game.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local jobs = require('haylen.jobs')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')

local Barrel = require('entities.barrel')
local Beacon = require('world.beacon')
local Boat = require('entities.boat')
local Cycle = require('systems.cycle')
local Effects = require('systems.effects')
local Island = require('world.island')
local Lamplighter = require('entities.lamplighter')
local Props = require('world.props')
local Raid = require('systems.raid')
local Sea = require('world.sea')
local Shape = require('world.shape')
local Sky = require('world.sky')
local View = require('systems.view')
local config = require('config')
local preferences = require('systems.preferences')
local sound = require('systems.sound')

local Cove = haylen.class('Cove')

-- Where the barrels of oil wait at the camp, one for each beacon, as the offsets from its middle in meters.
Cove.barrels = {{4.2, 3.2}, {5.1, 3.7}, {5.9, 3}, {4.7, 4.6}}

-- The seconds of a faint: the picture darkens, the tide carries the player to the camp and the picture comes back.
Cove.faintTime = 3.2
Cove.carryTime = 1.6

-- The seconds between the last beacon and the ending.
Cove.triumphTime = 4

function Cove:init(nodesWorld)
    self.world = graphics3d.renderWorld(nodesWorld)
    self.tree = nodes3d.tree(nodesWorld)
    self.physics = physics3d.world(nodesWorld)
    self.cycle = Cycle()
    self.beacons = {}
    self.barrels = {}
end

-- Builds everything over several frames, inside the load of the scene, and tells the share that is done.
function Cove:loadAsync(owner, progress)
    self.island = Island(self.world, self.physics)
    jobs.spawn(function() self.island:build(function(share) progress(share * 0.7) end) end, {owner = owner}).promise:await()
    self.island:finish()
    self.props = Props(self.world, self.physics)
    self.props:build()
    self.sea = Sea(self.world, self.physics)
    self.sky = Sky(self.world)
    self.effects = Effects(self.world)
    for index, spot in ipairs(config.beacons) do
        self.beacons[index] = Beacon(self, spot)
    end
    progress(0.75)

    self.boat = Boat(self)
    self.sea:fill(self.boat.body, Boat.hold)
    self.boat:launch(self.sea.field)
    self.player = Lamplighter(self)
    self:placeBarrels()
    self.view = View(self)
    self.raid = Raid(self)
    self.raid:buildAsync(owner)
    progress(0.9)

    self.physics:on('hit', function(first, second, contact) Cove.hearHit(first, second, contact) end, {owner = owner})
    self:setDetail(preferences.get('detail') == 'rich')
    self:restart()
    self.view:drift(0)
    self:move(0)
    graphics3d.prepareAsync(self.world, self.view.camera, {owner = owner}):await()
    progress(1)
end

function Cove:placeBarrels()
    for index, offset in ipairs(Cove.barrels) do
        local x, z = config.camp.x + offset[1], config.camp.z + offset[2]
        self.barrels[index] = Barrel(self, m.vec3(x, Shape.height(x, z) + Barrel.height / 2 + 0.03, z), m.fromAxisAngle(m.up(), index))
    end
end

-- Tells the barrels of a contact how hard they hit.
function Cove.hearHit(first, second, contact)
    for _, body in ipairs({first, second}) do
        if body.data then
            body.data:hit(contact.speed)
        end
    end
end

-- Applies the rich or the plain picture to every part that has both.
function Cove:setDetail(rich)
    self.rich = rich
    self.view:setDetail(rich)
    self.sky:setDetail(rich)
    self.sea:setDetail(rich)
    self.island:setDetail(rich)
end

-- Starts a new voyage: every fire goes out and everyone returns to the camp on the morning of the first day.
function Cove:restart()
    self.cycle:restart()
    self.won = false
    self.warned = false
    self.faint = nil
    self.triumph = 0
    self.prompt = nil
    self.effects:clear()
    for _, beacon in ipairs(self.beacons) do
        beacon:restart()
    end
    self.boat:restart()
    self.props:restart()
    self.player:letGo()
    self.player:endStrike()
    self.player.cheering = false
    self.player:restart()
    for _, barrel in ipairs(self.barrels) do
        barrel:restart()
    end
    self.raid:restart()
end

function Cove:notify(key, arguments)
    if self.onNotice then
        self.onNotice(key, arguments)
    end
end

-- The share of the night, from 0 by day to 1.
function Cove:darkness()
    local cycle = self.cycle
    if cycle.phase == 'night' then
        return 1
    elseif cycle.phase == 'dusk' then
        return m.smoothstep(0.3, 1, cycle:progress())
    elseif cycle.phase == 'dawn' then
        return 1 - m.smoothstep(0, 0.6, cycle:progress())
    end
    return 0
end

function Cove:litCount()
    local count = 0
    for _, beacon in ipairs(self.beacons) do
        if beacon.lit then
            count = count + 1
        end
    end
    return count
end

-- The burning beacon in whose light a point stands, or `nil`.
function Cove:isLit(point)
    for _, beacon in ipairs(self.beacons) do
        if beacon:protects(point) then
            return beacon
        end
    end
end

function Cove:isOnPlanks(point)
    local dock = config.dock
    return math.abs(point.x - dock.x) < dock.width / 2 + 0.2 and math.abs(point.z - dock.z) < dock.length / 2 and point.y > dock.top - 0.3
end

-- What the action button does at this moment, `light`, `stow`, `drop`, `land`, `take` or `board`, with the thing it acts on, or `nil`.
function Cove:findAct()
    local player = self.player
    if not player:isAlive() or self.faint or self.won or player.strikeTime then
        return nil
    end
    if player.boat then
        local place = self:findLanding()
        if place then
            return 'land', place
        end
        return nil
    end
    if player.carried then
        return self:findUseOfBarrel()
    end
    return self:findToTake()
end

function Cove:findUseOfBarrel()
    for _, beacon in ipairs(self.beacons) do
        if not beacon.lit and beacon:isNear(self.player.position) then
            return 'light', beacon
        end
    end
    if self.boat:isNear(self.player.position) and self.boat:hasRoom() then
        return 'stow', self.boat
    end
    return 'drop', self.player.carried
end

function Cove:findToTake()
    local player = self.player
    local nearest, reach
    if player:handsFree() then
        reach = config.player.reach
        for _, barrel in ipairs(self.barrels) do
            local distance = barrel:isFree() and barrel.position:distance(player.position + m.vec3(0, 0.4, 0))
            if distance and distance < reach then
                nearest, reach = barrel, distance
            end
        end
    end
    if nearest then
        return 'take', nearest
    end
    if self.boat:isNear(player.position) then
        return 'board', self.boat
    end
end

-- A place near the boat where the player can stand, on the ground, in shallow water or on the dock, the closest one first.
function Cove:findLanding()
    local from = self.boat.position
    for reach = 1.9, config.boat.landing, 0.62 do
        for turn = 0, 11 do
            local angle = turn / 12 * 2 * math.pi
            local x, z = from.x + math.cos(angle) * reach, from.z + math.sin(angle) * reach
            local place = self:standingPlace(x, z)
            if place then
                return place
            end
        end
    end
end

function Cove:standingPlace(x, z)
    local ground = self.island:heightAt(x, z)
    local hit = self.physics:raycast(m.ray3d(m.vec3(x, ground + 6, z), m.vec3(0, -1, 0), 8), {mask = {'ground', 'props'}})
    if not hit then
        return nil
    end
    local dry = hit.point.y > -0.4 and hit.point.y - ground < 0.25
    if dry or self:isOnPlanks(hit.point) then
        return hit.point + m.vec3(0, 0.05, 0)
    end
end

-- Does what the prompt of the moment offers.
function Cove:act()
    local action, target = self:findAct()
    if action == 'light' then
        self:lightBeacon(target)
    elseif action == 'stow' then
        self.boat:stow(self.player:letGo())
    elseif action == 'drop' then
        self:dropBarrel()
    elseif action == 'land' then
        self:land(target)
    elseif action == 'take' then
        self:takeBarrel(target)
    elseif action == 'board' then
        self.player:board(self.boat)
        sound.play('plank', self.player.position)
        self:notify('board')
    end
end

function Cove:takeBarrel(barrel)
    barrel:take(Barrel.states.held)
    self.player:lift(barrel)
    sound.play('lift', self.player.position)
end

-- Steps off the boat with the last barrel of its hold in the hands.
function Cove:land(place)
    self.boat:steer(0, 0)
    self.player:leaveBoat(place)
    local barrel = self.boat:unstow()
    if barrel then
        self:takeBarrel(barrel)
    end
end

-- Puts the barrel down before the player, nearer when a wall is in the way.
function Cove:dropBarrel()
    local player = self.player
    local barrel = player:letGo()
    if not barrel then
        return
    end
    local ahead = player:facing()
    local chest = player.position + m.vec3(0, 0.9, 0)
    local hit = self.physics:raycast(m.ray3d(chest, ahead, 1.3), {mask = {'ground', 'props', 'boat'}})
    local reach = hit and math.max(0, hit.distance - 0.4) or 0.8
    barrel:free(chest + ahead * reach, m.fromAxisAngle(m.up(), player.angle), ahead * 1.2)
end

function Cove:lightBeacon(beacon)
    local barrel = self.player:letGo()
    barrel:take(Barrel.states.burned)
    beacon:ignite()
    sound.play('beacon')
    self.view:knock(0.35)
    if self:litCount() == #self.beacons then
        self.won = true
        self.player.cheering = true
        self:notify('won')
    else
        self:notify('lit')
    end
end

-- Hits the crabs and pushes the crates and the barrels before the player.
function Cove:strikeFrom(position, facing)
    self.raid:takeStrike(position, facing)
    local chest = position + m.vec3(0, 0.6, 0)
    local hit = self.physics:raycast(m.ray3d(chest, facing, config.player.strikeReach), {mask = 'cargo'})
    if hit then
        hit.body:applyImpulse((facing + m.vec3(0, 0.35, 0)) * (hit.body.mass * 3), hit.point)
        sound.play('hit', hit.point)
        self.effects:hit(hit.point)
    end
end

function Cove:hurtPlayer(from)
    if self.won or not self.player:hurt(from) then
        return
    end
    self.view:knock(0.6)
    self.effects:hit(self.player.position + m.vec3(0, 0.9, 0))
    if self.player.carried then
        self:dropBarrel()
    end
    if not self.player:isAlive() then
        self.faint = 0
    elseif not self.warned then
        self.warned = true
        self:notify('claws')
    end
end

-- How dark a faint makes the picture, from 0 to 1.
function Cove:veil()
    if not self.faint then
        return 0
    end
    local carry = Cove.carryTime
    return self.faint < carry and m.smoothstep(0.3, carry - 0.1, self.faint) or 1 - m.smoothstep(carry + 0.2, Cove.faintTime, self.faint)
end

-- Carries a player who fainted back to the camp and the boat to the dock, where the next morning begins.
function Cove:updateFaint(dt)
    if not self.faint then
        return
    end
    local before = self.faint
    self.faint = before + dt
    if before < Cove.carryTime and self.faint >= Cove.carryTime then
        self.raid:restart()
        self.player:restart()
        self.boat:moor()
        if self.cycle.phase == 'night' or self.cycle.phase == 'dusk' then
            self.cycle:skipToDawn()
        end
        self.view:startBehind()
        self:notify('tide')
    elseif self.faint >= Cove.faintTime then
        self.faint = nil
    end
end

-- Puts a barrel under the sand, where it stays until the dawn of its day.
function Cove:buryBarrel(barrel)
    barrel:take(Barrel.states.buried)
    self:notify('buried', {day = barrel.returnDay})
end

-- Returns a barrel that drifted out of the cove to the camp, and one that a crab buried once its day dawns.
function Cove:returnBarrels()
    for _, barrel in ipairs(self.barrels) do
        if barrel.state == Barrel.states.buried and self.cycle.day >= barrel.returnDay then
            barrel:restart()
            self:notify('returned')
        end
        local place = barrel:isFree() and barrel.body.position
        if place and (place.x * place.x + place.z * place.z > 90 * 90 or place.y < -8) then
            barrel:restart()
        end
    end
end

function Cove:updateCycle(dt)
    local phase = self.cycle:update(dt)
    if phase == 'dusk' then
        sound.play('dusk')
        self:notify('dusk')
    elseif phase == 'night' then
        self:notify('night')
    elseif phase == 'dawn' then
        sound.play('dawn')
        self:notify('dawn')
    end
    sound.music(self:darkness() > 0.5 and 'night' or 'day')
end

-- Moves what the physics move by one step. The intent holds the direction along the ground, the throttle and the rudder of the boat and whether the player jumps.
function Cove:step(step, intent)
    local player = self.player
    local still = self.faint or self.won
    player:step(step, still and m.vec3(0, 0, 0) or intent.direction, intent.jump and not still)
    if player.boat then
        self.boat:steer(still and 0 or intent.throttle, still and 0 or intent.rudder)
    end
    self.boat:step(player.boat ~= nil)
    self.physics:step(step)
end

-- Plays a frame of the voyage.
function Cove:update(dt, intent)
    self:updateFaint(dt)
    self:updateCycle(dt)
    self:move(dt)
    self.raid:update(dt)
    self:returnBarrels()
    if not (self.faint or self.won) then
        if intent.act then
            self:act()
        elseif intent.strike then
            self:strike()
        end
    end
    self.prompt = self:findAct()
    if self.won then
        self.triumph = self.triumph + dt
    end
end

function Cove:strike()
    local player = self.player
    local crab = self.raid:nearestTo(player.position, config.player.strikeReach * 1.3)
    local aim
    if crab then
        aim = math.atan(crab.position.x - player.position.x, crab.position.z - player.position.z)
    end
    player:strike(aim)
end

-- Moves everything that lives by itself, in a voyage and behind the title.
function Cove:move(dt)
    local darkness = self:darkness()
    self.sky:update(self.cycle)
    self.boat:update(dt, darkness, self.player.boat ~= nil)
    self.player:update(dt)
    for _, beacon in ipairs(self.beacons) do
        beacon:update(dt, darkness)
    end
    self.props:update(darkness)
    if darkness > 0.6 then
        self.effects:fireflies(self.player.position, dt)
    end
end

-- Places what follows the bones and the camera once everything else moved, and shows the surroundings from the eye.
function Cove:show(dt)
    local darkness = self:darkness()
    self.player:placePole(dt, darkness)
    for _, barrel in ipairs(self.barrels) do
        barrel:update()
    end
    local eye = self.view.camera.position
    self.island:update(eye, {{center = self.player.position + m.vec3(0, 0.3, 0), radius = 0.8}})
    self.sea:update(eye)
    self.effects:update(dt, m.lerp(1, 0.32, darkness))
    self.view.camera.clearColor = m.fromLinear(self.sky.horizon)
end

function Cove:render()
    graphics3d.render(self.world, self.view.camera, {order = -1})
end

-- Ends the sounds that play on by themselves, as the scene leaves.
function Cove:silence()
    for _, beacon in ipairs(self.beacons) do
        beacon:hush()
    end
    self.boat:hush()
end

return Cove
