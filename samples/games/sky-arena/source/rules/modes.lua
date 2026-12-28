-- The three ways to fly. The times count steps, 60 in a second, and the sizes count units, about 130 for each plane.
return {
    -- Two pilots in a storm that closes in, until one of them won three rounds. It rolls back.
    duel = {radius = 1500, smallest = 620, slots = 2, planes = 2, balloons = 3, bases = 2, ready = 150, wins = 3, respawns = false},

    -- Three minutes to gather the most stars over the islands of the player who hosts. Each player flies its own plane, and the host decides everything else.
    squad = {radius = 2300, smallest = 2300, slots = 8, planes = 6, balloons = 9, bases = 3, ready = 150, time = 10800, respawns = true},

    -- An open sky on a dedicated server, where pilots come and go. The players predict their own planes.
    arena = {radius = 3900, smallest = 3900, slots = 48, planes = 32, balloons = 26, bases = 4, ready = 0, respawns = true},
}
