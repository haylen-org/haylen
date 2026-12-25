-- The marks over the beacons that still wait for oil, a flame in a ring with the distance under it, over the barrel that a crab goes for, a barrel in a red ring, and over the empty place at the camp of a buried barrel, with the day that brings it back. A mark stays at the edge of the picture while what it marks is out of the view, and the marks there keep clear of each other.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local localization = require('haylen.localization')
local m = require('haylen.math')
local viewport = require('haylen.viewport')

local Barrel = require('entities.barrel')

local Markers = {}

Markers.radius = 34
Markers.margin = 90

-- The room along the edge of the picture between the middles of two marks, which holds the caption of each.
Markers.room = 136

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

-- The way along the edge of the picture from its upper left corner, clockwise, to a place on it, both halves of its size given.
function Markers.toEdge(dx, dy, halfX, halfY)
    if math.abs(dx) / halfX > math.abs(dy) / halfY then
        return dx > 0 and 2 * halfX + halfY + dy or 4 * halfX + 3 * halfY - dy
    end
    return dy < 0 and halfX + dx or 3 * halfX + 2 * halfY - dx
end

-- The place on the edge of the picture at a way along it, from the middle of the picture.
function Markers.fromEdge(way, halfX, halfY)
    way = way % (4 * (halfX + halfY))
    if way < 2 * halfX then
        return way - halfX, -halfY
    elseif way < 2 * (halfX + halfY) then
        return halfX, way - 2 * halfX - halfY
    elseif way < 4 * halfX + 2 * halfY then
        return 3 * halfX + 2 * halfY - way, halfY
    end
    return -halfX, 4 * halfX + 3 * halfY - way
end

-- Moves the marks at the edge of the picture apart along it, while each tip keeps its direction.
function Markers.spread(marks, area)
    local middleX, middleY = area.x + area.width / 2, area.y + area.height / 2
    local halfX, halfY = area.width / 2 - Markers.margin, area.height / 2 - Markers.margin
    local edge = {}
    for _, mark in ipairs(marks) do
        if mark.angle then
            mark.way = Markers.toEdge(mark.x - middleX, mark.y - middleY, halfX, halfY)
            edge[#edge + 1] = mark
        end
    end
    if #edge < 2 then
        return
    end
    table.sort(edge, function(a, b) return a.way < b.way end)

    -- The edge is a ring, so the row of the marks starts after the widest gap between two of them.
    local round = 4 * (halfX + halfY)
    local first, widest = 1, 0
    for index, mark in ipairs(edge) do
        local gap = (mark.way - edge[(index - 2) % #edge + 1].way) % round
        if gap > widest then
            first, widest = index, gap
        end
    end

    -- Marks that stand too close join a group, which spreads evenly around the middle of its places and joins the group before it when the two meet.
    local groups = {}
    for step = 0, #edge - 1 do
        local mark = edge[(first + step - 1) % #edge + 1]
        local way = edge[first].way + (mark.way - edge[first].way) % round
        local group = {marks = {mark}, sum = way, middle = way}
        local before = groups[#groups]
        while before and group.middle - before.middle < (#group.marks + #before.marks) / 2 * Markers.room do
            table.move(group.marks, 1, #group.marks, #before.marks + 1, before.marks)
            before.sum = before.sum + group.sum
            before.middle = before.sum / #before.marks
            groups[#groups] = nil
            group, before = before, groups[#groups]
        end
        groups[#groups + 1] = group
    end
    for _, group in ipairs(groups) do
        for index, mark in ipairs(group.marks) do
            mark.way = group.middle + (index - (#group.marks + 1) / 2) * Markers.room
        end
    end
    for _, mark in ipairs(edge) do
        local dx, dy = Markers.fromEdge(mark.way, halfX, halfY)
        mark.x, mark.y = middleX + dx, middleY + dy
    end
end

function Markers.draw(cove)
    graphics2d.beginScreen()
    local area = viewport.safeRect()
    local marks = Markers.collect(cove, area)
    Markers.spread(marks, area)
    for _, mark in ipairs(marks) do
        Markers.drawOne(mark)
    end
end

-- The marks of a frame, each at the place of what it names.
function Markers.collect(cove, area)
    local marks = {}
    local player = cove.player.position
    local bright = cove.player.carried ~= nil or #cove.boat.cargo > 0
    for _, beacon in ipairs(cove.beacons) do
        local distance = beacon.position:distance(player)
        if not beacon.lit and distance > Markers.near then
            local x, y, angle = Markers.place(cove.view.camera, beacon.position + m.vec3(0, 5.4, 0), area)
            marks[#marks + 1] = {icon = 'flame', color = '#E02F3352', x = x, y = y, angle = angle, caption = Markers.meters(distance), alpha = bright and 1 or 0.6}
        end
    end
    for _, crab in ipairs(cove.raid.crabs) do
        if crab.prey then
            local x, y, angle = Markers.place(cove.view.camera, crab.prey.position + m.vec3(0, 1.6, 0), area)
            marks[#marks + 1] = {icon = 'barrel', color = '#E0F0473E', x = x, y = y, angle = angle, caption = Markers.meters(crab.prey.position:distance(player)), alpha = 1}
        end
    end
    for _, barrel in ipairs(cove.barrels) do
        if barrel.state == Barrel.states.buried and barrel.home:distance(player) < Markers.camp then
            local x, y, angle = Markers.place(cove.view.camera, barrel.home + m.vec3(0, 1, 0), area)
            marks[#marks + 1] = {icon = 'barrel', color = '#E02F3352', x = x, y = y, angle = angle, caption = localization.text('hud.day', {day = barrel.returnDay}), alpha = 0.6}
        end
    end
    return marks
end

function Markers.meters(distance)
    return string.format('%d m', math.floor(distance + 0.5))
end

function Markers.drawOne(mark)
    local radius = Markers.radius
    local x, y, angle, alpha = mark.x, mark.y, mark.angle, mark.alpha
    if angle then
        Markers.drawTip(x, y, angle, m.color('#FF1E1B33'):withAlpha(alpha))
    end
    local font = assets.font('fonts/lilita-one-regular.ttf')
    graphics2d.drawShape({x - radius, y - radius, radius * 2, radius * 2}, {kind = 'ellipse', color = m.color(mark.color):withAlpha(0.85 * alpha), borderWidth = 4, borderColor = m.color('#FF1E1B33'):withAlpha(alpha)})
    graphics2d.drawVector(assets.vectorImage('ui/icons/' .. mark.icon .. '.svg'), x, y, {width = 42, height = 42, color = m.color('#FFFFFFFF'):withAlpha(alpha)})

    -- The caption stands under the mark, and over it where the tip points down.
    local down = angle and math.sin(angle) > 0.5
    graphics2d.drawText(font, mark.caption, x, down and y - radius - 34 or y + radius + 6, {size = 24, color = m.color('#FFFFFFFF'):withAlpha(alpha), outlineWidth = 3, outlineColor = m.color('#FF1E1B33'):withAlpha(alpha), anchor = {0.5, 0}})
end

return Markers
