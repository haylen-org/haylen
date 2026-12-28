-- The round map in the corner and the arrows around the middle of the screen, which tell where the bases, the leader and the closest planes are.
local graphics2d = require('haylen.graphics2d')
local viewport = require('haylen.viewport')

local Modes = require('rules.modes')
local Sky = require('rules.sky')

local Radar = {size = 118, outline = '#FF1E1B33', colors = {own = '#FFFFFFFF', other = '#FFFF6B62', base = '#FF9FD8FF', crown = '#FFFFD23F'}, arrows = 4, far = {{}, {}, {}, {}}, corners = {{0, 0}, {0, 0}, {0, 0}}}

function Radar.draw(match, stage)
    local world, own = match.world, stage.shown[match.slot]
    if not own or not stage.view then
        return
    end

    local x, y = Radar.middle()
    local share = (Radar.size - 8) / (Modes[world.mode].radius * 1.06)
    graphics2d.beginScreen()
    graphics2d.drawCircle(x, y + 5, Radar.size + 6, '#59000A28')
    graphics2d.drawCircle(x, y, Radar.size + 4, Radar.outline)
    graphics2d.drawCircle(x, y, Radar.size - 1, '#FF1C6E86')
    graphics2d.drawCircle(x, y, stage.radius * share, '#FF2AA0BC')
    Radar.drawBases(world, x, y, share)
    Radar.drawPlanes(match, stage, x, y, share)
    Radar.drawArrows(match, stage, own)
end

function Radar.middle()
    local safe = viewport.safeRect()
    return safe.x + safe.width - Radar.size - 30, safe.y + Radar.size + 30
end

-- Returns the rectangle of the screen that the map covers.
function Radar.cover()
    local x, y = Radar.middle()
    local reach = Radar.size + 6
    return {x = x - reach, y = y - reach, width = reach * 2, height = reach * 2}
end

function Radar.drawBases(world, x, y, share)
    local rules = Modes[world.mode]
    for index = 1, rules.bases do
        local baseX, baseY = Sky.base(rules, index)
        graphics2d.drawRect({x + baseX * share - 9, y + baseY * share - 4, 18, 8}, Radar.outline)
        graphics2d.drawRect({x + baseX * share - 7, y + baseY * share - 2, 14, 4}, Radar.colors.base)
    end
end

function Radar.drawPlanes(match, stage, x, y, share)
    local world = match.world
    for slot, place in pairs(stage.shown) do
        if slot ~= match.slot and world.planes[slot] and world.planes[slot].fallen == 0 and slot ~= world.crown then
            graphics2d.drawCircle(x + place.x * share, y + place.y * share, 5, Radar.outline)
            graphics2d.drawCircle(x + place.x * share, y + place.y * share, 3.5, Radar.colors.other)
        end
    end

    local crownX, crownY = Radar.crown(match, stage)
    if crownX then
        graphics2d.drawCircle(x + crownX * share, y + crownY * share, 8, Radar.outline)
        graphics2d.drawCircle(x + crownX * share, y + crownY * share, 6, Radar.colors.crown)
    end
    local own = stage.shown[match.slot]
    Radar.drawPointer(x + own.x * share, y + own.y * share, own.angle, 11, Radar.colors.own)
end

-- Returns where the leader is, when it is somebody else. The players of a match hear of it also when it flies far away.
function Radar.crown(match, stage)
    local world = match.world
    if world.crown == 0 or world.crown == match.slot then
        return nil
    end

    local shown = stage.shown[world.crown]
    if shown then
        return shown.x, shown.y
    end
    return world.crownX, world.crownY
end

function Radar.drawPointer(x, y, angle, size, color)
    Radar.drawTriangle(x, y, angle, size * 1.5, Radar.outline)
    Radar.drawTriangle(x, y, angle, size, color)
end

function Radar.drawTriangle(x, y, angle, reach, color)
    local frontX, frontY = math.cos(angle) * reach, math.sin(angle) * reach
    local tip, left, right = Radar.corners[1], Radar.corners[2], Radar.corners[3]
    tip[1], tip[2] = x + frontX, y + frontY
    left[1], left[2] = x - frontX * 0.7 - frontY * 0.75, y - frontY * 0.7 + frontX * 0.75
    right[1], right[2] = x - frontX * 0.7 + frontY * 0.75, y - frontY * 0.7 - frontX * 0.75
    graphics2d.drawPolygon(Radar.corners, color)
end

-- Points at the closest planes that the screen does not show, and at the leader wherever it flies.
function Radar.drawArrows(match, stage, own)
    local count = 0
    for slot, place in pairs(stage.shown) do
        local plane = match.world.planes[slot]
        if slot ~= match.slot and slot ~= match.world.crown and plane and plane.fallen == 0 and not stage.isInside(stage.view, place) then
            count = Radar.noteFar(count, place.x - own.x, place.y - own.y)
        end
    end

    for index = 1, count do
        Radar.drawArrow(Radar.far[index].x, Radar.far[index].y, Radar.colors.other)
    end
    local crownX, crownY = Radar.crown(match, stage)
    if crownX and not stage.isInside(stage.view, {x = crownX, y = crownY}) then
        Radar.drawArrow(crownX - own.x, crownY - own.y, Radar.colors.crown)
    end
end

-- Keeps the ways to the closest planes, the nearest one first, and returns how many there are.
function Radar.noteFar(count, x, y)
    local far, away = Radar.far, x * x + y * y
    if count == Radar.arrows and far[count].away <= away then
        return count
    end

    local index = math.min(count + 1, Radar.arrows)
    local way = far[index]
    count = index
    while index > 1 and far[index - 1].away > away do
        far[index] = far[index - 1]
        index = index - 1
    end
    far[index], way.x, way.y, way.away = way, x, y, away
    return count
end

-- Draws an arrow on the way to a place, on an oval that stays clear of everything that the HUD keeps at the edges.
function Radar.drawArrow(x, y, color)
    local visible, angle = viewport.visibleRect(), math.atan(y, x)
    local middleX, middleY = visible.x + visible.width / 2, visible.y + visible.height / 2
    Radar.drawPointer(middleX + math.cos(angle) * visible.width * 0.4, middleY + math.sin(angle) * visible.height * 0.27, angle, 17, color)
end

return Radar
