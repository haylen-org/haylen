-- The three ways to play. The times count steps, 60 in a second, and the sizes count units, about 100 for each rider.
return {
    -- Two riders on a raft that shrinks, until one of them won three rounds. It rolls back.
    duel = {radius = 300, smallest = 140, slots = 2, riders = 2, ready = 100, wins = 3, stars = 0, respawns = false},

    -- A minute and a half to hold the most stars on the raft of the player who hosts. The host decides everything.
    party = {radius = 400, smallest = 400, slots = 8, riders = 4, ready = 100, time = 5400, stars = 5, respawns = true},

    -- An open raft on a dedicated server, where riders come and go and every splash counts. The players predict their own moves.
    arena = {radius = 460, smallest = 460, slots = 12, riders = 6, ready = 0, stars = 0, respawns = true},
}
