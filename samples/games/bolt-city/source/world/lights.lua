-- The lights of the city, which come on as it gets dark: the windows and the signs of the buildings, the lamps of the cars and the street lamps around the player.
local assets = require('haylen.assets')
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local Lights = haylen.class('Lights')

-- The buildings whose models hold materials that glow at night.
Lights.models = {'cafe', 'cafe-peach', 'cinema', 'clock-tower', 'greenhouse', 'market', 'office', 'office-peach', 'terrace', 'terrace-rose', 'terrace-sea', 'tower', 'tower-cream', 'tower-mint', 'warehouse', 'warehouse-brick', 'bandstand', 'crane'}

-- The most street lamps that shine at once, and the seconds between two picks of the nearest ones.
Lights.most = {rich = 22, plain = 8}
Lights.pick = 0.4

-- The darkness from which the lamps shine.
Lights.dusk = 0.25

function Lights:init(districts)
    self.districts = districts
    self.glows = {}
    for _, name in ipairs(Lights.models) do
        self:gather('models/buildings/' .. name .. '.glb')
    end
    for _, district in ipairs(config.districts) do
        self:gather('skyline/' .. district.name .. '.glb')
    end
    for _, values in pairs(config.cars) do
        self:gather(values.model)
    end
    self:gather('models/props/lamp.glb')
    self.lit = {}
    self.wait = 0
    self.most = Lights.most.rich
    districts:on('unloading', function(_, parts) self:forget(parts) end)
end

function Lights:gather(path)
    for _, material in ipairs(assets.load(path).materials) do
        if material.emissiveStrength > 0 and material.emissiveColor.r + material.emissiveColor.g + material.emissiveColor.b > 0 then
            table.insert(self.glows, {material = material, strength = material.emissiveStrength})
        end
    end
end

function Lights:setDetail(rich)
    self.most = rich and Lights.most.rich or Lights.most.plain
end

function Lights:update(dt, darkness, eye)
    local glow = m.smoothstep(0.15, 0.8, darkness)
    if glow ~= self.glow then
        self.glow = glow
        for _, light in ipairs(self.glows) do
            light.material.emissiveStrength = light.strength * glow
        end
    end
    self.wait = self.wait - dt
    if self.wait <= 0 then
        self.wait = Lights.pick
        self:pickLamps(darkness > Lights.dusk and self.most or 0, eye)
    end
end

-- Turns on the lamps nearest to the eye and turns off the others.
function Lights:pickLamps(count, eye)
    local near = {}
    if count > 0 then
        for _, parts in pairs(self.districts.parts) do
            for _, lamp in ipairs(parts.lamps) do
                lamp.distance = lamp.place:distance(eye)
                near[#near + 1] = lamp
            end
        end
        table.sort(near, function(a, b) return a.distance < b.distance end)
    end
    local wanted = {}
    for index = 1, math.min(count, #near) do
        wanted[near[index]] = true
    end
    for lamp in pairs(self.lit) do
        if not wanted[lamp] then
            lamp.light:set('visible', false)
        end
    end
    for lamp in pairs(wanted) do
        if not self.lit[lamp] then
            lamp.light:set('visible', true)
        end
    end
    self.lit = wanted
end

function Lights:forget(parts)
    for _, lamp in ipairs(parts.lamps) do
        self.lit[lamp] = nil
    end
end

return Lights
