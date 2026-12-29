-- The rules of a match over a plain table of its state, so the snapshots of a duel save it whole and the hosts of the other modes share it field by field.
local m = require('haylen.math')

local Command = require('rules.command')
local Guns = require('rules.guns')
local Modes = require('rules.modes')
local Plane = require('rules.plane')
local Ranks = require('rules.ranks')
local Sky = require('rules.sky')

-- The kinds of what falls from planes and balloons, by their numbers, and the sizes and times of a match in units and steps. The balloons rise within the share `busy` of the sky, so the fight stays away from the storm.
local World = {star = 1, wrench = 2, fan = 3, rapid = 4, shield = 5, lootReach = 86, lootLife = 1500, balloonReach = 62, balloonHealth = 30, balloonSpace = 900, busy = 0.7, powerTime = 720, shieldSize = 60, calmTime = 100, mostFired = 3}

function World.new(mode, seed)
    local rules = Modes[mode]
    local state = {
        mode = mode, radius = rules.radius, phase = rules.ready > 0 and 'ready' or 'play', timer = rules.ready, winner = 0, time = 0, seed = seed, crown = 0,
        planes = {}, roster = {}, shots = {}, loot = {}, balloons = {},
    }
    for index = 1, rules.balloons do
        state.balloons[index] = {x = 0, y = 0, health = 0, wait = 0}
        World.raiseBalloon(state, state.balloons[index])
    end
    return state
end

function World.rules(state)
    return Modes[state.mode]
end

-- Adds a pilot with its plane, which is `flown` when its own player flies it. The roster keeps what lasts beyond one life, and every player sees the whole of it.
function World.addPilot(state, slot, name, livery, flown)
    state.roster[slot] = {slot = slot, name = name, livery = livery, score = 0, downs = 0, falls = 0, by = 0}
    state.planes[slot] = Plane.new(slot)
    state.planes[slot].flown = flown
    World.launch(state, slot)
end

function World.removePilot(state, slot)
    state.roster[slot], state.planes[slot] = nil, nil
end

-- Starts the next life of a plane. One that its own player flies stays down until the host hears that the player started it, and only that player writes where it flies.
function World.launch(state, slot)
    local plane = state.planes[slot]
    plane.lives = (plane.lives + 1) % 256
    local health = Ranks[Ranks.of(state.roster[slot].score)].health
    if plane.flown then
        Plane.renew(plane, health)
        plane.fallen, plane.late = 1, true
        return
    end

    local x, y, angle = Sky.start(World.rules(state), slot, plane.lives)
    Plane.launch(plane, x, y, angle, health)
end

-- Returns a number from 0 up to 1, the same on every machine for the same seed.
function World.random(state)
    state.seed = (state.seed * 1103515245 + 12345) & 0x7FFFFFFF
    return (state.seed >> 8) / 0x800000
end

-- Runs one step with the commands that the planes hold. The function `rewind` tells where the one who fired a shot saw a plane, or nothing where everyone sees the same moment.
function World.step(state, rewind)
    local rules = World.rules(state)
    local playing = state.phase == 'play'
    for slot = 1, rules.slots do
        local plane = state.planes[slot]
        if plane then
            World.fly(state, slot, plane, playing)
        end
    end

    if playing then
        World.moveShots(state, rules, rewind)
        World.takeLoot(state, rules)
        World.tendBalloons(state)
        World.play(state, rules)
    else
        World.wait(state, rules)
    end
end

-- Moves one plane. A plane that its own player flies brought its place and its shots along already.
function World.fly(state, slot, plane, playing)
    local rank = Ranks.of(state.roster[slot].score)
    if plane.flown then
        World.follow(state, plane, rank, playing)
    elseif Plane.step(plane, playing and plane.command or plane.command & ~Command.fireBit, state.radius, rank) then
        World.shoot(state, plane, rank)
    end

    World.mend(state, plane, rank)
    if plane.fallen == 1 and World.rules(state).respawns and not World.isLate(plane) then
        World.launch(state, slot)
    end
end

-- Tells whether a new life of a plane waits for the player who flies it, who hears of it a moment later.
function World.isLate(plane)
    return plane.flown and plane.life ~= plane.lives
end

-- Counts the times of a plane that its player flies and fires what the player fired since the last step.
function World.follow(state, plane, rank, playing)
    plane.safe = math.max(0, plane.safe - 1)
    if World.isLate(plane) then
        plane.fallen, plane.late = 1, true
        return
    elseif plane.late then
        plane.fallen, plane.late = 0, false
    end

    plane.fallen = plane.fallen > 0 and math.max(1, plane.fallen - 1) or 0
    local fired = (plane.shots - (plane.fired or plane.shots)) % 256
    plane.fired = plane.shots
    if fired > 0 and fired <= World.mostFired and playing and plane.fallen == 0 then
        plane.safe = 0
        for _ = 1, fired do
            World.shoot(state, plane, rank)
        end
    end
end

