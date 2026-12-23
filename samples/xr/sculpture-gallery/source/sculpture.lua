-- A sculpture on its plinth, built from the primitives of the engine in meters: the shape that its piece names, the finish that the person picked and the motion that they start and stop. Each part of a shape goes to a place that the time of the piece alone decides, so a piece that stops keeps its pose and goes on from it.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Collection = require('collection')
local Style = require('style')

local Sculpture = haylen.class('Sculpture')

-- The plinth, whose top carries the shape, and where every piece stands along z.
Sculpture.plinth = m.vec3(0.8, 0.45, 0.8)
Sculpture.z = -2

-- The boards of the tower: how many, the size of the lowest, how much of it the highest keeps, how far apart they lie, a little less than their height so they rest on each other, and the turn between two of them with how far the tide moves it.
Sculpture.tower = {count = 22, side = 0.62, height = 0.06, top = 0.55, step = 0.056, turn = 0.1, tide = 0.07}

-- The rings from the outermost in, the thickness of their tubes, the pins between them and the ball in the middle.
Sculpture.rings = {radii = {0.62, 0.48, 0.34}, tube = 0.024, pin = 0.012, ball = 0.15, speeds = {0.35, 0.55, 0.8}}

-- The knot and the round table that it turns on, which its lowest bend sinks into by a few centimeters.
Sculpture.knot = {radius = 0.42, tube = 0.1, table = 0.05, sink = 0.04, speed = 0.4}

-- The stones from the lowest up, each with its half width, its half height, its half depth and its turn, how deep each one sits in the stone under it and how far they sway.
Sculpture.stones = {sizes = {{0.36, 0.14, 0.3, 0.3}, {0.21, 0.17, 0.19, 1.2}, {0.28, 0.1, 0.24, -0.5}, {0.15, 0.13, 0.14, 0.8}, {0.1, 0.08, 0.09, 2}}, sink = 0.016, sway = 0.012}

-- The axis that the pieces lean around, from the front to the back of the hall.
Sculpture.depth = m.vec3(0, 0, 1)

-- The turn that stands a flat ring or knot upright, and the one that lays a rod along x.
Sculpture.upright = m.fromAxisAngle(m.right(), m.halfPi)
Sculpture.sideways = m.fromAxisAngle(Sculpture.depth, m.halfPi)

function Sculpture:init(world, piece)
    self.world = world
    self.piece = piece
    self.time = 0
    self.parts = {}
    self.colored = {}
    self.base = m.vec3(piece.x, Sculpture.plinth.y, Sculpture.z)
    self.finishes = {}
    for _, finish in ipairs(piece.finishes) do
        self.finishes[finish.id] = graphics3d.newMaterial({baseColor = m.color(finish.color), roughness = finish.roughness, metallic = finish.metallic or 0})
    end
    self.brass = graphics3d.newMaterial({baseColor = m.color(Style.color.brass), roughness = 0.3, metallic = 1})

    local plaster = graphics3d.newMaterial({baseColor = m.color('#FFFAF7F1'), roughness = 0.9})
    self:add(graphics3d.primitives.roundedBox({size = Sculpture.plinth, radius = 0.015}), plaster, function()
        return m.compose({piece.x, Sculpture.plinth.y / 2, Sculpture.z})
    end)
    Sculpture.builders[piece.id](self)
    self:refresh()
    self:place()
end

