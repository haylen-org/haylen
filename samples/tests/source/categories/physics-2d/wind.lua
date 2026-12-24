-- Fans as directional force fields that push every body inside them with the same force, so light leaves fly and a heavy crate stays, gusts that change their strength over time and a vortex field that swirls what the updraft lifts. The fans hang on stone walls and stand on the floor of a yard.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local Wind = haylen.class('Wind', PhysicsTest)

Wind.code = [[
local fan = world:addForceField({kind = 'directional', position = {-175, 320}, size = {1030, 140}, direction = {1, 0}, strength = 14, acceleration = false})
fan.strength = 14 * (1 + 0.9 * noise:perlin(time * 0.6, 7))  -- A gust.
world:addForceField({kind = 'vortex', position = {450, -140}, radius = 150, strength = 7, acceleration = false})
world:addBody({shape = physics2d.newBox({34, 10}), density = 0.1})  -- The same force throws a leaf far and leaves a crate still.]]

Wind.ground = 390
Wind.wall = 790
-- Each fan blows through a rectangle in front of its housing, given by the center, size and direction of the rectangle and the center of the housing.
Wind.fans = {
    {x = -175, y = 320, width = 1030, height = 140, direction = {1, 0}, housing = {-735, 320}, group = 'floor'},
    {x = 625, y = 320, width = 130, height = 140, direction = {-1, 0}, housing = {735, 320}, group = 'floor'},
    {x = 450, y = 95, width = 200, height = 590, direction = {0, -1}, housing = {450, 390}, group = 'updraft'},
}
Wind.vortexSpot = {450, -140, 150}
Wind.leafColors = {{'#FF7BC74D', '#FF4E9A32'}, {'#FFFFC93C', '#FFD99A12'}, {'#FFFF9A3C', '#FFD06E1E'}, {'#FFF0473E', '#FFB9302A'}}
Wind.maxLeaves = 40
Wind.leafShape = physics2d.newBox({34, 10})
-- The stone pillars at the sides end in capitals this far above the ground, under the top of the stage.
Wind.pillarTop = -285
-- A gust is a streak of this many points along its fan, and every fan blows this many at a time.
Wind.streakPoints, Wind.streaks = 12, 3
-- The outline of a leaf from its stem to its tip along its upper edge, as shares of its length and of its half width, which the lower edge mirrors.
Wind.leafEdge = {{0, 0}, {0.08, 0.55}, {0.2, 0.9}, {0.35, 1}, {0.5, 0.95}, {0.65, 0.78}, {0.8, 0.5}, {0.92, 0.22}, {1, 0}}
Wind.leafSize = {length = 44, half = 10}
Wind.veinColor = '#73301C10'
Wind.veins = {-0.1, 0.12}
Wind.cardboard = Look.tint('orange', '#FFE0B47C', '#FFB98A50', '#FFF5D5A5')

function Wind:enter()
    self:frame{
        code = Wind.code,
        hint = 'Fans push every body with the same force: leaves fly, balloons drift, the cardboard box slides in the gusts and the crate never moves. Drag anything around. R or the X button rebuilds.',
        controls = {
            ui.checkbox{id = 'floor', text = 'Floor fans', checked = true, onChange = function(event) self:switch('floor', event.checked) end},
            ui.checkbox{id = 'updraft', text = 'Updraft fan', checked = true, onChange = function(event) self:switch('updraft', event.checked) end},
            ui.checkbox{id = 'vortex', text = 'Vortex', checked = true, onChange = function(event) self:switch('vortex', event.checked) end},
            ui.toggle{id = 'gusts', text = 'Gusts', checked = true, onChange = function(event) self.gusts = event.checked end},
            ui.label{text = 'Fan force', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'force', accessibilityLabel = 'Fan force', value = 14, min = 0, max = 60, step = 1, showValue = true, decimals = 0, onChange = function(event) self.force = event.value end},
            ui.button{id = 'leaves', text = 'Drop leaves', onClick = function() self:dropLeaves(6) end},
            ui.button{id = 'reset', text = 'Rebuild', onClick = function() self:build() end},
        },
        focus = 'floor',
        view = {1640, 720},
    }
    self.camera.position = {0, 40}
    self.force, self.gusts, self.time = 14, true, 0
    self.enabled = {floor = true, updraft = true, vortex = true}
    self.noise = m.noise2d(50)
    self.random = m.random(50)
    self.string = {0, 0, 0, 0, 0, 0, 0, 0}
    self.stringStroke = {width = 1, color = '#E6FFFFFF', join = 'round', cap = 'round', layer = 1}
    self.gust, self.gustWidths, self.gustColors = {}, {}, {}
    for point = 1, Wind.streakPoints do
        self.gust[point * 2 - 1], self.gust[point * 2] = 0, 0
        self.gustWidths[point], self.gustColors[point] = 1, {1, 1, 1, 0}
    end
    self.gustStroke = {widths = self.gustWidths, colors = self.gustColors, join = 'round', cap = 'round', layer = 5}
    self:makeLeaf()
    self:build()
