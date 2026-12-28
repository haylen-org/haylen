-- The soil of the island: how wet each cell is, how green it grew and how much snow lies on it. Fresh water wets the ground around it, wet ground turns green within seconds and dry ground fades over minutes.
local haylen = require('haylen')
local m = require('haylen.math')

local Grid = require('life.grid')
local config = require('config')

local Soil = haylen.class('Soil')

-- The water that the dew keeps in all land, what the ground loses of the water of its neighbor for each cell and for each meter up, and what it loses in a second.
Soil.dew = 0.34
Soil.fade = 0.075
Soil.climb = 7
Soil.dry = 0.004

-- The depth of water that wets a cell in full and that no grass grows under.
Soil.wet = 0.0005

-- The wetness between which grass comes, how much of it grows and withers in a second, the height over the sea where it starts and the steepest ground that holds it, in meters from a cell to the next.
Soil.grass = {from = 0.42, to = 0.66, grow = 0.22, wither = 0.02, shore = 0.0075, steep = 0.0088}

function Soil:init(land, water)
    self.land, self.water = land, water
    self.wetness = Grid.field(0)
    self.green = Grid.field(0)
    self.snow = Grid.field(0)
end

-- Lets the soil live for some seconds in some of the cells, from the place `first` to the place `last` of the list of the block.
function Soil:live(first, last, seconds)
    local heights, wetness, green, snow, isSea = self.land.heights, self.wetness, self.green, self.snow, self.water.isSea
    local inside, side, grass = Grid.inside, Grid.side, Soil.grass
    for place = first, last do
        local cell = inside[place]
        local height = heights[cell]
        local a, b, c, d = cell + 1, cell - 1, cell + side, cell - side
        if isSea[cell] then
            wetness[cell], green[cell] = 0, math.max(0, green[cell] - 0.5 * seconds)
        else
            local depth = self.water.depths[cell]
            if depth > Soil.wet then
                wetness[cell] = 1
            else
                local reach = math.max(self:draw(a, height), self:draw(b, height), self:draw(c, height), self:draw(d, height), Soil.dew)
                local wet = wetness[cell]
                wetness[cell] = wet < reach and wet + (reach - wet) * math.min(1, 1.5 * seconds) or math.max(reach, wet - Soil.dry * seconds)
            end

            local steepest = math.max(math.abs(heights[a] - heights[b]), math.abs(heights[c] - heights[d])) / 2
            local goal = m.smoothstep(grass.from, grass.to, wetness[cell]) * m.smoothstep(grass.shore, grass.shore + 0.004, height) * (1 - m.smoothstep(grass.steep * 0.8, grass.steep, steepest)) * (1 - snow[cell])
            if depth > 0.0025 then
                goal = 0
            end
            local now = green[cell]
            green[cell] = now < goal and math.min(goal, now + grass.grow * seconds) or math.max(goal, now - grass.wither * seconds)
        end

        local cover = m.smoothstep(config.snowLine - 0.004, config.snowLine + 0.01, height)
        snow[cell] = snow[cell] + (cover - snow[cell]) * math.min(1, 0.8 * seconds)
    end
end

-- The water that a cell draws from the soil of its neighbor.
function Soil:draw(neighbor, height)
    return self.wetness[neighbor] - Soil.fade - math.max(0, height - self.land.heights[neighbor]) * Soil.climb
end

return Soil
