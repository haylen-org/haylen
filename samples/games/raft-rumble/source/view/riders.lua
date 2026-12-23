-- Draws the riders. Every part of a rider is one drawing on the same square, with the feet on the same point, so all parts share one place, size and lean.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local Command = require('rules.command')

local Riders = {
    size = 126,
    skins = {'duck', 'frog', 'cat', 'bear', 'pig', 'penguin'},
    colors = {'#FFF0473E', '#FF2F86F6', '#FFFFC93C', '#FF4CD45A', '#FF9B5DE5', '#FFFF8A3D', '#FFFF8FC7', '#FF35D6D0', '#FFB6E34B', '#FFB07BFF', '#FFC98A5B', '#FFE4E8F4'},
}

function Riders.load()
    Riders.parts = {ring = Riders.image('ring'), stripes = Riders.image('ring-stripes'), eyes = {}, bodies = {}, heads = {}}
    for _, look in ipairs({'open', 'brave', 'shut', 'dizzy'}) do
        Riders.parts.eyes[look] = Riders.image('eyes-' .. look)
    end
    for index, skin in ipairs(Riders.skins) do
        Riders.parts.bodies[index], Riders.parts.heads[index] = Riders.image(skin .. '-body'), Riders.image(skin .. '-head')
    end
end

function Riders.image(name)
    return assets.vectorImage('riders/' .. name .. '.svg')
end

-- Draws a rider with its feet at a point. The pose `view` holds its clock, lean and look, which the view of the match keeps for each slot.
function Riders.draw(rider, view, x, y)
    local fallen = rider.fallen > 0
    local moving = rider.direction > 0 and rider.stun == 0 and not fallen
    local hop = moving and math.abs(math.sin(view.time * 11)) or 0
    local breath = math.sin(view.time * 3) * 0.02
    local squash = rider.guard and 0.12 or rider.dash > 0 and -0.1 or breath - hop * 0.04
    local options = {
        pivotX = 0.5,
        pivotY = 0.9,
        width = Riders.size * (1 + squash),
        height = Riders.size * (1 - squash),
        rotation = view.lean,
        flipHorizontal = view.left,
        layer = 3,
    }

    if fallen then
        Riders.drawSwimmer(rider, view, x, y, options)
        return
    end

    graphics2d.drawEllipse(x, y + 3, 44 - hop * 6, 17 - hop * 3, '#4D1E1B33', {layer = 2})
    options.color = rider.safe > 0 and rider.safe // 5 % 2 == 0 and '#99FFFFFF' or '#FFFFFFFF'
    Riders.drawParts(rider, x, y - hop * 13, options, Riders.look(rider, view))
    if rider.guard then
        graphics2d.drawShape({x - 64, y - 118, 128, 128}, {kind = 'ellipse', color = '#402EA8FF', borderWidth = 6, borderColor = '#FFBFE6FF', layer = 3})
    elseif rider.stun > 0 then
        Riders.drawDizziness(view, x, y - 108)
    end
end

function Riders.drawParts(rider, x, y, options, look)
    local parts, white = Riders.parts, options.color
    graphics2d.drawVector(parts.bodies[rider.skin], x, y, options)
    graphics2d.drawVector(parts.ring, x, y, options)
    options.color = Riders.color(rider.slot)
    graphics2d.drawVector(parts.stripes, x, y, options)
    options.color = white
    graphics2d.drawVector(parts.heads[rider.skin], x, y, options)
    graphics2d.drawVector(parts.eyes[look], x, y, options)
end

function Riders.color(slot)
    return Riders.colors[(slot - 1) % #Riders.colors + 1]
end

-- A rider in the water sinks to its ring, bobs there and swims back out of sight.
function Riders.drawSwimmer(rider, view, x, y, options)
    local sunk = 1 - rider.fallen / 100
    local rise = math.sin(view.time * 5) * 4
    local fade = math.min(1, rider.fallen / 25)
    options.color = string.format('#%02XFFFFFF', math.floor(fade * 255))
    options.rotation = math.sin(view.time * 3) * 0.12
    graphics2d.pushClip({x - 100, y - 200, 200, 176})
    Riders.drawParts(rider, x, y + 8 + rise + sunk * 6, options, 'dizzy')
    graphics2d.popClip()
    graphics2d.drawShape({x - 58 - sunk * 24, y - 40, 116 + sunk * 48, 34}, {kind = 'ellipse', color = '#00FFFFFF', borderWidth = 5, borderColor = string.format('#%02XFFFFFF', math.floor(fade * 200)), layer = 3})
end

function Riders.drawDizziness(view, x, y)
    for index = 0, 2 do
        local angle = view.time * 6 + index * 2.1
        graphics2d.drawCircle(x + math.cos(angle) * 34, y + math.sin(angle) * 10, 7, '#FF1E1B33', {layer = 3})
        graphics2d.drawCircle(x + math.cos(angle) * 34, y + math.sin(angle) * 10, 4.5, '#FFFFD23F', {layer = 3})
    end
end

function Riders.look(rider, view)
    if rider.stun > 0 then
        return 'dizzy'
    elseif rider.dash > 0 or rider.guard then
        return 'brave'
    end
    return view.time % 3.4 < 0.13 and 'shut' or 'open'
end

-- Turns the pose of a rider toward where it goes. It keeps its side while it moves straight up or down.
function Riders.pose(rider, view, dt)
    local facing = Command.directions[rider.facing]
    if facing.x > 0.1 then
        view.left = false
    elseif facing.x < -0.1 then
        view.left = true
    end

    local lean = rider.stun > 0 and math.sin(view.time * 16) * 0.14 or facing.x * (rider.dash > 0 and 0.32 or rider.direction > 0 and 0.1 or 0)
    view.time = view.time + dt
    view.lean = view.lean + (lean - view.lean) * math.min(1, dt * 16)
end

return Riders