function World.shoot(state, plane, rank)
    plane.calm = 0
    for _, barrel in ipairs(Guns.barrels(plane, Ranks[rank].barrels)) do
        local x, y, vx, vy = Guns.leave(plane, barrel)
        state.shots[#state.shots + 1] = {x = x, y = y, vx = vx, vy = vy, life = Guns.life, by = plane.slot, lag = plane.lag}
    end
end

-- A power lasts a while. A plane that flies over a base mends once it kept out of the fight for a moment.
function World.mend(state, plane, rank)
    plane.calm = math.min(World.calmTime, plane.calm + 1)
    if plane.powerTime > 0 then
        plane.powerTime = plane.powerTime - 1
        plane.power = plane.powerTime > 0 and plane.power or 0
    end

    local health = Ranks[rank].health
    if plane.fallen == 0 and plane.health < health and plane.calm == World.calmTime and Sky.overBase(World.rules(state), plane.x, plane.y) then
        plane.health = math.min(health, plane.health + 0.5)
    end
end

function World.moveShots(state, rules, rewind)
    local shots, kept = state.shots, 0
    for index = 1, #shots do
        local shot = shots[index]
        shot.x, shot.y, shot.life = shot.x + shot.vx, shot.y + shot.vy, shot.life - 1
        if shot.life > 0 and not World.hit(state, rules, shot, rewind) then
            kept = kept + 1
            shots[kept] = shot
        end
    end
    for index = #shots, kept + 1, -1 do
        shots[index] = nil
    end
end

-- Finds the first plane or balloon that a shot came through in this step, and returns whether it hit one.
function World.hit(state, rules, shot, rewind)
    for slot = 1, rules.slots do
        local plane = state.planes[slot]
        if plane and slot ~= shot.by and plane.fallen == 0 and plane.safe == 0 and World.touches(shot, plane, rewind) then
            World.hurt(state, plane, shot.by)
            return true
        end
    end

    for _, balloon in ipairs(state.balloons) do
        if balloon.health > 0 and Guns.reaches(shot, balloon.x, balloon.y, World.balloonReach) then
            World.hurtBalloon(state, balloon)
            return true
        end
    end
    return false
end

-- Compares a shot with the place of a plane that the pilot who fired saw. No plane flies further than the reach of the first check in the time that a shot looks back.
function World.touches(shot, plane, rewind)
    local x, y, reach = plane.x, plane.y, Plane.radius + Guns.radius
    if rewind and shot.lag > 0 then
        local around = reach + 32 + shot.lag * Plane.fast
        if math.abs(x - shot.x) > around or math.abs(y - shot.y) > around then
            return false
        end
        x, y = rewind(plane.slot, shot.lag)
    end
    return Guns.reaches(shot, x, y, reach)
end

function World.hurt(state, plane, by)
    local damage = Guns.damage
    plane.hits, plane.calm = (plane.hits + 1) % 256, 0
    if plane.shield > 0 then
        plane.shield = math.max(0, plane.shield - damage)
        return
    end

    plane.health = math.max(0, plane.health - damage)
    if plane.health == 0 then
        World.down(state, plane, by)
    end
end

-- Brings a plane down. It drops a part of its stars and loses half of them, and the pilot who hit it last takes three. A duel counts rounds instead, whose point waits for the end of the round.
function World.down(state, plane, by)
    local loser, winner = state.roster[plane.slot], state.roster[by]
    plane.fallen, plane.boost = Plane.fallTime, false
    loser.falls, loser.by = (loser.falls + 1) % 256, by
    if state.mode ~= 'duel' then
        World.scatter(state, plane.x, plane.y, World.star, math.min(12, 3 + loser.score // 6))
        if World.random(state) < 0.5 then
            World.scatter(state, plane.x, plane.y, World.wrench, 1)
        end
        loser.score = loser.score // 2
    end

    if winner then
        winner.downs = math.min(9999, winner.downs + 1)
        winner.score = math.min(9999, winner.score + (state.mode == 'duel' and 0 or 3))
    end
end

function World.scatter(state, x, y, kind, count)
    local turn = World.random(state) * m.tau
    for index = 1, count do
        local angle, reach = turn + index * m.tau / count, count == 1 and 30 or 60 + World.random(state) * 110
        state.loot[#state.loot + 1] = {x = x + m.cos(angle) * reach, y = y + m.sin(angle) * reach, kind = kind, life = World.lootLife, fromX = x, fromY = y}
    end
end

function World.takeLoot(state, rules)
    local loot, kept = state.loot, 0
    for index = 1, #loot do
        local piece = loot[index]
        piece.life = piece.life - 1
        if piece.life > 0 and not World.take(state, rules, piece) then
            kept = kept + 1
            loot[kept] = piece
        end
    end
    for index = #loot, kept + 1, -1 do
        loot[index] = nil
    end
end

-- Gives a piece to the first plane that flies over it, a moment after it fell.
function World.take(state, rules, piece)
    if piece.life > World.lootLife - 20 then
        return false
    end

    for slot = 1, rules.slots do
        local plane = state.planes[slot]
        if plane and plane.fallen == 0 then
            local x, y = plane.x - piece.x, plane.y - piece.y
            if x * x + y * y < World.lootReach * World.lootReach then
                World.gain(state, plane, piece.kind)
                return true
            end
        end
    end
    return false
end

function World.gain(state, plane, kind)
    local pilot = state.roster[plane.slot]
    if kind == World.star then
        pilot.score = math.min(9999, pilot.score + 1)
    elseif kind == World.wrench then
        plane.health = math.min(Ranks[Ranks.of(pilot.score)].health, plane.health + 45)
    elseif kind == World.shield then
        plane.shield = World.shieldSize
    else
        plane.power, plane.powerTime = kind == World.fan and Guns.fan or Guns.rapid, World.powerTime
    end
end

-- Raises a balloon at the first of a few random places that lies far from every other one.
function World.raiseBalloon(state, balloon)
    for _ = 1, 12 do
        local angle, reach = World.random(state) * m.tau, math.sqrt(World.random(state)) * state.radius * World.busy
        balloon.x, balloon.y = m.cos(angle) * reach, m.sin(angle) * reach
        if World.isAlone(state, balloon) then
            break
        end
    end
    balloon.health, balloon.wait = World.balloonHealth, 0
end

function World.isAlone(state, balloon)
    for _, other in ipairs(state.balloons) do
        local x, y = other.x - balloon.x, other.y - balloon.y
        if other ~= balloon and other.health > 0 and x * x + y * y < World.balloonSpace * World.balloonSpace then
            return false
        end
    end
    return true
end

-- A balloon that burst rises again somewhere else after ten seconds.
function World.tendBalloons(state)
    for _, balloon in ipairs(state.balloons) do
        if balloon.wait > 0 then
            balloon.wait = balloon.wait - 1
            if balloon.wait == 0 then
                World.raiseBalloon(state, balloon)
            end
        end
    end
end

function World.hurtBalloon(state, balloon)
    balloon.health = math.max(0, balloon.health - Guns.damage)
    if balloon.health == 0 then
        balloon.wait = 600
        World.scatter(state, balloon.x, balloon.y, World.wrench + math.floor(World.random(state) * 4), 1)
        if state.mode ~= 'duel' then
            World.scatter(state, balloon.x, balloon.y, World.star, 3)
        end
    end
end

function World.play(state, rules)
    state.time = state.time + 1
    if state.time % 30 == 0 then
        state.crown = World.leader(state, rules)
    end

    if state.mode == 'duel' then
        World.playDuel(state, rules)
    elseif rules.time then
        state.timer = state.timer - 1
        if state.timer <= 0 then
            state.winner = World.leader(state, rules)
            state.phase, state.timer = 'over', 480
        end
    end
end

-- The storm closes in after 20 seconds, so no round goes on forever. A round ends once the plane that fell touched the sea, and gives its point to the pilot who still flies, or to nobody when both fell.
function World.playDuel(state, rules)
    if state.time > 1200 then
        state.radius = math.max(rules.smallest, state.radius - 0.9)
    end

    local first, second = state.planes[1], state.planes[2]
    if not first or not second or (first.fallen ~= 60 and second.fallen ~= 60) then
        return
    end

    local slot = first.fallen == 0 and 1 or second.fallen == 0 and 2 or 0
    local winner = state.roster[slot]
    state.winner = slot
    if winner then
        winner.score = winner.score + 1
    end

    if winner and winner.score >= rules.wins then
        state.phase, state.timer = 'over', 360
    else
        state.phase, state.timer = 'point', 100
    end
end

-- Returns the slot of the pilot with the most stars, or 0 while two share the lead.
function World.leader(state, rules)
    local leader, best = 0, 0
    for slot = 1, rules.slots do
        local pilot = state.roster[slot]
        if pilot and pilot.score >= best then
            leader, best = pilot.score == best and 0 or slot, pilot.score
        end
    end
    return leader
end

-- Counts down to the next phase: the start of a round, the next round after a point and the next match after the last one.
function World.wait(state, rules)
    state.timer = state.timer - 1
    if state.timer > 0 then
        return
    end

    if state.phase == 'ready' then
        state.phase, state.timer = 'play', rules.time or 0
    else
        World.reset(state, rules, state.phase == 'over')
    end
end

function World.reset(state, rules, newMatch)
    state.phase, state.timer, state.time, state.radius, state.winner, state.crown = 'ready', rules.ready, 0, rules.radius, 0, 0
    state.shots, state.loot = {}, {}
    for _, balloon in ipairs(state.balloons) do
        World.raiseBalloon(state, balloon)
    end
    for slot = 1, rules.slots do
        local pilot = state.roster[slot]
        if pilot then
            pilot.score, pilot.downs = newMatch and 0 or pilot.score, newMatch and 0 or pilot.downs
            World.launch(state, slot)
        end
    end
end

return World
