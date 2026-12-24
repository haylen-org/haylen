-- The crabs of the night: where they may walk, when they come and what they go after.
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local Crab = require('entities.crab')
local Shape = require('world.shape')
local config = require('config')

local Raid = haylen.class('Raid')

-- The least distance from the player at which a crab comes out, and how far around the player it looks for a place.
Raid.nearest = 9
Raid.around = 19

-- How much the ground may rise over two cells of the bake, which are 0.8 meters, so the crabs walk every slope that the player walks.
Raid.rise = 1.2

-- How far a crab drags a barrel away from the light of a beacon.
Raid.haul = 8

-- How far over the ground the player stands on something, and where the mesh is searched for the ground beside it.
Raid.step = 0.2
Raid.beside = {searchExtents = {3, 4, 3}}

function Raid:init(cove)
    self.cove = cove
    self.random = m.random(73)
    self.crabs = {}
    self.wait = 0
    self.beaten = 0
    self.robbed = false
end

-- Bakes the ground that the crabs walk, which ends at the water. It waits, so only the load of the scene calls it.
function Raid:buildAsync(owner)
    local cove = self.cove
    local geometry = navigation3d.newSourceGeometry()
    cove.island.terrain:addTo(geometry)
    local half = config.terrain.size / 2
    geometry:addVolume({{-half, 0, -half}, {-half, 0, half}, {half, 0, half}, {half, 0, -half}}, -20, 0.2, {area = 'none'})
    cove.props:addTo(geometry)
    for _, beacon in ipairs(cove.beacons) do
        beacon:addTo(geometry)
    end
    self.mesh = navigation3d.buildNavMeshAsync(geometry, {cellSize = 0.4, cellHeight = 0.2, agentRadius = 0.6, agentHeight = 1, agentMaxClimb = Raid.rise, agentMaxSlope = math.rad(config.player.slope), owner = owner}):await()
    self.crowd = navigation3d.newCrowd(self.mesh, {maxAgents = config.crabs.most, maxAgentRadius = 0.6})
end

function Raid:restart()
    self.wait = 0
    self.beaten = 0
    self.robbed = false
    for _, crab in ipairs(self.crabs) do
        if crab.alive then
            crab:dropPrey()
            crab:vanish()
        end
    end
end

function Raid:count()
    local count = 0
    for _, crab in ipairs(self.crabs) do
        if crab.alive and crab.state ~= 'digging' then
            count = count + 1
        end
    end
    return count
end

-- Whether the crabs can reach the player, who is safe in the water, in the boat, on the dock and in the light of a beacon.
function Raid:isPlayerInReach()
    local player = self.cove.player
    return player:isAlive() and not (player.boat or player.swimming or self.cove:isOnPlanks(player.position)) and not self.cove:isLit(player.position)
end

