-- The rules of a match over a plain table of its state, so the snapshots of a duel save it whole and the hosts of the other modes share it field by field.
local Modes = require('rules.modes')
local Rider = require('rules.rider')

local World = {knock = 9, parry = 7, starRadius = 26}

function World.new(mode, seed)
    local rules = Modes[mode]
    local state = {mode = mode, radius = rules.radius, phase = rules.ready > 0 and 'ready' or 'play', timer = rules.ready, winner = 0, time = 0, seed = seed, riders = {}, stars = {}}
    for index = 1, rules.stars do
        state.stars[index] = {x = 0, y = 0, present = false}
    end
    return state
end

function World.rules(state)
    return Modes[state.mode]
end

function World.addRider(state, slot)
    local rider = Rider.new(slot)
    Rider.place(rider, slot, World.rules(state).slots, state.radius)
    rider.safe = Rider.safeTime
    state.riders[slot] = rider
    return rider
end

function World.removeRider(state, slot)
    state.riders[slot] = nil
end

-- Returns a number from 0 up to 1, the same on every machine for the same seed.
function World.random(state)
    state.seed = (state.seed * 1103515245 + 12345) & 0x7FFFFFFF
    return state.seed / 0x80000000
end

-- Runs one step with the commands that the riders hold.
function World.step(state)
    local rules = World.rules(state)
    local playing = state.phase == 'play'
    for slot = 1, rules.slots do
        local rider = state.riders[slot]
        if rider then
            Rider.step(rider, playing and rider.command or 0)
            Rider.count(rider, 'hitTime')
        end
    end

    World.collide(state, rules)
    for slot = 1, rules.slots do
        local rider = state.riders[slot]
        if rider then
            World.watchEdge(state, rules, rider)
        end
    end

    if playing then
        World.play(state, rules)
    else
        World.wait(state, rules)
    end
end

function World.collide(state, rules)
    for first = 1, rules.slots do
        local rider = state.riders[first]
        for second = first + 1, rules.slots do
            local other = state.riders[second]
            if rider and other and rider.fallen == 0 and other.fallen == 0 and rider.safe == 0 and other.safe == 0 then
                World.touch(rider, other)
            end
        end
    end
end

-- Parts two riders that overlap and lets them bounce off each other, before a dash of either one strikes.
function World.touch(rider, other)
    local x, y = other.x - rider.x, other.y - rider.y
    local distance = math.sqrt(x * x + y * y)
    if distance >= Rider.radius * 2 then
        return
    end

    if distance < 0.01 then
        x, y, distance = 1, 0, 1
    end

    x, y = x / distance, y / distance
    local overlap = (Rider.radius * 2 - distance) / 2
    rider.x, rider.y, other.x, other.y = rider.x - x * overlap, rider.y - y * overlap, other.x + x * overlap, other.y + y * overlap

    local dashes, otherDashes = rider.dash > 0, other.dash > 0
    local approach = (rider.vx - other.vx) * x + (rider.vy - other.vy) * y
    if approach > 0 then
        rider.vx, rider.vy, other.vx, other.vy = rider.vx - x * approach, rider.vy - y * approach, other.vx + x * approach, other.vy + y * approach
    end

    if dashes then
        World.strike(rider, other, x, y)
    end
    if otherDashes then
        World.strike(other, rider, -x, -y)
    end
end

-- A dash throws the other rider away, unless its guard is up, which throws back the one that dashed.
function World.strike(rider, other, x, y)
    rider.dash = 0
    local thrown, by, speed, stun = other, rider, World.knock, 18
    if other.guard then
        thrown, by, speed, stun = rider, other, -World.parry, 45
        other.stamina = other.stamina / 2
    end

    thrown.vx, thrown.vy = x * speed, y * speed
    thrown.stun, thrown.guard = stun, false
    thrown.hits = (thrown.hits + 1) % 256
    thrown.hitBy, thrown.hitTime = by.slot, 180
end

