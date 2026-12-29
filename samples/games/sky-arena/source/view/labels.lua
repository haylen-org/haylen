-- The names over the planes. Where two of them would run into each other, the one that came later climbs above the other, and it glides there so no name jumps.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local text = require('haylen.text')

local Art = require('view.art')
local Modes = require('rules.modes')
local Ranks = require('rules.ranks')

local Labels = {above = 104, bar = 20, space = 6, pace = 16, layer = 8}
Labels.__index = Labels

function Labels.new()
    return setmetatable({widths = {}, lifts = {}, places = {}, boxes = {}}, Labels)
end

-- Finds the place of every name. The own plane keeps its own, and the others follow in the order of their slots, which stays the same from frame to frame.
function Labels:arrange(world, shown, own, size, dt)
    local count = own and self:arrangeOne(world, shown, own, 0, size, dt) or 0
    for slot = 1, Modes[world.mode].slots do
        if slot ~= own then
            count = self:arrangeOne(world, shown, slot, count, size, dt)
        end
    end
end

-- Finds the place of one name over the `count` boxes before it, and returns how many boxes there are then.
function Labels:arrangeOne(world, shown, slot, count, size, dt)
    local plane, pilot, place = world.planes[slot], world.roster[slot], shown[slot]
    if not (plane and pilot and place) or plane.fallen > 0 then
        self.lifts[slot], self.places[slot] = nil, nil
        return count
    end

    local box, base = self.boxes[count + 1] or {}, place.y - Labels.above
    self.boxes[count + 1] = box
    box.x, box.y, box.width, box.height = place.x, base, self:width(pilot.name, size), size + Labels.bar

    local wanted = base - self:free(box, count)
    local lift = self.lifts[slot] or wanted
    self.lifts[slot] = lift + (wanted - lift) * math.min(1, dt * Labels.pace)
    self.places[slot] = base - self.lifts[slot]
    return count + 1
end

-- Moves a box up until it touches none of the `count` boxes before it, and returns its new height on the map.
function Labels:free(box, count)
    local moved = true
    while moved do
        moved = false
        for index = 1, count do
            local other = self.boxes[index]
            local near = math.abs(box.x - other.x) < (box.width + other.width) / 2 + Labels.space
            if near and box.y > other.y - other.height and box.y - box.height < other.y then
                box.y, moved = other.y - other.height, true
            end
        end
    end
    return box.y
end

function Labels:width(name, size)
    local known = self.widths[name]
    if not known or known.size ~= size then
        known = {size = size, width = (text.measure(Labels.font(), name, {size = size}))}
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

    local outline, layer = Art.tint('1E1B33', alpha), Labels.layer
    graphics2d.drawText(Labels.font(), pilot.name, x, top, {size = size, color = Art.tint(own and 'FFC93C' or 'FFFFFF', alpha), outlineWidth = size * 0.16, outlineColor = outline, anchor = {0.5, 1}, layer = layer})

    local health = Ranks[Ranks.of(pilot.score)].health
    if plane.health < health and not own then
        local width, color = size * 3.3, plane.health * 3 < health and 'FF6B4A' or '5CC8FF'
        graphics2d.drawShape({x - width / 2 - 3, top + 3, width + 6, 13}, {radius = 6, color = outline, layer = layer})
        graphics2d.drawShape({x - width / 2, top + 6, width * plane.health / health, 7}, {radius = 3, color = Art.tint(color, alpha), layer = layer})
    end
end

return Labels