end

function Wind:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self))
    self.grab = Grab(self.world)
    self.bodies, self.leaves, self.balloons = {}, {}, {}

    local yard = self.world:addBody({type = 'static'})
    local wall = physics2d.newBox({40, 900})
    yard:addChild(physics2d.newBox({4000, 40}), {position = {0, Wind.ground + 20}})
    yard:addChild(physics2d.newBox({1600, 20}), {position = {0, -430}})
    yard:addChild(wall, {position = {-Wind.wall - 20, 0}})
    yard:addChild(wall, {position = {Wind.wall + 20, 0}})

    self.fanList = {}
    for _, spec in ipairs(Wind.fans) do
        local field = self.world:addForceField({kind = 'directional', position = {spec.x, spec.y}, size = {spec.width, spec.height}, direction = spec.direction, strength = self.force, acceleration = false, enabled = self.enabled[spec.group]})
        self.fanList[#self.fanList + 1] = {field = field, spec = spec, spin = 0}
    end
    local spot = Wind.vortexSpot
    self.vortex = self.world:addForceField({kind = 'vortex', position = {spot[1], spot[2]}, radius = spot[3], strength = self.force / 2, acceleration = false, enabled = self.enabled.vortex})

    local crate = self.world:addBody({shape = physics2d.newBox({64, 64}), position = {-560, Wind.ground - 32}})
    Look.dress(crate, 'woodCrate')
    local box = self.world:addBody({shape = physics2d.newBox({60, 60}), density = 0.05, position = {-400, Wind.ground - 30}})
    Look.dress(box, Wind.cardboard)
    box.data.cardboard = true
    local ball = self.world:addBody({shape = physics2d.newCircle(30), density = 0.08, restitution = 0.4, position = {-250, Wind.ground - 30}})
    Look.dress(ball, 'teal', {spin = true})
    self.bodies = {crate, box, ball}
    local round = physics2d.newCircle(26)
    for index = 1, 4 do
        local balloon = self.world:addBody({shape = round, density = 0.05, position = {-500 + index * 150, -200}, gravityScale = 0.1, linearDamping = 0.8})
        balloon.data = {balloon = Look.toys[index + 1]}
        self.balloons[#self.balloons + 1] = balloon
    end
    self:dropLeaves(14)
end

-- Builds the outline of a leaf around its middle and the points that a leaf reuses every time it draws: the whole leaf, its upper half and the flat list its outline strokes.
function Wind:makeLeaf()
    local size, edge = Wind.leafSize, Wind.leafEdge
    local outline, upper = {}, {}
    for index, point in ipairs(edge) do
        outline[index] = {(point[1] - 0.5) * size.length, -point[2] * size.half}
        upper[index] = outline[index]
    end
    for index = #edge - 1, 2, -1 do
        outline[#outline + 1] = {(edge[index][1] - 0.5) * size.length, edge[index][2] * size.half}
    end
    self.leafOutline, self.leafUpper = outline, upper
    self.leafPoints, self.leafHalf, self.leafFlat = {}, {}, {}
    for index = 1, #outline do
        self.leafPoints[index] = {0, 0}
        self.leafFlat[index * 2 - 1], self.leafFlat[index * 2] = 0, 0
    end
    for index = 1, #upper do
        self.leafHalf[index] = {0, 0}
    end
    self.leafStroke = {width = 1, color = Look.ink, join = 'round', closed = true, layer = 2}
end

function Wind:dropLeaves(count)
    for _ = 1, count do
        local leaf = self.world:addBody({shape = Wind.leafShape, density = 0.1, position = {self.random:range(-700, 300), self.random:range(-350, 100)}, rotation = self.random:range(0, math.pi), linearDamping = 3, angularDamping = 1.5})
        leaf.data = {colors = Wind.leafColors[self.random:integer(1, #Wind.leafColors)]}
        self.leaves[#self.leaves + 1] = leaf
        if #self.leaves > Wind.maxLeaves then
            table.remove(self.leaves, 1):destroy()
        end
    end
end

function Wind:switch(group, enabled)
    self.enabled[group] = enabled
    if group == 'vortex' then
        self.vortex.enabled = enabled
        return
    end
    for _, fan in ipairs(self.fanList) do
        if fan.spec.group == group then
            fan.field.enabled = enabled
        end
    end
end

function Wind:update(dt)
    Wind.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    self.grab:update(self.pointer, self.camera)
    local floor, updraft = self.fanList[1].field, self.fanList[3].field
    local gust = self.gusts and ' in this gust' or ''
    local blowing = floor.enabled and string.format('The floor fan blows with a force of %d%s on %d bodies', math.floor(floor.strength + 0.5), gust, floor.bodyCount) or 'The floor fans are off'
    local lifting = updraft.enabled and string.format('the updraft lifts %d', updraft.bodyCount) or 'the updraft is off'
    local swirling = self.vortex.enabled and string.format('the vortex swirls %d', self.vortex.bodyCount) or 'the vortex is off'
    self:status(string.format('%s, %s and %s.', blowing, lifting, swirling))
end

-- Gusts move the strength of every fan along its own line of noise.
function Wind:fixedUpdate(step)
    self.time = self.time + step
    for index, fan in ipairs(self.fanList) do
        local gust = self.gusts and 1 + 0.9 * self.noise:perlin(self.time * 0.6, index * 7) or 1
        fan.field.strength = self.force * gust
        fan.spin = fan.spin + (fan.field.enabled and step * (4 + fan.field.strength * 0.4) or 0)
    end
    self.vortex.strength = self.force / 2
    self:simulate(self.world, step)
end

-- Gusts of wind are long soft streaks that drift along a fan, faster when it blows harder, each a gentle bow that tapers and fades toward both ends, and fade in and out over their way.
function Wind:drawGusts(fan)
    local spec, field = fan.spec, fan.field
    local dx, dy = spec.direction[1], spec.direction[2]
    local length = math.abs(dx) > 0 and spec.width or spec.height
    local across = math.abs(dx) > 0 and spec.height or spec.width
    local streak = math.min(260, length * 0.5)
    local unit = Look.pixel
    local gust, widths, colors = self.gust, self.gustWidths, self.gustColors
    local last = Wind.streakPoints - 1
    for lane = 1, Wind.streaks do
        local side = (lane / (Wind.streaks + 1) - 0.5) * across
        local phase = (self.time * (120 + field.strength * 10) / length + lane * 0.37) % 1
        local along = phase * (length - streak) - length / 2
        local alpha = math.sin(phase * math.pi) * math.min(0.8, 0.35 + field.strength / 40)
        local bow = (lane % 2 == 0 and 1 or -1) * 12
        for point = 0, last do
            local t = point / last
            local swell = math.sin(t * math.pi)
            local ahead = along + t * streak
            local offset = side + swell * bow + math.sin(self.time * 2.2 + lane * 1.7) * 5 * t
            gust[point * 2 + 1] = spec.x + dx * ahead - dy * offset
            gust[point * 2 + 2] = spec.y + dy * ahead + dx * offset
            widths[point + 1] = (1.5 + 5 * swell) * unit
            colors[point + 1][4] = alpha * math.sqrt(swell)
        end
        graphics2d.drawStroke(gust, self.gustStroke)
    end
end

-- A box fan in an iron housing with a round guard and three blades that spin with the strength of its wind, on a bracket of the wall or a base on the floor.
function Wind:drawFan(fan)
    local spec, field = fan.spec, fan.field
    local unit = Look.pixel
    local x, y = spec.housing[1], spec.housing[2]
    if spec.direction[2] ~= 0 then
        graphics2d.drawShape({x - 100, y - 10, 200, 26}, {radius = 6, color = '#FF15172A', borderWidth = 3 * unit, borderColor = Look.ink, layer = 2})
        for blade = -3, 3 do
            local width = 10 + 8 * math.abs(math.sin(fan.spin + blade))
            graphics2d.drawRect({x + blade * 26 - width / 2, y - 6, width, 18}, field.enabled and '#FF7088A6' or '#FF474F66', {layer = 2})
        end
        for slat = -4, 4 do
            Look.line(x + slat * 22, y - 10, x + slat * 22, y + 14, 3, '#FF9AA5BE', 2)
        end
        Look.line(x - 100, y - 10, x + 100, y - 10, 4, '#FF9AA5BE', 2)
        return
    end
    local side = spec.direction[1] > 0 and -1 or 1
    Look.block(x + side * 40, y, 20, 70, 'iron', 1)
    Look.block(x, y, 90, 110, 'iron', 2)
    graphics2d.drawCircle(x, y, 38, '#FF2F3352', {layer = 2})
    for blade = 0, 2 do
        local angle = fan.spin + blade * math.pi * 2 / 3
        local bx, by = x + math.cos(angle) * 18, y + math.sin(angle) * 18
        graphics2d.drawShape({bx - 18, by - 8, 36, 16}, {kind = 'ellipse', rotation = angle, color = field.enabled and '#FFC9D3E2' or '#FF7088A6', borderWidth = 2 * unit, borderColor = Look.ink, layer = 2})
    end
    Look.disc(x, y, 9, 'steel', 2)
    graphics2d.drawRing(x, y, 38, 3 * unit, '#FF9AA5BE', {layer = 2})
    graphics2d.drawRing(x, y, 24, 2 * unit, '#B39AA5BE', {layer = 2})
end

-- The vortex is a spiral of motes along two arms that turn around its middle and fade toward its edge.
function Wind:drawVortex()
    if not self.vortex.enabled then
        return
    end
    local spot = Wind.vortexSpot
    for arm = 0, 1 do
        for mote = 1, 14 do
            local share = mote / 14
            local angle = -self.time * 2.4 + share * 4.2 + arm * math.pi
            local radius = spot[3] * share
            graphics2d.drawCircle(spot[1] + math.cos(angle) * radius, spot[2] + math.sin(angle) * radius, 2 + share * 4, {1, 1, 1, 0.7 * (1 - share * 0.8)}, {layer = 5})
        end
    end
end

-- A balloon is a shiny oval with a knot under it and a string that trails behind its motion.
function Wind:drawBalloon(balloon)
    local unit = Look.pixel
    local material = balloon.data.balloon
    local x, y = balloon.x, balloon.y
    local velocity = balloon.linearVelocity
    local path = self.string
    path[1], path[2] = x, y + 30
    for point = 1, 3 do
        local drag = point / 3
        path[point * 2 + 1] = x - velocity.x * 0.06 * drag + math.sin(self.time * 3 + point + x * 0.01) * 6 * drag
        path[point * 2 + 2] = y + 30 + point * 26
    end
    self.stringStroke.width = 2.5 * unit
    graphics2d.drawStroke(path, self.stringStroke)
    graphics2d.drawShape({x - 6, y + 22, 12, 10}, {startAngle = -math.pi * 0.75, sweep = math.pi / 2, color = material.shade, layer = 1})
    graphics2d.drawShape({x - 27, y - 32, 54, 62}, {kind = 'ellipse', color = material.shade, borderWidth = Look.outlinePixels * unit, borderColor = Look.ink, layer = 1})
    graphics2d.drawShape({x - 23, y - 30, 46, 54}, {kind = 'ellipse', color = material.fill, layer = 1})
    graphics2d.drawShape({x - 16, y - 22, 10, 18}, {kind = 'ellipse', rotation = 0.4, color = material.light, layer = 1})
end

-- A leaf is pointed at its tip and round near its stem, its lower half in the shade of its color and its upper half lit, with a midrib, two pairs of veins and a short stem, and turns with its body.
function Wind:drawLeaf(leaf)
    local unit = Look.pixel
    local colors = leaf.data.colors
    local x, y = leaf.x, leaf.y
    local cos, sin = math.cos(leaf.rotation), math.sin(leaf.rotation)
    local points, half, flat = self.leafPoints, self.leafHalf, self.leafFlat
    for index, source in ipairs(self.leafOutline) do
        local point = points[index]
        point[1], point[2] = x + source[1] * cos - source[2] * sin, y + source[1] * sin + source[2] * cos
        flat[index * 2 - 1], flat[index * 2] = point[1], point[2]
    end
    for index, source in ipairs(self.leafUpper) do
        local point = half[index]
        point[1], point[2] = x + source[1] * cos - source[2] * sin, y + source[1] * sin + source[2] * cos
    end
    local size = Wind.leafSize
    local stemX, stemY = x - cos * size.length / 2, y - sin * size.length / 2
    graphics2d.drawLine(stemX, stemY, stemX - cos * 8 + sin * 2, stemY - sin * 8 - cos * 2, 2.5 * unit, Look.ink, {layer = 2})
    graphics2d.drawPolygon(points, colors[2], {layer = 2})
    graphics2d.drawPolygon(half, colors[1], {layer = 2})
    self.leafStroke.width = 2.5 * unit
    graphics2d.drawStroke(flat, self.leafStroke)
    graphics2d.drawLine(stemX, stemY, x + cos * size.length * 0.42, y + sin * size.length * 0.42, 1.5 * unit, Wind.veinColor, {layer = 2})
    for _, along in ipairs(Wind.veins) do
        local vx, vy = x + cos * size.length * along, y + sin * size.length * along
        for _, side in ipairs({-1, 1}) do
            local reach = size.half * 0.6
            graphics2d.drawLine(vx, vy, vx + cos * reach - sin * side * reach, vy + sin * reach + cos * side * reach, 1.2 * unit, Wind.veinColor, {layer = 2})
        end
    end
end

function Wind:draw(area)
    Scenery.sky(self.camera, Wind.ground)
    Scenery.ground(Wind.ground)
    for _, side in ipairs({-1, 1}) do
        local x = side * (Wind.wall + 30)
        Look.block(x, (Wind.pillarTop + Wind.ground) / 2 + 10, 60, Wind.ground - Wind.pillarTop + 20, 'stone', 0)
        Look.block(x, Wind.pillarTop, 84, 22, 'stone', 1)
    end
    for _, fan in ipairs(self.fanList) do
        if fan.field.enabled then
            self:drawGusts(fan)
        end
        self:drawFan(fan)
    end
    self:drawVortex()
    for _, balloon in ipairs(self.balloons) do
        self:drawBalloon(balloon)
    end
    Look.drawAll(self.bodies, {layer = 1})
    local box = self.bodies[2]
    graphics2d.drawShape({box.x - 30, box.y - 6, 60, 12}, {rotation = box.rotation, color = '#B3C98E4A', layer = 1})
    for _, leaf in ipairs(self.leaves) do
        self:drawLeaf(leaf)
    end
    self.grab:draw()
end

return Wind
