-- Draws the planes. A plane rolls through three painted frames, whose mirror images roll to the other side, and turns its propeller, its shadow and its trails by code.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local Art = require('view.art')
local Plane = require('rules.plane')
local Ranks = require('rules.ranks')

-- The frames hold rolls of these angles, and `size` is the share of the painted size that a plane shows at, about 155 units from the nose to the tail.
local Planes = {
    liveries = {'comet', 'admiral', 'bumble', 'swallow', 'plum', 'heron'},
    frames = {0, 0.436, 0.873}, steepest = 1, size = 0.72, layer = 6, trail = 12, sink = 70,
}

function Planes.newPose(plane)
    return {time = plane.slot * 0.7, roll = 0, angle = plane.angle, hits = plane.hits, shots = plane.shots, lives = plane.lives, behind = {}, flash = 0, trail = {}, smoke = 0}
end

-- Rolls a plane into its turn, which shows in how its angle changes, and keeps the way of its wing tips.
function Planes.pose(plane, pose, dt)
    local turned = Plane.wrap(pose.shown.angle - pose.angle) / math.max(dt, 0.001) / 60
    pose.angle, pose.time = pose.shown.angle, pose.time + dt
    local roll = math.max(-1, math.min(1, turned / Plane.turnRate)) * Planes.steepest
    pose.roll = pose.roll + (roll - pose.roll) * math.min(1, dt * 11)
    pose.flash = math.max(0, pose.flash - dt * 9)

    local trail = pose.trail
    if plane.fallen > 0 then
        pose.trail = {}
    elseif #trail == 0 or (trail[#trail].x - pose.shown.x) ^ 2 + (trail[#trail].y - pose.shown.y) ^ 2 > 400 then
        trail[#trail + 1] = {x = pose.shown.x, y = pose.shown.y, angle = pose.shown.angle, strength = plane.boost and 1 or math.max(0, math.abs(pose.roll) - 0.55) * 1.3}
        if #trail > Planes.trail then
            table.remove(trail, 1)
        end
    end
end

function Planes.draw(plane, pilot, pose, label)
    local x, y, angle = pose.shown.x, pose.shown.y, pose.shown.angle
    if plane.fallen > 0 then
        Planes.drawFalling(plane, pilot, pose, x, y, angle)
        return
    end

    local rank = Ranks.of(pilot.score)
    local size = Planes.size * (0.98 + rank * 0.035)
    local blinks = plane.safe > 0 and math.floor(pose.time * 9) % 2 == 0
    Planes.drawTrail(pose)
    Planes.drawBody(pilot.livery, pose.roll, x + 74, y + 96, angle, size * 0.86, '#47001A3C', 4)
    Planes.drawBody(pilot.livery, pose.roll, x, y, angle, size, blinks and '#A6FFFFFF' or '#FFFFFFFF', Planes.layer, pose.flash)
    Planes.drawPropeller(pose, x, y, angle, size)
    if plane.shield > 0 then
        local swell = 88 + math.sin(pose.time * 7) * 3
        graphics2d.drawCircle(x, y, swell, '#332EA8FF', {layer = Planes.layer})
        graphics2d.drawRing(x, y, swell, 5, '#D9BFE6FF', {layer = Planes.layer})
    end
    Planes.drawName(plane, pilot, rank, x, y, label)
end

-- Draws the frame whose roll is the closest, squeezed to the exact roll, so a plane rolls without a jump between its frames.
function Planes.drawBody(livery, roll, x, y, angle, size, color, layer, flash)
    local steep, frame = math.abs(roll), 1
    for index, painted in ipairs(Planes.frames) do
        if math.abs(painted - steep) < math.abs(Planes.frames[frame] - steep) then
            frame = index
        end
    end

    local options = {rotation = angle, scaleY = math.cos(steep) / math.cos(Planes.frames[frame]), flipVertical = roll < 0, color = color, layer = layer}
    if flash and flash > 0 then
        options.flash = string.format('#%02XFFFFFF', math.floor(flash * 200))
    end
    Art.draw(Planes.liveries[livery] .. '-' .. frame, x, y, size, options)
end

-- From above, a turning propeller is a thin bright line across the nose.
function Planes.drawPropeller(pose, x, y, angle, size)
    local noseX, noseY = x + math.cos(angle) * 98 * size, y + math.sin(angle) * 98 * size
    local reach = 46 * size
    local acrossX, acrossY = -math.sin(angle) * reach, math.cos(angle) * reach
    graphics2d.drawLine(noseX - acrossX, noseY - acrossY, noseX + acrossX, noseY + acrossY, 9 * size, '#66FFFFFF', {layer = Planes.layer})
    local blade = math.cos(pose.time * 47)
    graphics2d.drawLine(noseX - acrossX * blade, noseY - acrossY * blade, noseX + acrossX * blade, noseY + acrossY * blade, 6 * size, '#991E1B33', {layer = Planes.layer})
end

-- The wing tips draw white lines into the air in a tight turn and with the boost.
function Planes.drawTrail(pose)
    local trail = pose.trail
    if #trail < 3 then
        return
    end

    for side = -1, 1, 2 do
        local points, widths, colors, seen = {}, {}, {}, false
        for index, point in ipairs(trail) do
            local reach = 74 * side
            points[#points + 1] = point.x - math.sin(point.angle) * reach - math.cos(point.angle) * 14
            points[#points + 1] = point.y + math.cos(point.angle) * reach - math.sin(point.angle) * 14
            local strength = math.min(1, point.strength) * index / #trail
            widths[index], colors[index] = 2 + 5 * strength, string.format('#%02XFFFFFF', math.floor(strength * 170))
            seen = seen or strength > 0.05
        end
        if seen then
            graphics2d.drawStroke(points, {widths = widths, colors = colors, join = 'round', layer = 5})
        end
    end
end

-- A plane that was shot down spins into the sea, where it goes under.
function Planes.drawFalling(plane, pilot, pose, x, y, angle)
    local steps = Plane.fallTime - plane.fallen
    if steps >= Planes.sink then
        return
    end

    local share = steps / Planes.sink
    local size, turn = Planes.size * (1 - share * 0.55), angle + share * share * 9
    Planes.drawBody(pilot.livery, 0.6, x + 74 * (1 - share), y + 96 * (1 - share), turn, size * 0.86, '#47001A3C', 3)
    Planes.drawBody(pilot.livery, 0.6, x, y, turn, size, '#FF8A86A0', 5)
end

-- Writes the name over a plane, with its strength once it lost some. A small screen shows the letters larger, and `clear` tells how much of them the HUD leaves free.
function Planes.drawName(plane, pilot, rank, x, y, label)
    local alpha = math.floor(label.clear(x, y) * 255)
    if alpha == 0 then
        return
    end

    local top, size, outline = y - 104, label.size, string.format('#%02X1E1B33', alpha)
    local font = assets.font('fonts/lilita-one-regular.ttf')
    graphics2d.drawText(font, pilot.name, x, top, {size = size, color = string.format('#%02X%s', alpha, label.own and 'FFC93C' or 'FFFFFF'), outlineWidth = size * 0.16, outlineColor = outline, anchor = {0.5, 1}, layer = 8})

    local health = Ranks[rank].health
    if plane.health < health and not label.own then
        local width, color = size * 3.3, plane.health * 3 < health and 'FF6B4A' or '5CC8FF'
        graphics2d.drawShape({x - width / 2 - 3, top + 3, width + 6, 13}, {radius = 6, color = outline, layer = 8})
        graphics2d.drawShape({x - width / 2, top + 6, width * plane.health / health, 7}, {radius = 3, color = string.format('#%02X%s', alpha, color), layer = 8})
    end
end

return Planes
