-- The objects that a host shares with the players of its match, with the bits of each field. The places are vectors here, since the replicator measures the distance of a player to them, and plain numbers in the rules.
local m = require('haylen.math')

local Plane = require('rules.plane')
local Profile = require('matches.profile')

-- A player receives what is closer than `reach`, a little more than its screen shows. The value `limit` bounds every place of the largest sky.
local Replica = {phases = {'ready', 'play', 'point', 'over'}, reach = 2100, limit = 4600}

Replica.pilot = {
    {name = 'slot', kind = 'integer', min = 1, max = 48},
    {name = 'name', kind = 'string', maxSize = Profile.nameSize},
    {name = 'livery', kind = 'integer', min = 1, max = Profile.liveries},
    {name = 'score', kind = 'integer', min = 0, max = 9999},
    {name = 'downs', kind = 'integer', min = 0, max = 9999},
    {name = 'falls', kind = 'integer', min = 0, max = 255},
    {name = 'by', kind = 'integer', min = 0, max = 48},
}

-- How a plane flies, which the host writes in the arena and the player of the plane in a squad.
Replica.flight = {
    {name = 'place', kind = 'vec2', min = -Replica.limit, max = Replica.limit, precision = 0.05, interpolate = true, snapDistance = 320},
    {name = 'angle', min = 0, max = m.tau, precision = 0.0005, interpolate = true, snapDistance = 3},
    {name = 'speed', min = 0, max = 16, precision = 0.005},
    {name = 'boost', kind = 'boolean'},
    {name = 'shots', kind = 'integer', min = 0, max = 255},
}

-- What happens to a plane, which only the host decides.
Replica.fate = {
    {name = 'slot', kind = 'integer', min = 1, max = 48},
    {name = 'health', min = 0, max = 150, precision = 0.5},
    {name = 'shield', kind = 'integer', min = 0, max = 60},
    {name = 'power', kind = 'integer', min = 0, max = 2},
    {name = 'powerTime', kind = 'integer', min = 0, max = 720, audience = 'owner'},
    {name = 'hits', kind = 'integer', min = 0, max = 255},
    {name = 'lives', kind = 'integer', min = 0, max = 255},
    {name = 'fallen', kind = 'integer', min = 0, max = Plane.fallTime},
    {name = 'safe', kind = 'integer', min = 0, max = Plane.safeTime},
}

-- A player that predicts needs the rest of its own state too, with the step of the server that it belongs to.
Replica.prediction = {
    {name = 'turn', min = -0.06, max = 0.06, precision = 0.00002, audience = 'owner'},
    {name = 'fuel', kind = 'integer', min = 0, max = Plane.fuel, audience = 'owner'},
    {name = 'dry', kind = 'boolean', audience = 'owner'},
    {name = 'pause', kind = 'integer', min = 0, max = 15, audience = 'owner'},
    {name = 'step', kind = 'integer', min = 0, max = 0x7FFFFFFF, audience = 'owner'},
}

-- A player who flies its own plane also tells which life it flies and which step it sees the others in.
Replica.ownership = {
    {name = 'life', kind = 'integer', min = 0, max = 255, writer = 'owner'},
    {name = 'seen', kind = 'integer', min = 0, max = 0x7FFFFFFF, writer = 'owner'},
}

Replica.loot = {
    {name = 'place', kind = 'vec2', min = -Replica.limit, max = Replica.limit, precision = 0.5},
    {name = 'from', kind = 'vec2', min = -Replica.limit, max = Replica.limit, precision = 2},
    {name = 'kind', kind = 'integer', min = 1, max = 5},
}

Replica.balloon = {
    {name = 'place', kind = 'vec2', min = -Replica.limit, max = Replica.limit, precision = 0.5},
    {name = 'health', kind = 'integer', min = 0, max = 30},
}

Replica.match = {
    {name = 'phase', kind = 'integer', min = 1, max = 4},
    {name = 'timer', kind = 'integer', min = 0, max = 16383},
    {name = 'winner', kind = 'integer', min = 0, max = 48},
    {name = 'crown', kind = 'integer', min = 0, max = 48},
    {name = 'crownPlace', kind = 'vec2', min = -Replica.limit, max = Replica.limit, precision = 40},
}

-- Returns the types of the match of a mode, which the host and the players describe alike.
function Replica.types(mode)
    return {
        {name = 'plane', position = 'place', radius = Replica.reach, priority = 3, fields = Replica.fieldsOf(mode, 'plane')},
        {name = 'loot', position = 'place', radius = Replica.reach, fields = Replica.loot},
        {name = 'balloon', position = 'place', radius = Replica.reach, fields = Replica.balloon},
        {name = 'pilot', priority = 0.5, fields = Replica.pilot},
        {name = 'match', fields = Replica.match},
    }
end

-- Returns the fields of a type in the match of a mode.
function Replica.fieldsOf(mode, type)
    if type ~= 'plane' then
        return Replica[type]
    end

    local fields = table.move(Replica.fate, 1, #Replica.fate, 1, {})
    for _, field in ipairs(Replica.flight) do
        fields[#fields + 1] = mode == 'arena' and field or Replica.ownedBy(field)
    end
    for _, field in ipairs(mode == 'arena' and Replica.prediction or Replica.ownership) do
        fields[#fields + 1] = field
    end
    return fields
end

-- Returns a copy of a field that the owner of the object writes.
function Replica.ownedBy(field)
    local copy = {writer = 'owner'}
    for key, value in pairs(field) do
        copy[key] = value
    end
    return copy
end

function Replica.phaseNumber(phase)
    for number, name in ipairs(Replica.phases) do
        if name == phase then
            return number
        end
    end
end

return Replica
