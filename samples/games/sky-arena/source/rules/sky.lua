-- The places of the map that the rules know: the air bases, where planes start and mend, on a ring around the middle.
local m = require('haylen.math')

local Sky = {baseReach = 330, ring = 0.48}

-- Returns the place of a base of a sky and the angle that its runway points to. The picture of a base shows a level runway, so planes leave to the right from the bases on the left and to the left from the others.
function Sky.base(rules, index)
    local angle = (index - 0.5) * m.tau / rules.bases + (rules.bases == 2 and m.pi / 2 or 0)
    local reach = rules.radius * Sky.ring
    local x, y = m.cos(angle) * reach, m.sin(angle) * reach
    return x, y, x < 0 and 0 or m.pi
end

-- Tells whether a place is over one of the bases.
function Sky.overBase(rules, x, y)
    for index = 1, rules.bases do
        local baseX, baseY = Sky.base(rules, index)
        local offX, offY = x - baseX, y - baseY
        if offX * offX + offY * offY < Sky.baseReach * Sky.baseReach then
            return true
        end
    end
    return false
end

-- Returns where the plane of a slot starts one of its lives: over the runway of a base, beside the planes that start there with it.
function Sky.start(rules, slot, life)
    local x, y, angle = Sky.base(rules, (slot - 1 + life) % rules.bases + 1)
    local row = (slot - 1) // rules.bases % 9
    return x + m.cos(angle) * (row * 120 - 480), y + (row % 2 * 2 - 1) * 34, angle
end

return Sky
