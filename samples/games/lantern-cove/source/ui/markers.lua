-- The marks over the beacons that still wait for oil, a flame in a ring with the distance under it, over the barrel that a crab goes for, a barrel in a red ring, and over the empty place at the camp of a buried barrel, with the day that brings it back. A mark stays at the edge of the picture while what it marks is out of the view.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local localization = require('haylen.localization')
local m = require('haylen.math')
local viewport = require('haylen.viewport')

local Barrel = require('entities.barrel')

local Markers = {}

Markers.radius = 34
Markers.margin = 90

-- The distance in meters under which a beacon needs no mark.
Markers.near = 14

-- The distance in meters from which the empty place of a buried barrel shows its mark.
Markers.camp = 45

-- The place of a mark in the safe area for the point of the world, on its edge when the point lies outside of the view or behind the eye, with the angle toward it then.
function Markers.place(camera, point, area)
    local x, y, depth = camera:project(point)
    local middleX, middleY = area.x + area.width / 2, area.y + area.height / 2
    local dx, dy = x - middleX, y - middleY
    if depth <= 0 then
        dx, dy = -dx, math.abs(dy)
    end
    local halfX, halfY = area.width / 2 - Markers.margin, area.height / 2 - Markers.margin
    local over = math.max(math.abs(dx) / halfX, math.abs(dy) / halfY)
    local angle = nil
    if depth <= 0 or over > 1 then
        dx, dy = dx / over, dy / over
        angle = math.atan(dy, dx)
    end
    return middleX + dx, middleY + dy, angle
end

-- A tip on the rim of a mark at the edge of the picture, which points out of it toward what the mark names.
function Markers.drawTip(x, y, angle, color)
    local out = m.vec2(math.cos(angle), math.sin(angle))
    local side = m.vec2(-out.y, out.x)
    local middle = m.vec2(x, y)
    local base, tip = middle + out * (Markers.radius + 5), middle + out * (Markers.radius + 23)
    graphics2d.drawPolygon({base + side * 15, tip, base - side * 15}, color)
end

function Markers.draw(cove)
    graphics2d.beginScreen()
    local area = viewport.safeRect()
    local player = cove.player.position
    local bright = cove.player.carried ~= nil or #cove.boat.cargo > 0
    for _, beacon in ipairs(cove.beacons) do
        local distance = beacon.position:distance(player)
        if not beacon.lit and distance > Markers.near then
            local x, y, angle = Markers.place(cove.view.camera, beacon.position + m.vec3(0, 5.4, 0), area)
            Markers.drawOne('flame', '#E02F3352', x, y, angle, Markers.meters(distance), bright and 1 or 0.6)
        end
    end
    for _, crab in ipairs(cove.raid.crabs) do
        if crab.prey then
            local x, y, angle = Markers.place(cove.view.camera, crab.prey.position + m.vec3(0, 1.6, 0), area)
            Markers.drawOne('barrel', '#E0F0473E', x, y, angle, Markers.meters(crab.prey.position:distance(player)), 1)
        end
    end
    for _, barrel in ipairs(cove.barrels) do
        if barrel.state == Barrel.states.buried and barrel.home:distance(player) < Markers.camp then
            local x, y, angle = Markers.place(cove.view.camera, barrel.home + m.vec3(0, 1, 0), area)
            Markers.drawOne('barrel', '#E02F3352', x, y, angle, localization.text('hud.day', {day = barrel.returnDay}), 0.6)
        end
    end
end

function Markers.meters(distance)
    return string.format('%d m', math.floor(distance + 0.5))
end

function Markers.drawOne(icon, color, x, y, angle, caption, alpha)
    local radius = Markers.radius
    if angle then
        Markers.drawTip(x, y, angle, m.color('#FF1E1B33'):withAlpha(alpha))
    end
    local font = assets.font('fonts/lilita-one-regular.ttf')
    graphics2d.drawShape({x - radius, y - radius, radius * 2, radius * 2}, {kind = 'ellipse', color = m.color(color):withAlpha(0.85 * alpha), borderWidth = 4, borderColor = m.color('#FF1E1B33'):withAlpha(alpha)})
    graphics2d.drawVector(assets.vectorImage('ui/icons/' .. icon .. '.svg'), x, y, {width = 42, height = 42, color = m.color('#FFFFFFFF'):withAlpha(alpha)})

    -- The caption stands under the mark, and over it where the tip points down.
    local down = angle and math.sin(angle) > 0.5
    graphics2d.drawText(font, caption, x, down and y - radius - 34 or y + radius + 6, {size = 24, color = m.color('#FFFFFFFF'):withAlpha(alpha), outlineWidth = 3, outlineColor = m.color('#FF1E1B33'):withAlpha(alpha), anchor = {0.5, 0}})
end

return Markers
