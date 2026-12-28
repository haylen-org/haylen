-- The workshop that the first-person view walks: a closed room with a floor of boards, plaster walls over a wainscot, beams under the ceiling, a board of tools on the wall ahead, a workbench along the left wall, a shelf of paint along the right one, a window, crates, a rug and a door behind, all built from the primitives of the engine in meters.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Workshop = haylen.class('Workshop3D')

-- The walls from inside: the left, the right, the front and the back one, and the height of the ceiling.
Workshop.left, Workshop.right, Workshop.front, Workshop.back = -2.3, 2.95, -2.8, 4.7
Workshop.ceiling = 3
Workshop.wainscot = 0.95
-- Where the beams cross under the ceiling, on both sides of each lamp.
Workshop.beams = {-2.4, -0.75, 0.7, 2.1, 3.5}

Workshop.palette = {
    boardLight = {color = '#FFC08A52', roughness = 0.75},
    boardDark = {color = '#FFAE7844', roughness = 0.75},
    beam = {color = '#FF7A4E2C', roughness = 0.8},
    trim = {color = '#FF8E5C34', roughness = 0.7},
    plaster = {color = '#FFF0DEBC', roughness = 0.95},
    pegboard = {color = '#FF3F6F9E', roughness = 0.85},
    steel = {color = '#FFD6D9DE', roughness = 0.35, metallic = 1},
    iron = {color = '#FF5A6072', roughness = 0.5, metallic = 0.6},
    red = {color = '#FFE0483E', roughness = 0.5},
    yellow = {color = '#FFFFC93C', roughness = 0.45},
    green = {color = '#FF43B97F', roughness = 0.55},
    blue = {color = '#FF3F86E8', roughness = 0.5},
    cream = {color = '#FFFBEFD2', roughness = 0.9},
    clay = {color = '#FFC9683C', roughness = 0.85},
    leaf = {color = '#FF4FA64A', roughness = 0.8},
}

-- The board of tools on the wall ahead: its middle and its size.
Workshop.toolBoard = {x = -0.25, y = 1.72, width = 2.3, height = 1.05}

-- Builds the room in the render world `world`, on the layer that the camera of the eyes draws.
function Workshop:init(world, layer)
    self.world, self.layer = world, layer
    self.materials = {}
    for name, look in pairs(Workshop.palette) do
        self.materials[name] = graphics3d.newMaterial({baseColor = look.color, roughness = look.roughness, metallic = look.metallic or 0})
    end
    self.materials.sky = graphics3d.newMaterial({baseColor = '#FF000000', emissiveColor = '#FF8FD0FF', emissiveStrength = 3})
    local primitives = graphics3d.primitives
    self.meshes = {
        slab = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.02, segments = 2})),
        block = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.08, segments = 3})),
        round = graphics3d.newMesh(primitives.cylinder({topRadius = 0.5, bottomRadius = 0.5, height = 1, radialSegments = 32})),
        pot = graphics3d.newMesh(primitives.cylinder({topRadius = 0.5, bottomRadius = 0.36, height = 1, radialSegments = 32})),
        ball = graphics3d.newMesh(primitives.sphere({radius = 0.5})),
        ring = graphics3d.newMesh(primitives.torus({radius = 0.5, tube = 0.12, radialSegments = 16, tubularSegments = 40})),
    }
    self:buildShell()
    self:buildFront()
    self:buildBench()
    self:buildShelf()
    self:buildCrates()
    self:buildBack()
end

-- Adds a mesh by name with a material by name around the point `x`, `y`, `z`, as large as the last three numbers say in meters, turned by `turn`, and returns its item.
function Workshop:add(mesh, material, x, y, z, width, height, depth, turn)
    return self.world:add({mesh = self.meshes[mesh], materials = {self.materials[material]}, transform = m.compose({x, y, z}, turn, {width, height, depth}), layers = self.layer})
end