-- A crab that this night still has, one that is hidden or a new one.
function Raid:hidden()
    for _, crab in ipairs(self.crabs) do
        if not crab.alive then
            return crab
        end
    end
    if #self.crabs < config.crabs.most then
        self.crabs[#self.crabs + 1] = Crab(self.cove)
        return self.crabs[#self.crabs]
    end
end

function Raid:summon()
    local player = self.cove.player.position
    local crab = self:hidden()
    local place = crab and self.mesh:findRandomPointAround(self.goal, Raid.around, {random = self.random})
    if not place then
        return false
    end
    local point = place.position
    if point:distance(player) < Raid.nearest or self.cove:isLit(point) then
        return false
    end
    crab:appear(point)
    return true
end

-- Brings a crab from time to time while the night lasts, more often on later nights and with more of the beacons lit.
function Raid:bring(dt)
    self.wait = self.wait - dt
    local crabs, nights = config.crabs, self.cove.cycle.day - 1
    local island = Shape.nearestIsland(self.cove.player.position.x, self.cove.player.position.z)
    local most = math.min(crabs.most, math.floor(crabs.perIsland[island] + crabs.morePerNight * nights))
    if self.wait > 0 or self:count() >= most or not self:isPlayerInReach() then
        return
    end
    if self:summon() then
        self.wait = crabs.interval / (1 + crabs.fasterPerNight * nights + crabs.fasterPerBeacon * self.cove:litCount())
    else
        self.wait = 0.3
    end
end

-- Whether a barrel lies on dry ground outside the light, where a crab can take it.
function Raid:isLoose(barrel)
    local place = barrel:isFree() and barrel.position
    return place and not self.cove:isLit(place) and self.cove.island:heightAt(place.x, place.z) > Raid.step
end

-- The nearest loose barrel on the island of the crab, or `nil`.
function Raid:nearestLoose(crab)
    local island = Shape.nearestIsland(crab.position.x, crab.position.z)
    local nearest, reach
    for _, barrel in ipairs(self.cove.barrels) do
        local distance = self:isLoose(barrel) and crab.position:distance(barrel.position)
        if distance and distance < (reach or math.huge) and Shape.nearestIsland(barrel.position.x, barrel.position.z) == island then
            nearest, reach = barrel, distance
        end
    end
    return nearest
end

-- Where a crab drags its barrel to, away from the player.
function Raid:hideout(crab)
    local player = self.cove.player.position
    local away = m.vec3(crab.position.x - player.x, 0, crab.position.z - player.z):normalized()
    return crab.position + away * Raid.haul
end

-- Sends a crab whose prey ran into the light after a barrel that lies loose, once in a night, and returns whether it goes.
function Raid:rob(crab)
    if self.robbed or not crab.hunting or not self.cove.player:isAlive() or not self.cove:isLit(self.cove.player.position) then
        return false
    end
    local barrel = self:nearestLoose(crab)
    if not barrel then
        return false
    end
    self.robbed = true
    barrel.returnDay = self.cove.cycle.day + config.crabs.buriedDays
    crab:fetch(barrel)
    self.cove:notify('thief')
    return true
end

-- Sends a crab after the player, out of the light of a beacon, or home when the player is out of reach for good.
function Raid:guide(crab)
    local player = self.cove.player.position
    local beacon = self.cove:isLit(crab.position)
    if self:rob(crab) then
        return
    elseif beacon then
        local away = m.vec3(crab.position.x - beacon.position.x, 0, crab.position.z - beacon.position.z):normalized()
        self.crowd:setTarget(crab.agent, crab.position + away * 6)
    elseif crab.position:distance(player) > 34 then
        crab:dig()
    elseif self:isPlayerInReach() and crab.position:distance(player) < config.crabs.chase * 1.4 then
        crab.hunting = true
        self.crowd:setTarget(crab.agent, self.goal)
    else
        self.crowd:clearTarget(crab.agent)
    end
end

-- Finds what the crabs go for: the player, or the ground beside a boulder that the player stands on, which they cannot climb and which is no safe place.
function Raid:mark()
    local position = self.cove.player.position
    local raised = self.cove.player.character.onGround and position.y > self.cove.island:heightAt(position.x, position.z) + Raid.step
    local spot = raised and self.mesh:findNearest(position, Raid.beside)
    self.goal = spot and spot.position or position
end

function Raid:isInClaws(crab, reach)
    return self:isPlayerInReach() and crab.position:distance(self.goal) < reach
end

function Raid:canStrike(crab)
    return self:isInClaws(crab, config.crabs.reach)
end

-- The claws close on the player who is still before the crab.
function Raid:strike(crab)
    if self:isInClaws(crab, config.crabs.reach + 0.35) then
        self.cove:hurtPlayer(crab.position)
    end
end

-- The nearest crab that a strike from the point reaches, or `nil`.
function Raid:nearestTo(point, reach)
    local nearest
    for _, crab in ipairs(self.crabs) do
        if crab:canBeHit() then
            local distance = crab.position:distance(point)
            if distance < reach then
                nearest, reach = crab, distance
            end
        end
    end
    return nearest
end

-- Hits every crab before the player within the reach of the pole.
function Raid:takeStrike(from, facing)
    for _, crab in ipairs(self.crabs) do
        local apart = crab:canBeHit() and crab.position - from
        if apart and apart:length() < config.player.strikeReach and apart:dot(facing) > -0.2 then
            if crab:hurt(from) then
                self.beaten = self.beaten + 1
            end
        end
    end
end

function Raid:update(dt)
    self:mark()
    local over = self.cove.won or self.cove.cycle.phase == 'dawn'
    self.robbed = self.robbed and self.cove.cycle:isNight()
    if self.cove.cycle:isNight() and not over then
        self:bring(dt)
    end
    self.crowd:step(dt)
    for _, crab in ipairs(self.crabs) do
        if crab.alive then
            if over then
                crab:dig()
            end
            crab:update(dt)
        end
    end
end

return Raid
