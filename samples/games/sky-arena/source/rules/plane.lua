-- How one plane flies by its command. The server, the player who predicts, the owner of a plane in a squad and both sides of a duel run this same code, which takes its sines from `haylen.math`, so every machine reaches the same place.
local m = require('haylen.math')

local Command = require('rules.command')
local Guns = require('rules.guns')
local Ranks = require('rules.ranks')

local Plane = {
    radius = 52,
    cruise = 7.2,
    fast = 11.8,
    ease = 0.055,
    turnRate = 0.056,
    turnEase = 0.0085,
    aim = 0.2,
    fuel = 10000,
    burn = 85,
    refuel = 32,
    fallTime = 150,
    safeTime = 110,
}

-- The numbers that a step changes, which a player who predicts takes back from the server.
Plane.moving = {'x', 'y', 'angle', 'turn', 'speed', 'fuel', 'dry', 'boost', 'pause', 'shots', 'fallen', 'safe'}

function Plane.new(slot)
    return {
        slot = slot, x = 0, y = 0, angle = 0, turn = 0, speed = 0, fuel = Plane.fuel, dry = false, boost = false, pause = 0, shots = 0,
        fallen = 0, safe = 0, health = Ranks[1].health, shield = 0, power = 0, powerTime = 0, calm = 0, hits = 0, lives = 0, command = 0, step = 0, lag = 0,
    }
end

-- Puts the plane at a place in the air, looking along an angle, whole and safe for a moment.
function Plane.launch(plane, x, y, angle, health)
    plane.x, plane.y, plane.angle, plane.turn, plane.speed = x, y, angle, 0, Plane.cruise
    plane.fuel, plane.dry, plane.boost, plane.pause = Plane.fuel, false, false, 0
    Plane.renew(plane, health)
end

-- Makes the plane whole and safe for a moment, wherever it flies.
function Plane.renew(plane, health)
    plane.fallen, plane.safe, plane.health = 0, Plane.safeTime, health
    plane.shield, plane.power, plane.powerTime, plane.calm = 0, 0, 0, 0
end

-- Returns the angle between minus and plus half a turn.
function Plane.wrap(angle)
    return (angle + math.pi) % m.tau - math.pi
end

-- Runs one step of the flight and returns whether the guns fired in it. Past the `radius` of the sky the storm turns the plane back to the middle.
function Plane.step(plane, command, radius, rank)
    plane.pause = math.max(0, plane.pause - 1)
    plane.safe = math.max(0, plane.safe - 1)
    if plane.fallen > 0 then
        plane.fallen, plane.boost = math.max(1, plane.fallen - 1), false
        return false
    end

    local wanted, fire, boost = Command.unpack(command)
    if plane.x * plane.x + plane.y * plane.y > radius * radius then
        wanted = m.atan2(-plane.y, -plane.x)
    end

    Plane.steer(plane, wanted)
    Plane.throttle(plane, boost)
    plane.x = plane.x + m.cos(plane.angle) * plane.speed
    plane.y = plane.y + m.sin(plane.angle) * plane.speed
    return fire and Plane.fire(plane, rank)
end

-- Returns the angle to turn by, the short way around. A pilot who turns back asks for the exact opposite of a heading, where a rounded angle would pick the side by chance, on the server and at the player each its own. So the side changes in the middle between two headings.
function Plane.between(angle, wanted)
    local half = math.pi / Command.count
    return Plane.wrap(wanted - angle + half) - half
end

-- Rolls into a turn and out of it, so the nose settles on the wanted angle without swinging past it.
function Plane.steer(plane, wanted)
    local turn = 0
    if wanted then
        turn = math.max(-Plane.turnRate, math.min(Plane.turnRate, Plane.between(plane.angle, wanted) * Plane.aim))
    end

    plane.turn = plane.turn + math.max(-Plane.turnEase, math.min(Plane.turnEase, turn - plane.turn))
    plane.angle = (plane.angle + plane.turn) % m.tau
end

-- The boost burns fuel, which comes back by itself. A tank that ran dry fills up to a third before the boost works again. A tight turn costs speed.
function Plane.throttle(plane, boost)
    plane.boost = boost and plane.fuel > 0 and not plane.dry
    plane.fuel = plane.boost and math.max(0, plane.fuel - Plane.burn) or math.min(Plane.fuel, plane.fuel + Plane.refuel)
    plane.dry = plane.fuel == 0 or (plane.dry and plane.fuel < Plane.fuel // 3)

    local target = (plane.boost and Plane.fast or Plane.cruise) * (1 - 0.18 * math.abs(plane.turn) / Plane.turnRate)
    plane.speed = plane.speed + (target - plane.speed) * Plane.ease
end

-- Fires once the guns are ready, and ends the time in which nobody can hit the plane.
function Plane.fire(plane, rank)
    if plane.pause > 0 then
        return false
    end

    plane.pause = Ranks[rank].pause // (plane.power == Guns.rapid and 2 or 1)
    plane.shots = (plane.shots + 1) % 256
    plane.safe = 0
    return true
end

return Plane
