-- What a player asks of its rider in one step, packed into the 7 bits that travel over the network: a direction out of 16, the dash and the guard.
local m = require('haylen.math')

local Command = {count = 16, none = 0, dashBit = 32, guardBit = 64, limit = 127}

-- The functions of `haylen.math` give the same bits on every platform, so every player moves by the same directions.
function Command.makeDirections()
    local directions = {}
    for index = 1, Command.count do
        local angle = (index - 1) * m.tau / Command.count
        directions[index] = {x = m.cos(angle), y = m.sin(angle)}
    end
    return directions
end

Command.directions = Command.makeDirections()

function Command.pack(x, y, dash, guard)
    local direction = 0
    if x * x + y * y > 0.1 then
        direction = math.floor(m.atan2(y, x) / m.tau * Command.count + 0.5) % Command.count + 1
    end
    return direction | (dash and Command.dashBit or 0) | (guard and Command.guardBit or 0)
end

-- Returns the direction from 1 to 16, or 0 without one, and whether the player dashes and guards.
function Command.unpack(command)
    return math.min(command & 31, Command.count), command & Command.dashBit ~= 0, command & Command.guardBit ~= 0
end

return Command
