-- The simulation of the match: players that walk in an arena, in whole numbers.
local Arena = {width = 800, height = 480, speed = 4}

function Arena.newPlayer(slot)
    return {x = 200 * slot, y = 240}
end

-- Moves one player by the buttons of one step, one bit for each direction.
function Arena.move(player, buttons)
    local right = (buttons & 1) - ((buttons >> 1) & 1)
    local down = ((buttons >> 2) & 1) - ((buttons >> 3) & 1)
    player.x = math.max(0, math.min(Arena.width, player.x + right * Arena.speed))
    player.y = math.max(0, math.min(Arena.height, player.y + down * Arena.speed))
end

return Arena