-- The boards of the floor, the plaster of the four walls, the wainscot along them and the beams under the ceiling.
function Workshop:buildShell()
    local left, right, front, back, ceiling = Workshop.left, Workshop.right, Workshop.front, Workshop.back, Workshop.ceiling
    local width, depth, middleX, middleZ = right - left, back - front, (left + right) / 2, (front + back) / 2
    self:add('slab', 'plaster', middleX, ceiling / 2, front - 0.1, width + 0.4, ceiling, 0.2)
    self:add('slab', 'plaster', middleX, ceiling / 2, back + 0.1, width + 0.4, ceiling, 0.2)
    self:add('slab', 'plaster', left - 0.1, ceiling / 2, middleZ, 0.2, ceiling, depth + 0.4)
    self:add('slab', 'plaster', right + 0.1, ceiling / 2, middleZ, 0.2, ceiling, depth + 0.4)
    self:add('slab', 'plaster', middleX, ceiling + 0.1, middleZ, width + 0.4, 0.2, depth + 0.4)
    self:add('slab', 'beam', middleX, -0.08, middleZ, width + 0.4, 0.1, depth + 0.4)

    local boards = 15
    local board = width / boards
    for column = 1, boards do
        local x = left + (column - 0.5) * board
        local joint = front + depth * (0.3 + (column * 5 % 7) / 14)
        self:add('slab', column % 2 == 0 and 'boardLight' or 'boardDark', x, -0.02, (front + joint) / 2, board - 0.008, 0.04, joint - front - 0.008)
        self:add('slab', column % 3 == 0 and 'boardDark' or 'boardLight', x, -0.02, (joint + back) / 2, board - 0.008, 0.04, back - joint - 0.008)
    end
    -- The lamps hang level with the beams, whose shadows would cover the ceiling whole.
    for _, z in ipairs(Workshop.beams) do
        self:add('block', 'beam', middleX, ceiling - 0.08, z, width, 0.18, 0.2).castsShadows = false
    end
    self:panel(left, front, width, true, 0.02)
    self:panel(left, back, width, true, -0.02)
    self:panel(left, front, depth, false, 0.02)
    self:panel(right, front, depth, false, -0.02)
end

-- Lines a wall of the length `length` from the corner `x`, `z` with upright boards under a rail, `out` meters in front of the plaster.
function Workshop:panel(x, z, length, across, out)
    local count = math.floor(length / 0.26)
    local step, height = length / count, Workshop.wainscot
    for index = 1, count do
        local along = (index - 0.5) * step
        local material = index % 2 == 0 and 'boardLight' or 'boardDark'
        if across then
            self:add('slab', material, x + along, height / 2, z + out / 2, step - 0.008, height, 0.02)
        else
            self:add('slab', material, x + out / 2, height / 2, z + along, 0.02, height, step - 0.008)
        end
    end
    local railX, railZ = across and x + length / 2 or x + out, across and z + out or z + length / 2
    self:add('block', 'trim', railX, height, railZ, across and length or 0.06, 0.08, across and 0.06 or length)
    self:add('block', 'trim', railX, 0.06, railZ, across and length or 0.05, 0.12, across and 0.05 or length)
end

-- The wall ahead: the board with its tools and the window with a plant on its sill.
function Workshop:buildFront()
    local z, board = Workshop.front, Workshop.toolBoard
    self:add('slab', 'pegboard', board.x, board.y, z + 0.02, board.width, board.height, 0.04)
    self:frame(board.x, board.y, z + 0.035, board.width, board.height, 0.07)
    self:buildTools(board.x, board.y, z + 0.07)

    local x, y, width, height = 2.05, 1.85, 1.1, 1.0
    self:add('slab', 'sky', x, y, z + 0.01, width, height, 0.02)
    self:frame(x, y, z + 0.03, width, height, 0.1)
    self:add('slab', 'trim', x, y, z + 0.03, 0.05, height, 0.05)
    self:add('slab', 'trim', x, y, z + 0.03, width, 0.05, 0.05)
    self:add('block', 'trim', x, y - height / 2 - 0.07, z + 0.1, width + 0.3, 0.06, 0.24)
    self:plant(x + 0.32, y - height / 2 - 0.04, z + 0.12, 0.16)