-- Adds a part of the mesh `data` whose place the function `place` gives for the time of the piece, in the `material`, or in the finish of the piece without one.
function Sculpture:add(data, material, place)
    local mesh = graphics3d.newMesh(data, {pickable = true})
    local instance = self.world:add({mesh = mesh, materials = {material or self.finishes[self.piece.finishes[1].id]}, layers = 1})
    self.parts[#self.parts + 1] = {instance = instance, place = place}
    if not material then
        self.colored[#self.colored + 1] = instance
    end
end

-- What builds the shape of each piece, by the id of the piece.
Sculpture.builders = {}

-- Boards on one pole, each a little smaller than the one under it and turned from it by an angle that rises and falls.
function Sculpture.builders.tower(self)
    local tower = Sculpture.tower
    for index = 0, tower.count - 1 do
        local side = tower.side * (1 - (1 - tower.top) * index / (tower.count - 1))
        local data = graphics3d.primitives.roundedBox({size = m.vec3(side, tower.height, side), radius = 0.018, segments = 3})
        local height = tower.height / 2 + index * tower.step
        self:add(data, nil, function(time)
            local turn = time * 0.2 + index * (tower.turn + tower.tide * math.sin(time * 0.5))
            return m.compose(self.base + m.vec3(0, height, 0), m.fromAxisAngle(m.up(), turn))
        end)
    end
end

-- A ring that turns on a post, a second one on two pins in it and a third one on two pins in the second, with a ball on a rod through its middle.
function Sculpture.builders.rings(self)
    local rings = Sculpture.rings
    local outer, middle, inner = rings.radii[1], rings.radii[2], rings.radii[3]
    local post = 0.14
    local center = self.base + m.vec3(0, post + outer, 0)
    local turns = {
        function(time) return m.fromAxisAngle(m.up(), time * rings.speeds[1]) end,
        function(time) return m.fromAxisAngle(m.right(), 0.6 + time * rings.speeds[2]) end,
        function(time) return m.fromAxisAngle(m.up(), 0.8 + time * rings.speeds[3]) end,
    }
    local function turnOf(depth, time)
        local turn = turns[1](time)
        for index = 2, depth do
            turn = turn * turns[index](time)
        end
        return turn
    end

    self:add(graphics3d.primitives.cylinder({topRadius = 0.03, bottomRadius = 0.09, height = post}), self.brass, function()
        return m.compose(self.base + m.vec3(0, post / 2, 0))
    end)
    for depth, radius in ipairs(rings.radii) do
        self:add(graphics3d.primitives.torus({radius = radius, tube = rings.tube, radialSegments = 24, tubularSegments = 128}), nil, function(time)
            return m.compose(center, turnOf(depth, time) * Sculpture.upright)
        end)
    end

    -- The pins lie along x in the first ring and along y in the second, the axes that the ring inside each one turns around.
    local pins = {{depth = 1, from = middle, to = outer, axis = m.right(), turn = Sculpture.sideways}, {depth = 2, from = inner, to = middle, axis = m.up(), turn = m.quat()}}
    for _, pin in ipairs(pins) do
        local data = graphics3d.primitives.cylinder({topRadius = rings.pin, bottomRadius = rings.pin, height = pin.to - pin.from})
        for _, side in ipairs({-1, 1}) do
            local offset = pin.axis * (side * (pin.from + pin.to) / 2)
            self:add(data, self.brass, function(time)
                local turn = turnOf(pin.depth, time)
                return m.compose(center + turn:rotate(offset), turn * pin.turn)
            end)
        end
    end
    self:add(graphics3d.primitives.cylinder({topRadius = rings.pin, bottomRadius = rings.pin, height = inner * 2}), self.brass, function(time)
        return m.compose(center, turnOf(3, time) * Sculpture.sideways)
    end)
    self:add(graphics3d.primitives.sphere({radius = rings.ball, widthSegments = 64, heightSegments = 32}), self.brass, function(time)
        return m.compose(center, turnOf(3, time))
    end)
end

-- A knot that stands on one of its three bends on a round table, which turns with it. The bends reach one and a half times the radius of the knot from its middle.
function Sculpture.builders.knot(self)
    local knot = Sculpture.knot
    local height = knot.table - knot.sink + knot.radius * 1.5 + knot.tube
    self:add(graphics3d.primitives.cylinder({topRadius = 0.3, bottomRadius = 0.3, height = knot.table, radialSegments = 96}), self.brass, function(time)
        return m.compose(self.base + m.vec3(0, knot.table / 2, 0), m.fromAxisAngle(m.up(), time * knot.speed))
    end)
    self:add(graphics3d.primitives.torusKnot({radius = knot.radius, tube = knot.tube, tubularSegments = 320, radialSegments = 32}), nil, function(time)
        return m.compose(self.base + m.vec3(0, height, 0), m.fromAxisAngle(m.up(), time * knot.speed) * Sculpture.upright)
    end)
end

-- Stones that rest on each other and sway together, the highest the most.
function Sculpture.builders.stones(self)
    local stones = Sculpture.stones
    local data = graphics3d.primitives.icosphere({radius = 1, subdivisions = 15})
    local top = 0
    for index, size in ipairs(stones.sizes) do
        local height = top + size[2]
        top = height + size[2] - stones.sink
        self:add(data, nil, function(time)
            local lean = (index - 1) * stones.sway
            local offset = m.vec3(math.sin(time * 0.9) * lean, height, math.cos(time * 0.7) * lean)
            local tilt = m.fromAxisAngle(Sculpture.depth, -math.sin(time * 0.9) * lean)
            return m.compose(self.base + offset, tilt * m.fromAxisAngle(m.up(), size[4]), {size[1], size[2], size[3]})
        end)
    end
end

-- Takes the finish that the person picked.
function Sculpture:refresh()
    local material = self.finishes[Collection.finish(self.piece).id]
    for _, instance in ipairs(self.colored) do
        instance.materials = {material}
    end
end

function Sculpture:owns(instance)
    for _, part in ipairs(self.parts) do
        if part.instance == instance then
            return true
        end
    end
    return false
end

function Sculpture:setShown(shown)
    for _, part in ipairs(self.parts) do
        part.instance.visible = shown
    end
end

function Sculpture:place()
    for _, part in ipairs(self.parts) do
        part.instance.transform = part.place(self.time)
    end
end

function Sculpture:update(dt)
    if Collection.isMoving(self.piece) then
        self.time = self.time + dt
        self:place()
    end
end

return Sculpture
