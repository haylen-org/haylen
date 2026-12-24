-- The map of the cove and the tuning values that the systems of the game share, in meters, seconds and radians.
return {
    -- The terrain is a square around the middle of the main island, whose bed lies this far under the sea.
    terrain = {size = 192, resolution = 257, chunkCells = 32, height = 16, bed = -4},

    -- Each island has the radius of its shore and the height of its ground, and the first one is where the lamplighter lives.
    islands = {
        {x = 0, z = 0, radius = 36, height = 2.2},
        {x = -62, z = -38, radius = 14, height = 2},
        {x = 58, z = -50, radius = 15, height = 2.4},
        {x = 48, z = 58, radius = 13, height = 1.8},
    },
    hills = {
        {x = -10, z = -13, radius = 18, height = 7},
        {x = 17, z = -9, radius = 11, height = 2.2},
        {x = -62, z = -38, radius = 10, height = 2.4},
        {x = 60, z = -52, radius = 10, height = 3.4},
        {x = 48, z = 58, radius = 9, height = 1.6},
    },

    -- The flat places, which blend into the ground around them over the meters of their edge.
    flats = {
        {x = 4, z = 15, radius = 8, edge = 6, height = 2.1},
        {x = 8, z = 32, radius = 2, edge = 4, height = 0.72},
        {x = -10, z = -13, radius = 3, edge = 4, height = 9},
        {x = -62, z = -38, radius = 3, edge = 4, height = 4.2},
        {x = 60, z = -52, radius = 3, edge = 4, height = 5.6},
        {x = 48, z = 58, radius = 3, edge = 4, height = 3.2},
    },

    -- The worn paths of the main island, from the dock through the camp to the beacon on the hill.
    paths = {
        {{8, 33}, {7, 26}, {4, 18}, {2, 12}, {-3, 6}, {-9, 1}, {-15, -5}, {-10, -11}},
        {{4, 16}, {12, 14}, {20, 8}},
    },

    beacons = {{x = -10, z = -13, island = 1}, {x = -62, z = -38, island = 2}, {x = 60, z = -52, island = 3}, {x = 48, z = 58, island = 4}},
    camp = {x = 4, z = 15},
    cottage = {x = -2.5, z = 13.5, turn = 0.9},
    start = {x = 6.5, z = 19},
    dock = {x = 8, z = 37, top = 0.76, length = 8, width = 2.4},
    mooring = {x = 10.6, z = 38, turn = 0},

    -- The seconds of each phase of a day, which starts with the day already bright.
    day = {dawn = 20, day = 150, dusk = 22, night = 95, start = 24},

    player = {speed = 5.4, carrySpeed = 3.9, swimSpeed = 2.3, jump = 5.2, slope = 52, hearts = 5, mercy = 1.4, rest = 14, strikeReach = 2.1, strikeTime = 0.5, strikeHit = 0.24, reach = 2.2, swimDepth = 0.9},
    boat = {thrust = 7800, boarding = 3.4, landing = 5, limit = 86},
    beacon = {reach = 2.9, light = 15},

    -- The crabs at once on each island on the first night, how many more every night brings and the most of all, the seconds between two and how much faster every night and every lit beacon make them come. A strike hits after its wind-up, when the claws of the clip are down. A barrel that one buries comes back at the dawn of so many days later.
    crabs = {perIsland = {7, 4, 5, 4}, morePerNight = 0.3, most = 9, interval = 1.65, fasterPerNight = 0.025, fasterPerBeacon = 0.04, speed = 3.1, chase = 17, reach = 1.35, windUp = 0.65, recover = 0.7, health = 2, damage = 1, buriedDays = 2},

    -- Long gentle swells with a short chop across them, low enough that the sea never climbs over the dock.
    waves = {
        {direction = {1, 0.35}, wavelength = 17, amplitude = 0.13, steepness = 0.35},
        {direction = {-0.5, 1}, wavelength = 8.5, amplitude = 0.07, steepness = 0.4},
        {direction = {0.8, -0.7}, wavelength = 4.2, amplitude = 0.03, steepness = 0.4},
    },
}
