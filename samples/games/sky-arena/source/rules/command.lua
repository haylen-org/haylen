-- What a player asks of its plane in one step, packed into the 13 bits that travel over the network: the heading that it wants, one of 1024 around the circle, the guns and the boost.
local m = require('haylen.math')

local Command = {count = 1024, none = 0, fireBit = 2048, boostBit = 4096, limit = 8191, size = 2}

-- Packs a direction, which may be zero to keep the course, and the two buttons.
function Command.pack(x, y, fire, boost)
    local heading = 0
    if x * x + y * y > 0.06 then
        heading = Command.heading(m.atan2(y, x))
    end
    return heading | (fire and Command.fireBit or 0) | (boost and Command.boostBit or 0)
end

function Command.heading(angle)
    return math.floor(angle / m.tau * Command.count + 0.5) % Command.count + 1
end

-- Returns the angle that the player wants, or nothing to keep the course, and whether the guns and the boost are on.
function Command.unpack(command)
    local heading = command & 2047
    local angle = heading > 0 and heading <= Command.count and (heading - 1) * m.tau / Command.count or nil
    return angle, command & Command.fireBit ~= 0, command & Command.boostBit ~= 0
end

function Command.write(command)
    return string.pack('<I2', command)
end

-- Reads one command of a text that holds several, and keeps it within its bits.
function Command.read(text, index)
    return string.unpack('<I2', text, (index - 1) * Command.size + 1) & Command.limit
end

return Command
