-- The numbers of the island that several parts share, in meters, seconds and hours. The still sea is the height 0 of the world, and the middle of the island its origin.
local config = {}

-- The block of land and sea: its radius, the cells of its grid along each side, the lowest bed, the highest peak and how fast the ground may climb from a cell to the next before it slides.
config.land = {radius = 0.4, cells = 64, bed = -0.045, peak = 0.15, steepest = 0.0084}

-- Where the block stands: the bottom of its cut, the top of the table and the floor of the terrace.
config.stand = {cut = -0.108, table = -0.138, floor = -0.89}

-- The height at which the peaks keep their snow.
config.snowLine = 0.098

-- The hours at which the sun rises and sets, twelve apart as on the arch, the seconds that a whole day takes and the hour at which the person finds the island.
config.day = {sunrise = 6, sunset = 18, seconds = 180, start = 9}

return config
