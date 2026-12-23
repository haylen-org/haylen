-- The objects that a host shares with the players of its match, with the bits of each field.
local Profile = require('matches.profile')
local Rider = require('rules.rider')

local Replica = {phases = {'ready', 'play', 'point', 'over'}}

Replica.rider = {
    {name = 'slot', kind = 'integer', min = 1, max = 16},
    {name = 'name', kind = 'string', maxSize = 24},
    {name = 'skin', kind = 'integer', min = 1, max = Profile.skins},
    {name = 'x', min = -1000, max = 1000, precision = 0.05, interpolate = true, snapDistance = 150},
    {name = 'y', min = -1000, max = 1000, precision = 0.05, interpolate = true, snapDistance = 150},
    {name = 'direction', kind = 'integer', min = 0, max = 16},
    {name = 'facing', kind = 'integer', min = 1, max = 16},
    {name = 'dash', kind = 'integer', min = 0, max = 15},
    {name = 'guard', kind = 'bool'},
    {name = 'stun', kind = 'integer', min = 0, max = 63},
    {name = 'fallen', kind = 'integer', min = 0, max = 127},
    {name = 'safe', kind = 'integer', min = 0, max = 63},
    {name = 'hits', kind = 'integer', min = 0, max = 255},
    {name = 'falls', kind = 'integer', min = 0, max = 255},
    {name = 'score', kind = 'integer', min = 0, max = 9999},
}

-- The player of a party writes its own command, which reaches the host as a field like any other.
Replica.command = {name = 'command', kind = 'integer', min = 0, max = 127, writer = 'owner'}

-- A player that predicts needs the rest of its own state too, with the step of the server that it belongs to.
Replica.prediction = {
    {name = 'vx', min = -32, max = 32, precision = 0.005, audience = 'owner'},
    {name = 'vy', min = -32, max = 32, precision = 0.005, audience = 'owner'},
    {name = 'pause', kind = 'integer', min = 0, max = 63, audience = 'owner'},
    {name = 'stamina', min = 0, max = Rider.guardTime, precision = 0.5, audience = 'owner'},
    {name = 'step', kind = 'integer', min = 0, max = 0x7FFFFFFF, audience = 'owner'},
}

Replica.star = {
    {name = 'slot', kind = 'integer', min = 1, max = 16},
    {name = 'x', min = -1000, max = 1000, precision = 0.5},
    {name = 'y', min = -1000, max = 1000, precision = 0.5},
    {name = 'present', kind = 'bool'},
}

Replica.match = {
    {name = 'phase', kind = 'integer', min = 1, max = 4},
    {name = 'timer', kind = 'integer', min = 0, max = 8191},
    {name = 'winner', kind = 'integer', min = 0, max = 16},
}

-- Returns the types of the match of a mode, which the host and the players describe alike.
function Replica.types(mode)
    local fields = table.move(Replica.rider, 1, #Replica.rider, 1, {})
    if mode == 'arena' then
        table.move(Replica.prediction, 1, #Replica.prediction, #fields + 1, fields)
    else
        fields[#fields + 1] = Replica.command
    end
    return {{name = 'rider', priority = 2, fields = fields}, {name = 'star', fields = Replica.star}, {name = 'match', fields = Replica.match}}
end

function Replica.phaseNumber(phase)
    for number, name in ipairs(Replica.phases) do
        if name == phase then
            return number
        end
    end
end

return Replica
