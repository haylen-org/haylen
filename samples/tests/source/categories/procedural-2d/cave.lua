-- A cave made from a seed as a distance field: a room inside rounded walls, rocks that grow from its walls, floor and ceiling, and rocks that float in it. The distance of a point to the nearest rock is what climbing creatures read: `normal` points away from the rock, `project` puts a point at a height over it, `walk` moves a point along the surface, `clear` tells whether a straight leap fits, and everything around the air of the room draws as one piece of painted stone over the creatures, so a foot that reaches into the stone hides in it.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')

local Cave = haylen.class('Cave')

Cave.wallRadius = 90
Cave.blend = 14
Cave.outlinePoints = 72
Cave.cornerPoints = 24
Cave.walkStep = 32
-- How near its height a point counts as put there, in world units.
Cave.closeEnough = 0.05
Cave.colors = {edge = '#FF1E1B33', rim = '#FF6E5A86', air = '#FF121722', glow = '#FF262F45'}
-- The world units one copy of the stone texture covers, and the layer the stone draws at, over the legs of the creatures and under their bodies.
Cave.textureSize = 420
Cave.layer = 4

-- The room spans `width` by `height` around the origin.
function Cave:init(seed, width, height)
    local random = m.random(seed)
    self.halfWidth, self.halfHeight = width / 2, height / 2
    self.stone = assets.texture('procedural-2d/cave-rock.png', {wrap = 'repeat'})
    self.rocks = {}
    -- Rocks bulge from the walls all around the room, one every few hundred units with a random size and spacing, so no stretch of wall runs straight.
    for side = 1, 4 do
        local horizontal = side <= 2
        local half = horizontal and self.halfWidth or self.halfHeight
        local along = -half + random:range(40, 120)
        while along < half - 40 do
            local radius = random:range(55, 110)
            local sink = radius * random:range(0.2, 0.55)
            if horizontal then
                self:addRock(random, along, (side == 1 and -1 or 1) * (self.halfHeight + sink), radius)
            else
                self:addRock(random, (side == 3 and -1 or 1) * (self.halfWidth + sink), along, radius)
            end
            along = along + random:range(170, 260)
        end
    end
    self.wallRocks = #self.rocks

    -- Floating rocks keep room around them, so a creature always fits between a rock and the walls.
    for _ = 1, 40 do
        if #self.rocks >= self.wallRocks + 4 then
            break
        end
        local x, y = random:range(-self.halfWidth + 200, self.halfWidth - 200), random:range(-self.halfHeight + 160, self.halfHeight - 160)
        local radius = random:range(40, 70)
        if self:distance(x, y) > radius + 140 then
            self:addRock(random, x, y, radius)
        end
    end
    self.air = self:traceAir()
end

