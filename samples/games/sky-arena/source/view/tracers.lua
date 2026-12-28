-- The shots as the screen shows them. They start where the picture of a plane is as its count of shots grows and end where they meet the picture of another plane, so every network model shows the same guns, at once and without a message for any shot.
local Art = require('view.art')
local Guns = require('rules.guns')
local Plane = require('rules.plane')
local Ranks = require('rules.ranks')
local World = require('rules.world')

local Tracers = {layer = 6}
Tracers.__index = Tracers

function Tracers.new()
    return setmetatable({shots = {}, move = {}, options = {layer = Tracers.layer}}, Tracers)
end

-- Fires the barrels of a plane that shows at a place and an angle.
function Tracers:fire(plane, shown, rank)
    local from = {x = shown.x, y = shown.y, angle = shown.angle, speed = plane.speed, power = plane.power}
    for _, barrel in ipairs(Guns.barrels(from, Ranks[rank].barrels)) do
        local x, y, vx, vy = Guns.leave(from, barrel)
        self.shots[#self.shots + 1] = {x = x, y = y, vx = vx, vy = vy, life = Guns.life, by = plane.slot, turn = math.atan(vy, vx), age = 0}
    end
end

-- Moves the shots and calls `onHit` with the place and the slot of each plane that one of them met. The table `shown` holds where each plane shows.
function Tracers:update(dt, planes, balloons, shown, onHit)
    local steps, shots, move, kept = dt * 60, self.shots, self.move, 0
    for index = 1, #shots do
        local shot = shots[index]
        shot.age, shot.life = shot.age + steps, shot.life - steps
        move.vx, move.vy = shot.vx * steps, shot.vy * steps
        move.x, move.y = shot.x + move.vx, shot.y + move.vy
        shot.x, shot.y = move.x, move.y
        if shot.life > 0 and not self:meet(shot, move, planes, balloons, shown, onHit) then
            kept = kept + 1
            shots[kept] = shot
        end
    end
    for index = #shots, kept + 1, -1 do
        shots[index] = nil
    end
end

function Tracers:meet(shot, move, planes, balloons, shown, onHit)
    for slot, plane in pairs(planes) do
        local place = shown[slot]
        if slot ~= shot.by and place and plane.fallen == 0 and plane.safe == 0 and Guns.reaches(move, place.x, place.y, Plane.radius + Guns.radius) then
            onHit(shot.x - shot.vx * 0.4, shot.y - shot.vy * 0.4, slot, shot.by)
            return true
        end
    end
    for _, balloon in pairs(balloons) do
        if balloon.health > 0 and Guns.reaches(move, balloon.x, balloon.y, World.balloonReach) then
            onHit(shot.x, shot.y, 0, shot.by)
            return true
        end
    end
    return false
end

function Tracers:draw(own)
    for _, shot in ipairs(self.shots) do
        local scale = math.min(1, 0.4 + shot.age * 0.15) * math.min(1, shot.life / 6)
        self.options.rotation = shot.turn
        Art.draw(shot.by == own and 'shot' or 'shot-red', shot.x, shot.y, 0.46 * scale, self.options)
    end
end

return Tracers
