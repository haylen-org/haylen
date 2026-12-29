-- The island that the person finds: a green hill with a snowy peak, a valley whose stream feeds a pond, a cape and a bay.
local m = require('haylen.math')

local Start = {noise = m.noise2d(7)}

-- The hills, each with its place, its height and its radius in meters. A negative height is a hollow.
Start.hills = {
    {x = -0.09, z = -0.1, height = 0.098, radius = 0.19},
    {x = -0.1, z = -0.115, height = 0.03, radius = 0.075},
    {x = -0.088, z = -0.068, height = -0.022, radius = 0.045},
    {x = -0.066, z = -0.01, height = -0.012, radius = 0.05},
    {x = -0.01, z = 0.04, height = -0.007, radius = 0.05},
    {x = 0.12, z = -0.12, height = 0.035, radius = 0.15},
    {x = 0.17, z = 0.1, height = 0.012, radius = 0.12},
    {x = 0.075, z = 0.055, height = -0.03, radius = 0.085},
    {x = -0.19, z = 0.13, height = 0.014, radius = 0.1},
    {x = 0.0, z = 0.27, height = -0.03, radius = 0.12},
    {x = 0.275, z = 0.17, height = 0.05, radius = 0.07},
    {x = -0.31, z = -0.14, height = 0.03, radius = 0.05},
}

-- The height of the ground at a point.
function Start.height(x, z)
    local away, angle = math.sqrt(x * x + z * z), math.atan(z, x)
    local shore = 0.285 + 0.028 * math.sin(2 * angle + 0.6) + 0.02 * math.sin(3 * angle + 2.1) + 0.012 * math.sin(5 * angle)
    local land = 1 - m.smoothstep(shore - 0.09, shore + 0.055, away)
    local height = -0.042 + 0.066 * land
    for _, hill in ipairs(Start.hills) do
        local share = math.sqrt((x - hill.x) ^ 2 + (z - hill.z) ^ 2) / hill.radius
        if share < 1 then
            height = height + hill.height * (1 - share * share) ^ 2
        end
    end
    local bumps = Start.noise:fractal(x * 11, z * 11, {octaves = 3})
    return height + bumps * 0.006 * m.smoothstep(0, 0.02, height) + bumps * 0.004 * m.smoothstep(-0.01, -0.03, height)
end

return Start
