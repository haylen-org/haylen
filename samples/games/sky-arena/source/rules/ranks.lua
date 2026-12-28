-- The ranks that a pilot climbs with its stars. Each one gives the plane more strength, faster guns and one more barrel now and then.
local Ranks = {
    {stars = 0, health = 100, pause = 10, barrels = 2},
    {stars = 12, health = 110, pause = 9, barrels = 2},
    {stars = 30, health = 120, pause = 9, barrels = 3},
    {stars = 60, health = 135, pause = 8, barrels = 3},
    {stars = 100, health = 150, pause = 7, barrels = 4},
}

-- Returns the number of the rank that a score reaches.
function Ranks.of(score)
    local rank = 1
    while rank < #Ranks and score >= Ranks[rank + 1].stars do
        rank = rank + 1
    end
    return rank
end

return Ranks
