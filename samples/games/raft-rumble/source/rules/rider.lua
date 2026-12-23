-- How one rider moves by its command. The server, the player who predicts and both sides of a duel run this same code, which only adds, multiplies and compares.
local Command = require('rules.command')

local Rider = {
    radius = 38,
    acceleration = 0.62,
    friction = 0.9,
    slide = 0.945,
    dashSpeed = 13,
    dashTime = 10,
    dashPause = 50,
    guardTime = 60,
    fallTime = 100,
    safeTime = 60,
}

-- The fields that a step changes, which a player who predicts takes back from the server.
Rider.moving = {'x', 'y', 'vx', 'vy', 'direction', 'facing', 'dash', 'pause', 'guard', 'stamina', 'stun', 'fallen', 'safe'}

function Rider.new(slot)
    return {
        slot = slot, name = '', skin = 1, x = 0, y = 0, vx = 0, vy = 0, direction = 0, facing = 1, dash = 0, pause = 0, guard = false,
        stamina = Rider.guardTime, stun = 0, fallen = 0, safe = 0, hits = 0, falls = 0, score = 0, hitBy = 0, hitTime = 0, command = 0, step = 0,
    }
end

-- Puts the rider back on the raft, on its own place of a circle and looking at the middle.
function Rider.place(rider, slot, slots, radius)
    local place = Command.directions[((slot - 1) * Command.count // slots + Command.count // 2) % Command.count + 1]
    rider.x, rider.y, rider.vx, rider.vy = place.x * radius * 0.55, place.y * radius * 0.55, 0, 0
    rider.facing = ((slot - 1) * Command.count // slots) % Command.count + 1
    rider.direction, rider.dash, rider.pause, rider.guard, rider.stamina = 0, 0, 0, false, Rider.guardTime
    rider.stun, rider.fallen, rider.hitBy, rider.hitTime = 0, 0, 0, 0
end

function Rider.count(rider, field)
    if rider[field] > 0 then
        rider[field] = rider[field] - 1
    end
end

-- Sends the rider into the water once its middle passes the rope of a raft of the radius, and returns whether it fell now.
function Rider.fall(rider, radius)
    if rider.fallen > 0 or rider.x * rider.x + rider.y * rider.y <= radius * radius then
        return false
    end

    rider.fallen, rider.dash, rider.stun, rider.vx, rider.vy = Rider.fallTime, 0, 0, 0, 0
    return true
end

function Rider.step(rider, command)
    Rider.count(rider, 'pause')
    Rider.count(rider, 'safe')
    if rider.fallen > 0 then
        rider.fallen = math.max(1, rider.fallen - 1)
        rider.direction, rider.guard = 0, false
        return
    end

    local direction, dash, guard = Command.unpack(command)
    if rider.stun > 0 then
        rider.stun = rider.stun - 1
        direction, dash, guard = 0, false, false
    end

    rider.direction = direction
    if direction > 0 and rider.dash == 0 then
        rider.facing = direction
    end

    Rider.hold(rider, guard and rider.dash == 0)
    if dash and rider.pause == 0 and not rider.guard then
        rider.dash, rider.pause = Rider.dashTime, Rider.dashPause
    end

    Rider.move(rider)
end

-- A guard lasts while its strength does. A rider that holds it to the end stands dizzy for a moment.
function Rider.hold(rider, guard)
    rider.guard = guard and rider.stamina > 0
    if not rider.guard then
        rider.stamina = math.min(Rider.guardTime, rider.stamina + 0.5)
        return
    end

    rider.stamina = math.max(0, rider.stamina - 1)
    if rider.stamina == 0 then
        rider.guard, rider.stun = false, 40
    end
end

function Rider.move(rider)
    if rider.dash > 0 then
        local facing = Command.directions[rider.facing]
        rider.dash = rider.dash - 1
        rider.vx, rider.vy = facing.x * Rider.dashSpeed, facing.y * Rider.dashSpeed
    else
        local friction = rider.stun > 0 and Rider.slide or Rider.friction
        rider.vx, rider.vy = rider.vx * friction, rider.vy * friction
        if rider.direction > 0 then
            local toward = Command.directions[rider.direction]
            local acceleration = rider.guard and Rider.acceleration * 0.35 or Rider.acceleration
            rider.vx, rider.vy = rider.vx + toward.x * acceleration, rider.vy + toward.y * acceleration
        end
    end

    rider.x, rider.y = rider.x + rider.vx, rider.y + rider.vy
end

return Rider