end

-- A wooden frame around a rectangle of a wall that faces the back of the room.
function Workshop:frame(x, y, z, width, height, thickness)
    for side = -1, 1, 2 do
        self:add('block', 'trim', x + side * width / 2, y, z, thickness, height + thickness, 0.07)
        self:add('block', 'trim', x, y + side * height / 2, z, width + thickness, thickness, 0.07)
    end
end

-- The tools on their hooks: a saw, a hammer, a wrench, screwdrivers of three sizes like the one in the hand, and a level.
function Workshop:buildTools(x, y, z)
    self:add('slab', 'steel', x - 0.62, y + 0.24, z, 0.56, 0.13, 0.012, m.fromAxisAngle(m.forward(), 0.06))
    self:add('block', 'red', x - 0.98, y + 0.24, z, 0.15, 0.19, 0.035)

    self:add('round', 'boardLight', x + 0.08, y + 0.08, z, 0.045, 0.44, 0.045)
    self:add('block', 'iron', x + 0.08, y + 0.32, z, 0.22, 0.075, 0.07)

    self:add('block', 'steel', x + 0.42, y + 0.14, z, 0.05, 0.36, 0.02)
    self:add('ring', 'steel', x + 0.42, y - 0.08, z, 0.1, 0.06, 0.1, m.fromAxisAngle(m.right(), math.pi / 2))
    self:add('block', 'steel', x + 0.385, y + 0.36, z, 0.035, 0.1, 0.025, m.fromAxisAngle(m.forward(), -0.35))
    self:add('block', 'steel', x + 0.455, y + 0.36, z, 0.035, 0.1, 0.025, m.fromAxisAngle(m.forward(), 0.35))

    for index, color in ipairs({'red', 'green', 'yellow'}) do
        local at, size = x + 0.62 + index * 0.13, 1.25 - index * 0.17
        self:add('round', color, at, y + 0.3, z, 0.055, 0.17 * size, 0.055)
        self:add('round', 'steel', at, y + 0.3 - 0.21 * size, z, 0.018, 0.26 * size, 0.018)
    end

    self:add('block', 'yellow', x - 0.55, y - 0.3, z, 0.8, 0.09, 0.045)
    self:add('round', 'green', x - 0.55, y - 0.3, z + 0.012, 0.04, 0.13, 0.04, m.fromAxisAngle(m.forward(), math.pi / 2))
    for index = 1, 3 do
        self:add('ring', index == 2 and 'red' or 'blue', x + 0.1 + index * 0.24, y - 0.32, z, 0.17, 0.12, 0.17, m.fromAxisAngle(m.right(), math.pi / 2))
    end
end

-- The workbench along the left wall, with a vise, a toolbox, a jar of pencils and a birdhouse that waits for its paint.
function Workshop:buildBench()
    local x, z, top = Workshop.left + 0.36, -1.35, 0.92
    self:add('block', 'boardLight', x, top - 0.04, z, 0.7, 0.09, 2.3)
    self:add('slab', 'trim', x, 0.3, z, 0.56, 0.05, 2.1)
    for side = -1, 1, 2 do
        self:add('block', 'trim', x + 0.24, top / 2, z + side * 1.02, 0.1, top - 0.08, 0.1)
        self:add('block', 'trim', x - 0.24, top / 2, z + side * 1.02, 0.1, top - 0.08, 0.1)
    end

    self:add('block', 'red', x, top + 0.13, z - 0.55, 0.26, 0.22, 0.5)
    self:add('block', 'iron', x, top + 0.25, z - 0.55, 0.28, 0.05, 0.52)
    self:add('round', 'iron', x, top + 0.34, z - 0.55, 0.035, 0.3, 0.035, m.fromAxisAngle(m.right(), math.pi / 2))

    self:add('block', 'boardDark', x, top + 0.16, z + 0.1, 0.24, 0.3, 0.24)
    for side = -1, 1, 2 do
        self:add('slab', 'red', x, top + 0.36, z + 0.1 + side * 0.09, 0.32, 0.03, 0.26, m.fromAxisAngle(m.right(), side * 0.75))
    end
    self:add('round', 'iron', x + 0.12, top + 0.18, z + 0.1, 0.09, 0.02, 0.09, m.fromAxisAngle(m.forward(), math.pi / 2))

    self:add('block', 'blue', x + 0.18, top + 0.07, z + 0.85, 0.2, 0.12, 0.16)
    self:add('block', 'blue', x + 0.12, top + 0.17, z + 0.85, 0.06, 0.12, 0.18)
    self:add('block', 'blue', x + 0.26, top + 0.17, z + 0.85, 0.06, 0.12, 0.18)
    self:add('round', 'steel', x + 0.34, top + 0.12, z + 0.85, 0.03, 0.18, 0.03, m.fromAxisAngle(m.forward(), math.pi / 2))
    self:add('round', 'steel', x + 0.42, top + 0.12, z + 0.85, 0.02, 0.18, 0.02)

    self:barrel(x + 0.05, 0.3, z + 1.65)
    self:plan(1.75, 1.85, 1.3, 0.85)