-- A rider that fell into the water comes back after a while in the modes where it does.
function World.watchEdge(state, rules, rider)
    if rider.fallen == 1 and rules.respawns then
        Rider.place(rider, rider.slot, rules.slots, state.radius)
        rider.safe = Rider.safeTime
    elseif Rider.fall(rider, state.radius) then
        rider.falls = (rider.falls + 1) % 256
        World.countFall(state, rider)
    end
end

-- Counts a fall: the rider that threw another one scores in the arena, and stars go back to the raft in a party.
function World.countFall(state, rider)
    if state.phase ~= 'play' then
        return
    end

    if state.mode == 'party' then
        rider.score = rider.score // 2
    elseif state.mode == 'arena' then
        local by = rider.hitTime > 0 and state.riders[rider.hitBy]
        if by then
            by.score = math.min(9999, by.score + 1)
        end
    end
end

function World.play(state, rules)
    state.time = state.time + 1
    if state.mode == 'duel' then
        World.playDuel(state, rules)
    elseif state.mode == 'party' then
        World.playParty(state, rules)
    end
end

-- The raft shrinks after 15 seconds, so no round goes on forever. A round ends with the first splash.
function World.playDuel(state, rules)
    if state.time > 900 then
        state.radius = math.max(rules.smallest, state.radius - 0.2)
    end

    local first, second = state.riders[1], state.riders[2]
    if not first or not second or (first.fallen == 0 and second.fallen == 0) then
        return
    end

    local winner = first.fallen == 0 and first or second.fallen == 0 and second
    state.winner = winner and winner.slot or 0
    if winner then
        winner.score = winner.score + 1
    end
    if winner and winner.score == rules.wins then
        state.phase, state.timer = 'over', 300
    else
        state.phase, state.timer = 'point', 120
    end
end

function World.playParty(state, rules)
    for index, star in ipairs(state.stars) do
        if star.present then
            World.takeStar(state, rules, star)
        elseif (state.time + index * 37) % 150 == 0 then
            World.placeStar(state, star)
        end
    end

    state.timer = state.timer - 1
    if state.timer <= 0 then
        state.winner = World.leader(state, rules)
        state.phase, state.timer = 'over', 480
    end
end

-- Tries one place, and a place off the raft or on another star waits for the next turn of the star.
function World.placeStar(state, star)
    local reach = state.radius * 0.85
    local x, y = (World.random(state) * 2 - 1) * reach, (World.random(state) * 2 - 1) * reach
    if x * x + y * y <= reach * reach and World.isClear(state, x, y) then
        star.x, star.y, star.present = x, y, true
    end
end

-- Tells whether a star at a point would touch no other star.
function World.isClear(state, x, y)
    local reach = World.starRadius * 3
    for _, star in ipairs(state.stars) do
        if star.present and (star.x - x) ^ 2 + (star.y - y) ^ 2 < reach * reach then
            return false
        end
    end
    return true
end

function World.takeStar(state, rules, star)
    local reach = Rider.radius + World.starRadius
    for slot = 1, rules.slots do
        local rider = state.riders[slot]
        if rider and rider.fallen == 0 and rider.stun == 0 then
            local x, y = rider.x - star.x, rider.y - star.y
            if x * x + y * y < reach * reach then
                rider.score, star.present = rider.score + 1, false
                return
            end
        end
    end
end

-- Returns the slot of the rider with the most points, or 0 when two share the lead.
function World.leader(state, rules)
    local leader, best = 0, -1
    for slot = 1, rules.slots do
        local rider = state.riders[slot]
        if rider and rider.score >= best then
            leader, best = rider.score == best and 0 or slot, rider.score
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
    state.phase, state.timer, state.time, state.radius, state.winner = 'ready', rules.ready, 0, rules.radius, 0
    for _, star in ipairs(state.stars) do
        star.present = false
    end
    for slot = 1, rules.slots do
        local rider = state.riders[slot]
        if rider then
            Rider.place(rider, slot, rules.slots, state.radius)
            rider.score = newMatch and 0 or rider.score
        end
    end
end

return World
