-- The round map in the corner and the arrows at the edge of the screen, which tell where the bases, the leader and the closest planes are.
local graphics2d = require('haylen.graphics2d')
local viewport = require('haylen.viewport')

local Modes = require('rules.modes')
local Sky = require('rules.sky')

local Radar = {size = 118, outline = '#FF1E1B33', colors = {own = '#FFFFC93C', other = '#FFFF6B62', base = '#FFFFFFFF', crown = '#FFFFD23F'}, arrows = 4}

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
    for _, layer in ipairs({{size * 1.5, Radar.outline}, {size, color}}) do
        local reach = layer[1]
        local frontX, frontY = math.cos(angle) * reach, math.sin(angle) * reach
        graphics2d.drawPolygon({{x + frontX, y + frontY}, {x - frontX * 0.7 - frontY * 0.75, y - frontY * 0.7 + frontX * 0.75}, {x - frontX * 0.7 + frontY * 0.75, y - frontY * 0.7 - frontX * 0.75}}, layer[2])
    end
end

-- Points at the closest planes that the screen does not show, and at the leader wherever it flies.
function Radar.drawArrows(match, stage, own)
    local far = {}
    for slot, place in pairs(stage.shown) do
        local plane = match.world.planes[slot]
        if slot ~= match.slot and slot ~= match.world.crown and plane and plane.fallen == 0 and not stage.isInside(stage.view, place) then
            far[#far + 1] = {x = place.x, y = place.y, away = (place.x - own.x) ^ 2 + (place.y - own.y) ^ 2}
        end
    end
    table.sort(far, function(first, second)
        return first.away < second.away
    end)

    for index = 1, math.min(Radar.arrows, #far) do
        Radar.drawArrow(far[index].x - own.x, far[index].y - own.y, Radar.colors.other)
    end
    local crownX, crownY = Radar.crown(match, stage)
    if crownX and not stage.isInside(stage.view, {x = crownX, y = crownY}) then
        Radar.drawArrow(crownX - own.x, crownY - own.y, Radar.colors.crown)
    end
end

-- Draws an arrow at the edge of the screen on the way to a place.
function Radar.drawArrow(x, y, color)
    local visible, angle = viewport.visibleRect(), math.atan(y, x)
    local reachX = (visible.width / 2 - 60) / math.max(0.001, math.abs(math.cos(angle)))
    local reachY = (visible.height / 2 - 60) / math.max(0.001, math.abs(math.sin(angle)))
    local reach = math.min(reachX, reachY)
    local middleX, middleY = visible.x + visible.width / 2, visible.y + visible.height / 2
    Radar.drawPointer(middleX + math.cos(angle) * reach, middleY + math.sin(angle) * reach, angle, 17, color)
end

return Radar