end

-- The plan of a boat in a frame on the left wall, with the lines of its hull, its mast and its sail.
function Workshop:plan(y, z, width, height)
    local x = Workshop.left + 0.02
    self:add('slab', 'pegboard', x, y, z, 0.03, height, width)
    for side = -1, 1, 2 do
        self:add('block', 'trim', x + 0.015, y, z + side * width / 2, 0.06, height + 0.07, 0.07)
        self:add('block', 'trim', x + 0.015, y + side * height / 2, z, 0.06, 0.07, width + 0.07)
    end
    local front = x + 0.02
    self:add('slab', 'cream', front, y - 0.12, z, 0.01, 0.02, 0.8)
    self:add('slab', 'cream', front, y - 0.27, z, 0.01, 0.02, 0.46)
    self:add('slab', 'cream', front, y + 0.09, z, 0.01, 0.4, 0.02)
    for side = -1, 1, 2 do
        self:add('slab', 'cream', front, y - 0.195, z + side * 0.315, 0.01, 0.02, 0.23, m.fromAxisAngle(m.right(), side * -0.72))
        self:add('slab', 'cream', front, y + 0.11, z + side * 0.13, 0.01, 0.02, 0.42, m.fromAxisAngle(m.right(), side * 0.95))
    end
end

-- The shelf of paint along the right wall, two boards on brackets with tins and boxes.
function Workshop:buildShelf()
    local x, z = Workshop.right - 0.16, 0.5
    local colors = {'red', 'yellow', 'blue', 'green', 'cream', 'clay'}
    for level = 0, 1 do
        local y = 1.4 + level * 0.52
        self:add('block', 'boardLight', x, y, z, 0.32, 0.05, 2.4)
        for side = -1, 1, 2 do
            self:add('block', 'iron', x + 0.02, y - 0.07, z + side * 0.95, 0.24, 0.1, 0.04)
        end
        for index = 0, 5 do
            local place, color = z - 0.98 + index * 0.39, colors[(index * 5 + level * 2) % 6 + 1]
            if (index + level) % 4 == 3 then
                self:add('block', 'boardDark', x, y + 0.14, place, 0.24, 0.22, 0.3)
            else
                self:add('round', color, x, y + 0.13, place, 0.2, 0.2, 0.2)
                self:add('round', 'steel', x, y + 0.235, place, 0.21, 0.02, 0.21)
            end
        end
    end
end

-- The crates under the window, a yellow one stacked on the larger, and the rug in the middle of the room.
function Workshop:buildCrates()
    self:crate('boardLight', 1.85, 0, -2.15, 0.8, 0.12)
    self:crate('yellow', 1.95, 0.8, -2.2, 0.42, -0.25)
    self:crate('boardDark', 2.35, 0, -1.15, 0.6, -0.2)
    self:add('slab', 'red', 0.3, 0.008, -0.5, 2, 0.016, 1.5)
    self:add('slab', 'cream', 0.3, 0.011, -0.5, 1.8, 0.016, 1.3)
    self:add('slab', 'blue', 0.3, 0.014, -0.5, 1.66, 0.016, 1.16)
