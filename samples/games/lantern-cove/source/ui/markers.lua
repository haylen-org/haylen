-- The marks over the beacons that still wait for oil: a flame in a ring with the distance under it, which stays at the edge of the picture while its beacon is out of the view.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local viewport = require('haylen.viewport')

local Markers = {}

Markers.radius = 34
Markers.margin = 90

-- The distance in meters under which a beacon needs no mark.
Markers.near = 14

-- The place of a mark in the safe area for the point of the world, on its edge when the point lies outside of the view or behind the eye.
function Markers.place(camera, point, area)
    local x, y, depth = camera:project(point)
    local middleX, middleY = area.x + area.width / 2, area.y + area.height / 2
    local dx, dy = x - middleX, y - middleY
    if depth <= 0 then
        dx, dy = -dx, math.abs(dy)
    end
    local halfX, halfY = area.width / 2 - Markers.margin, area.height / 2 - Markers.margin
    local over = math.max(math.abs(dx) / halfX, math.abs(dy) / halfY)
    if depth <= 0 or over > 1 then
        dx, dy = dx / over, dy / over
    end
    return middleX + dx, middleY + dy
end

function Markers.draw(cove)
    graphics2d.beginScreen()
    local area = viewport.safeRect()
    local player = cove.player.position
    local bright = cove.player.carried ~= nil or #cove.boat.cargo > 0
    for _, beacon in ipairs(cove.beacons) do
        local distance = beacon.position:distance(player)
        if not beacon.lit and distance > Markers.near then
            local x, y = Markers.place(cove.view.camera, beacon.position + m.vec3(0, 5.4, 0), area)
            Markers.drawOne(x, y, distance, bright and 1 or 0.6)
        end
    end
end

function Markers.drawOne(x, y, distance, alpha)
    local radius = Markers.radius
    local font = assets.font('fonts/lilita-one-regular.ttf')
    graphics2d.drawShape({x - radius, y - radius, radius * 2, radius * 2}, {kind = 'ellipse', color = m.color('#E02F3352'):withAlpha(0.85 * alpha), borderWidth = 4, borderColor = m.color('#FF1E1B33'):withAlpha(alpha)})
    graphics2d.drawVector(assets.vectorImage('ui/icons/flame.svg'), x, y, {width = 42, height = 42, color = m.color('#FFFFFFFF'):withAlpha(alpha)})
    graphics2d.drawText(font, string.format('%d m', math.floor(distance + 0.5)), x, y + radius + 6, {size = 24, color = m.color('#FFFFFFFF'):withAlpha(alpha), outlineWidth = 3, outlineColor = m.color('#FF1E1B33'):withAlpha(alpha), anchor = {0.5, 0}})
end

return Markers
