-- A course of an app: a text file of rows of characters that an asset type of the app reads, one character for one cell, and the nodes that a course builds, whose coins and platforms carry the component types of the app. The test adds the types, and a course adds only nodes, meshes and components.
local haylen = require('haylen')
local m = require('haylen.math')

local Props = require('categories.nodes-3d.props')
local parts = require('categories.animation-3d.parts')

local Course = haylen.class('Course3D')

-- The side of a cell and how deep the blocks are, in meters.
Course.cell = 0.5
Course.depth = 0.9

-- The color of the raised middle of a coin, a deeper gold than its rim.
Course.coinRelief = {r = 0.93, g = 0.6, b = 0.16, a = 1}

-- What each character of a file stands for.
Course.kinds = {['#'] = 'block', ['o'] = 'coin', ['^'] = 'lift', ['>'] = 'slide', ['.'] = 'empty'}

-- Reads the rows of a file from the top down, turned around for the option `mirrored`, and refuses a character that stands for nothing and a row of another length with the line they are on.
function Course.read(bytes, path, options)
    local rows = {}
    for line in bytes:gmatch('[^\r\n]+') do
        for character in line:gmatch('.') do
            if not Course.kinds[character] then
                error(string.format('Line %d of the course "%s" holds "%s", which stands for nothing. Use "#", "o", "^", ">" and ".".', #rows + 1, path, character), 0)
            end
        end
        if rows[1] and #line ~= #rows[1] then
            error(string.format('Line %d of the course "%s" holds %d cells, while the first holds %d.', #rows + 1, path, #line, #rows[1]), 0)
        end
        rows[#rows + 1] = options.mirrored and line:reverse() or line
    end
    return {rows = rows, columns = #rows[1]}
end

-- Builds the nodes of a course under a node of their own in the tree, with the meshes of `looks` that follow them.
function Course:init(tree, meshes, looks, value)
    self.root = tree:add({name = 'Course'})
    self.meshes = meshes
    self.coins, self.platforms = {}, {}
    for index, row in ipairs(value.rows) do
        for column = 1, value.columns do
            local kind = Course.kinds[row:sub(column, column)]
            local place = m.vec3((column - 0.5 - value.columns / 2) * Course.cell, (#value.rows - index + 0.5) * Course.cell, 0)
            if kind == 'block' then
                local above = value.rows[index - 1]
                local open = not above or above:sub(column, column) ~= '#'
                self:addNode('Block', place, open and looks.grassBlock or looks.block)
            elseif kind == 'coin' then
                self.coins[#self.coins + 1] = self:addNode('Coin', place, looks.coin)
            elseif kind ~= 'empty' then
                self.platforms[#self.platforms + 1] = {node = self:addNode('Platform', place, looks.platform), lifts = kind == 'lift'}
            end
        end
    end
end

-- The pieces of each kind of cell, each a mesh with its material and its placement in the space of its node.
function Course.makeLooks()
    local cell, depth = Course.cell, Course.depth
    local block = {mesh = Props.roundedBox(m.vec3(cell - 0.012, cell - 0.012, depth), 0.03), material = parts.material('stone'), place = m.mat4()}
    local grass = {mesh = Props.roundedBox(m.vec3(cell, 0.1, depth + 0.05), 0.03), material = parts.material('grass'), place = m.compose({0, cell / 2 - 0.045, 0})}
    local upright = m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2)
    local disc = Props.cylinder(1, 1, 40)
    return {
        block = {block},
        grassBlock = {block, grass},
        coin = {
            {mesh = disc, material = parts.material('sun', {roughness = 0.35}), place = m.compose({0, 0, 0}, upright, {0.15, 0.045, 0.15})},
            {mesh = disc, material = parts.material(Course.coinRelief, {roughness = 0.4}), place = m.compose({0, 0, 0}, upright, {0.095, 0.055, 0.095})},
        },
        platform = {{mesh = Props.roundedBox(m.vec3(cell - 0.02, 0.14, depth - 0.1), 0.04), material = parts.material('coral'), place = m.mat4()}},
    }
end

function Course:addNode(name, place, pieces)
    local node = self.root:add({name = name, position = place})
    for _, piece in ipairs(pieces) do
        self.meshes:add(node, piece.mesh, piece.material, piece.place)
    end
    return node
end

function Course:destroy()
    self.root:destroy()
    self.meshes:removeGone()
end

return Course