end

-- A crate with a frame around its sides, standing on the height `y`.
function Workshop:crate(material, x, y, z, size, angle)
    local turn = m.fromAxisAngle(m.up(), angle)
    self:add('slab', material, x, y + size / 2, z, size * 0.94, size * 0.96, size * 0.94, turn)
    local edge = size * 0.12
    for _, corner in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
        local reach = (size - edge) / 2
        local at = turn:rotate(m.vec3(corner[1] * reach, 0, corner[2] * reach))
        self:add('slab', 'trim', x + at.x, y + size / 2, z + at.z, edge, size, edge, turn)
    end
    for level = 0, 1 do
        local height = y + edge / 2 + level * (size - edge)
        for side = -1, 1, 2 do
            local across, along = turn:rotate(m.vec3(0, 0, side * (size - edge) / 2)), turn:rotate(m.vec3(side * (size - edge) / 2, 0, 0))
            self:add('slab', 'trim', x + across.x, height, z + across.z, size, edge, edge * 0.98, turn)
            self:add('slab', 'trim', x + along.x, height, z + along.z, edge * 0.98, edge, size, turn)
        end
    end
end

-- The wall behind: the door with its frame and its knob, a barrel in one corner and a tall plant in the other.
function Workshop:buildBack()
    local x, z, width, height = 0.35, Workshop.back, 1, 2.05
    for index = 0, 3 do
        self:add('slab', index % 2 == 0 and 'boardDark' or 'boardLight', x + (index - 1.5) * width / 4, height / 2, z - 0.05, width / 4 - 0.008, height, 0.06)
    end
    for _, y in ipairs({0.45, 1.6}) do
        self:add('block', 'iron', x, y, z - 0.09, width * 0.9, 0.08, 0.02)
    end
    self:frame(x, height / 2, z - 0.05, width + 0.1, height, 0.12)
    self:add('ball', 'yellow', x + 0.38, 1.02, z - 0.13, 0.08, 0.08, 0.08)
    self:barrel(-1.75, 0.34, z - 0.55)
    self:crate('boardLight', 2.35, 0, z - 0.6, 0.7, 0.1)
    self:plant(2.35, 0.7, z - 0.6, 0.36)
end

-- A barrel of the radius with iron hoops, standing on the floor.
function Workshop:barrel(x, radius, z)
    self:add('round', 'boardDark', x, 0.44, z, radius * 1.84, 0.88, radius * 1.84)
    self:add('round', 'boardLight', x, 0.44, z, radius * 2, 0.5, radius * 2)
    self:add('round', 'trim', x, 0.885, z, radius * 1.66, 0.02, radius * 1.66)
    for _, y in ipairs({0.12, 0.26, 0.62, 0.76}) do
        local wide = (y == 0.12 or y == 0.76) and 1.92 or 2.06
        self:add('round', 'iron', x, y, z, radius * wide, 0.05, radius * wide)
    end
end

-- A clay pot of the width with a bush of leaves, standing on the height `y`.
function Workshop:plant(x, y, z, width)
    self:add('pot', 'clay', x, y + width * 0.4, z, width, width * 0.8, width)
    self:add('round', 'clay', x, y + width * 0.8, z, width * 1.12, width * 0.18, width * 1.12)
    for index = 0, 4 do
        local angle = index * math.pi * 2 / 5
        self:add('ball', 'leaf', x + math.cos(angle) * width * 0.3, y + width * 1.2, z + math.sin(angle) * width * 0.3, width * 0.6, width * 0.7, width * 0.6)
    end
    self:add('ball', 'leaf', x, y + width * 1.55, z, width * 0.7, width * 0.8, width * 0.7)
end

return Workshop