-- Adds a rock whose radius waves around its center with a few slow waves, so its outline is smooth and its distance stays close to the true one.
function Cave:addRock(random, x, y, radius)
    local waves, reach = {}, 1
    for order = 2, 5 do
        local height = random:range(0, 0.16) / order * 2
        waves[#waves + 1] = {order, height, random:range(0, math.pi * 2)}
        reach = reach + height
    end
    self.rocks[#self.rocks + 1] = {x = x, y = y, radius = radius, reach = radius * reach, waves = waves}
end

function Cave.rockOutline(rock)
    local points = {}
    for index = 1, Cave.outlinePoints do
        local angle = (index - 1) / Cave.outlinePoints * math.pi * 2
        points[index] = m.vec2(rock.x, rock.y) + m.vec2(math.cos(angle), math.sin(angle)) * Cave.rockRadius(rock, angle)
    end
    return points
end

function Cave:roomOutline()
    local points = {}
    for corner = 0, 3 do
        local side = m.vec2((corner == 0 or corner == 3) and 1 or -1, corner < 2 and 1 or -1)
        local center = m.vec2(side.x * (self.halfWidth - Cave.wallRadius), side.y * (self.halfHeight - Cave.wallRadius))
        for step = 0, Cave.cornerPoints do
            local angle = (corner + step / Cave.cornerPoints) * math.pi / 2
            points[#points + 1] = center + m.vec2(math.cos(angle), math.sin(angle)) * Cave.wallRadius
        end
    end
    return points
end

-- Returns the air of the room as one path, whose outlines the walls and the rocks cut together, so no edge runs through the stone where they meet.
function Cave:traceAir()
    local outlines = {}
    for _, rock in ipairs(self.rocks) do
        outlines[#outlines + 1] = Cave.rockOutline(rock)
    end

    local path = graphics2d.newPath()
    for _, outline in ipairs(m.polygon.subtract(self:roomOutline(), m.polygon.unite(outlines))) do
        path:moveTo(outline[1].x, outline[1].y)
        for index = 2, #outline do
            path:lineTo(outline[index].x, outline[index].y)
        end
        path:close()
    end
    return path
end

-- A vertex of the stone, whose texture repeats every `textureSize` units of the world.
function Cave.vertex(x, y)
    return {x = x, y = y, u = x / Cave.textureSize, v = y / Cave.textureSize}
end

function Cave.rockRadius(rock, angle)
    local scale = 1
    for _, wave in ipairs(rock.waves) do
        scale = scale + wave[2] * math.sin(wave[1] * angle + wave[3])
    end
    return rock.radius * scale
end

-- Joins two distances with a rounded fillet, so a creature turns smoothly where a rock meets a wall.
function Cave.blendMin(a, b)
    local h = m.clamp(0.5 + 0.5 * (b - a) / Cave.blend, 0, 1)
    return b + (a - b) * h - Cave.blend * h * (1 - h)
end

-- Returns how far a point is from the nearest rock or wall, negative inside them. A rock whose farthest wave lies more than the fillet beyond the distance so far changes nothing, so only the rocks near the point read their waves.
function Cave:distance(x, y)
    local inset = Cave.wallRadius
    local qx, qy = math.abs(x) - (self.halfWidth - inset), math.abs(y) - (self.halfHeight - inset)
    local outside = math.sqrt(math.max(qx, 0) ^ 2 + math.max(qy, 0) ^ 2)
    local distance = -(outside + math.min(math.max(qx, qy), 0) - inset)
    for _, rock in ipairs(self.rocks) do
        local dx, dy = x - rock.x, y - rock.y
        local center = math.sqrt(dx * dx + dy * dy)
        if center - rock.reach < distance + Cave.blend then
            distance = Cave.blendMin(distance, center - Cave.rockRadius(rock, math.atan(dy, dx)))
        end
    end
    return distance
end

-- Returns the direction away from the nearest rock.
function Cave:normal(x, y)
    local step = 1.5
    local nx = self:distance(x + step, y) - self:distance(x - step, y)
    local ny = self:distance(x, y + step) - self:distance(x, y - step)
    local length = math.sqrt(nx * nx + ny * ny)
    if length == 0 then
        return 0, -1
    end
    return nx / length, ny / length
end

-- Moves a point along the normal until it sits `height` over the nearest rock, at most three times, since a point that already sits there needs no move.
function Cave:project(x, y, height)
    for _ = 1, 3 do
        local distance = self:distance(x, y) - height
        if math.abs(distance) < Cave.closeEnough then
            break
        end
        local nx, ny = self:normal(x, y)
        x, y = x - nx * distance, y - ny * distance
    end
    return x, y
end

-- Walks from a point along the surface under it by `distance`, forward along the direction that has the rock on its right for a positive distance, and returns where it ends `height` over the rock, so a point ahead of a creature stays on the rock it stands on even past a bump or a corner.
function Cave:walk(x, y, distance, height)
    local steps = math.max(1, math.ceil(math.abs(distance) / Cave.walkStep))
    local step = distance / steps
    x, y = self:project(x, y, height)
    for _ = 1, steps do
        local nx, ny = self:normal(x, y)
        x, y = self:project(x - ny * step, y + nx * step, height)
    end
    return x, y
end

-- Returns whether the straight line between two points keeps `margin` away from every rock.
function Cave:clear(x1, y1, x2, y2, margin)
    local dx, dy = x2 - x1, y2 - y1
    local steps = math.max(1, math.ceil(math.sqrt(dx * dx + dy * dy) / 10))
    for step = 1, steps - 1 do
        local t = step / steps
        if self:distance(x1 + dx * t, y1 + dy * t) < margin then
            return false
        end
    end
    return true
end

-- Draws the air of the room under everything, and over the legs of the creatures the stone around it, which hides a leg where it reaches into the rock, with an outline along its edge.
function Cave:draw()
    local width, height = self.halfWidth * 2, self.halfHeight * 2
    local colors = Cave.colors
    graphics2d.drawShape({-self.halfWidth, -self.halfHeight, width, height}, {radius = Cave.wallRadius, color = colors.air, layer = -20})
    graphics2d.drawShape({-self.halfWidth + 60, -self.halfHeight + 60, width - 120, height - 120}, {radius = Cave.wallRadius, color = colors.glow, softness = 160, layer = -19})

    local bounds = graphics2d.canvasBounds()
    local left, top, right, bottom = bounds.x, bounds.y, bounds.x + bounds.width, bounds.y + bounds.height
    self.air:stroke(0, 0, {width = 14, color = colors.edge, join = 'round', layer = Cave.layer})
    graphics2d.pushMask(function()
        self.air:fill()
    end, {mode = 'outside', layer = Cave.layer + 1})
    graphics2d.drawMesh(self.stone, {Cave.vertex(left, top), Cave.vertex(right, top), Cave.vertex(right, bottom), Cave.vertex(left, bottom)}, {1, 2, 3, 1, 3, 4})
    graphics2d.popMask()
end

return Cave
