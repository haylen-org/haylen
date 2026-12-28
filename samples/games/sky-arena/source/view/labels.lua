-- The names over the planes. Where two of them would run into each other, the one that came later climbs above the other, and it glides there so no name jumps.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local Ranks = require('rules.ranks')

local Labels = {above = 104, bar = 20, space = 6, pace = 16, layer = 8}
Labels.__index = Labels

function Labels.new()
    return setmetatable({widths = {}, lifts = {}, places = {}}, Labels)
end

-- Finds the place of every name. The own plane keeps its own, and the others follow in the order of their slots, which stays the same from frame to frame.
function Labels:arrange(world, shown, own, size, dt)
    local slots, places = {}, {}
    for slot in pairs(shown) do
        if world.planes[slot] and world.roster[slot] and world.planes[slot].fallen == 0 then
            slots[#slots + 1] = slot
        else
            self.lifts[slot], self.places[slot] = nil, nil
        end
    end
    table.sort(slots, function(first, second)
        if (first == own) ~= (second == own) then
            return first == own
        end
        return first < second
    end)

    for _, slot in ipairs(slots) do
        local place = {x = shown[slot].x, y = shown[slot].y - Labels.above, width = self:width(world.roster[slot].name, size), height = size + Labels.bar}
        local wanted = shown[slot].y - Labels.above - Labels.free(place, places)
        local lift = self.lifts[slot] or wanted
        self.lifts[slot] = lift + (wanted - lift) * math.min(1, dt * Labels.pace)
        places[#places + 1] = place
        self.places[slot] = shown[slot].y - Labels.above - self.lifts[slot]
    end
end

-- Moves a place up until it touches none of the places before it, and returns its new height on the map.
function Labels.free(place, places)
    local moved = true
    while moved do
        moved = false
        for _, other in ipairs(places) do
            local near = math.abs(place.x - other.x) < (place.width + other.width) / 2 + Labels.space
            if near and place.y > other.y - other.height and place.y - place.height < other.y then
                place.y, moved = other.y - other.height, true
            end
        end
    end
    return place.y
end

function Labels:width(name, size)
    local known = self.widths[name]
    if not known or known.size ~= size then
        known = {size = size, width = (graphics2d.measureText(Labels.font(), name, {size = size}))}
        self.widths[name] = known
    end
    return known.width
end

function Labels.font()
    return assets.font('fonts/lilita-one-regular.ttf')
end

-- Writes the name of a plane, with its strength once it lost some. The share `clear` tells how much of it the HUD leaves free.
function Labels:draw(plane, pilot, x, size, own, clear)
    local alpha, top = math.floor(clear * 255), self.places[plane.slot]
    if alpha == 0 or not top then
        return
    end

    local outline, layer = string.format('#%02X1E1B33', alpha), Labels.layer
    graphics2d.drawText(Labels.font(), pilot.name, x, top, {size = size, color = string.format('#%02X%s', alpha, own and 'FFC93C' or 'FFFFFF'), outlineWidth = size * 0.16, outlineColor = outline, anchor = {0.5, 1}, layer = layer})

    local health = Ranks[Ranks.of(pilot.score)].health
    if plane.health < health and not own then
        local width, color = size * 3.3, plane.health * 3 < health and 'FF6B4A' or '5CC8FF'
        graphics2d.drawShape({x - width / 2 - 3, top + 3, width + 6, 13}, {radius = 6, color = outline, layer = layer})
        graphics2d.drawShape({x - width / 2, top + 6, width * plane.health / health, 7}, {radius = 3, color = string.format('#%02X%s', alpha, color), layer = layer})
    end
end

return Labels
