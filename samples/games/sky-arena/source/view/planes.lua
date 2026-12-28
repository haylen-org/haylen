-- Draws the planes. A plane rolls through three painted frames, whose mirror images roll to the other side, and turns its propeller, its shadow and its trails by code.
local graphics2d = require('haylen.graphics2d')

local Art = require('view.art')
local Plane = require('rules.plane')
local Ranks = require('rules.ranks')

-- The frames hold rolls of these angles, and `size` is the share of the painted size that a plane shows at, about 155 units from the nose to the tail. Every trail draws through the same `points` and `stroke`.
local Planes = {
    liveries = {'comet', 'admiral', 'bumble', 'swallow', 'plum', 'heron'},
    frames = {0, 0.436, 0.873}, steepest = 1, size = 0.72, layer = 6, trail = 12, sink = 70,
    points = {}, stroke = {widths = {}, colors = {}, join = 'round', layer = 5},
}

function Planes.newPose(plane)
    local shown = {x = plane.x, y = plane.y, angle = plane.angle}
    return {shown = shown, time = plane.slot * 0.7, roll = 0, angle = plane.angle, hits = plane.hits, shots = plane.shots, lives = plane.lives, behind = {}, flash = 0, trail = {}, smoke = 0}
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

function Planes.draw(plane, pilot, pose)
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
        options.flash = Art.tint('FFFFFF', flash * 200)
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
    local trail, points, stroke = pose.trail, Planes.points, Planes.stroke
    local strongest = 0
    for index, point in ipairs(trail) do
        local strength = math.min(1, point.strength) * index / #trail
        stroke.widths[index], stroke.colors[index] = 2 + 5 * strength, Art.tint('FFFFFF', strength * 170)
        strongest = math.max(strongest, strength)
    end
    if #trail < 3 or strongest <= 0.05 then
        return
    end

    Planes.shorten(#trail)
    for side = -1, 1, 2 do
        for index, point in ipairs(trail) do
            local reach, cos, sin = 74 * side, math.cos(point.angle), math.sin(point.angle)
            points[index * 2 - 1] = point.x - sin * reach - cos * 14
            points[index * 2] = point.y + cos * reach - sin * 14
        end
        graphics2d.drawStroke(points, stroke)
    end
end

-- Takes out what a longer trail left behind the last point.
function Planes.shorten(count)
    local points, widths, colors = Planes.points, Planes.stroke.widths, Planes.stroke.colors
    for index = #widths, count + 1, -1 do
        widths[index], colors[index] = nil, nil
    end
    for index = #points, count * 2 + 1, -1 do
        points[index] = nil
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

return Planes
