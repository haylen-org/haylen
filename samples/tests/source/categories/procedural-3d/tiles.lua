-- Tiles that fit: a town of ten kinds of tiles on a grid of cells, filled by Wave Function Collapse. The names on the sides of the tiles are the only rules: every door opens on a road, every road leads on, every floor has a floor or a roof over it, and nothing hangs in the air. The person asks for a tower or a garden in a place of the town, and the rest grows around it by the same rules.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local Tiles = haylen.class('Tiles', Stage3D)

local primitives = graphics3d.primitives

Tiles.yaw = math.rad(-32)
Tiles.pitch = math.rad(34)

-- The cells of the town and the size of each in meters.
Tiles.width, Tiles.height, Tiles.depth = 7, 5, 7
Tiles.cell = m.vec3(1, 0.8, 1)
Tiles.origin = m.vec3(-3.5, 0, -3.5)
Tiles.bounds = m.box3d({-3.5, 0, -3.5}, {3.5, 4.6, 3.5})

-- The numbers of the tiles that the page names, which count from 0 in the order of `Tiles.kinds`.
Tiles.garden = 1
Tiles.house = 5
Tiles.floor = 6

-- The tiles by the names on their sides, each with the method that makes its model.
Tiles.kinds = {
    {weight = 6, sides = {right = 'air', left = 'air', back = 'air', forward = 'air', up = 'air', down = 'air'}},
    {model = 'makeGarden', weight = 1.2, sides = {right = 'grass', left = 'grass', back = 'grass', forward = 'grass', up = 'sky', down = 'base'}},
    {model = 'makeStraight', turns = 2, weight = 3, sides = {right = 'road', left = 'road', back = 'grass', forward = 'grass', up = 'sky', down = 'base'}},
    {model = 'makeCorner', turns = 4, weight = 1.5, sides = {right = 'road', left = 'grass', back = 'road', forward = 'grass', up = 'sky', down = 'base'}},
    {model = 'makeFork', turns = 4, weight = 1, sides = {right = 'road', left = 'road', back = 'road', forward = 'grass', up = 'sky', down = 'base'}},
    {model = 'makeHouse', turns = 4, weight = 1, sides = {right = 'wall', left = 'wall', back = 'door', forward = 'wall', up = 'floor', down = 'base'}},
    {model = 'makeFloor', weight = 1, sides = {right = 'wall', left = 'wall', back = 'wall', forward = 'wall', up = 'floor', down = 'floor'}},
    {model = 'makeHip', weight = 1, sides = {right = 'air', left = 'air', back = 'air', forward = 'air', up = 'sky', down = 'floor'}},
    {model = 'makeGable', turns = 2, weight = 1.5, sides = {right = 'air', left = 'air', back = 'air', forward = 'air', up = 'sky', down = 'floor'}},
    {model = 'makeTerrace', weight = 0.7, sides = {right = 'air', left = 'air', back = 'air', forward = 'air', up = 'sky', down = 'floor'}},
}

-- The names that fit each other besides themselves, and the door, which fits a road and no other door.
Tiles.connections = {{'grass', 'wall'}, {'wall', 'air'}, {'door', 'road'}, {'sky', 'air'}, {'base', 'ground'}, {'grass', 'air'}}
Tiles.oneSided = {'door'}

-- What lies around the town: no road leaves it, and everything stands on the ground.
Tiles.border = {right = 'grass', left = 'grass', back = 'grass', forward = 'grass', down = 'ground', up = 'air'}

Tiles.wishes = {{id = 'tower', text = 'A tower'}, {id = 'garden', text = 'A garden'}, {id = 'free', text = 'Whatever fits'}}

Tiles.code = [[
local town = procedural3d.waveFunctionCollapse({
    tiles = tiles, oneSided = {'door'}, connections = {{'door', 'road'}, {'grass', 'wall'}, ...},
    border = {down = 'ground', up = 'air', right = 'grass', left = 'grass', back = 'grass', forward = 'grass'},
    width = 7, height = 5, depth = 7, fixed = wishes, seed = 1,
})
world:setBatch(world:add({mesh = house, materials = paints}), town:matrices(5, {cellSize = {1, 0.8, 1}}))]]

function Tiles:enter()
    self.results = Results(self.entry.code)
    self.seed, self.share, self.wish = 1, 1, 'tower'
    self.wished = {['3:3'] = 'tower', ['1:5'] = 'garden'}

    self:look({bounds = Tiles.bounds, yaw = Tiles.yaw, pitch = Tiles.pitch})
    self:ground()
    self:buildModels()
    self:fill()
    self:legend({{'accent', 'Your wish'}, {'scenery', 'Road'}, {'good', 'Garden'}})
    self:frame({
        hint = 'Tap a place of the town to ask for a tower or a garden there. The rest of the town grows around it, and every door still opens on a road.',
        act = 'Ask for it',
        controls = {
            ui.formField{label = 'What to ask for', ui.stepper{id = 'wish', items = Tiles.wishes, selected = self.wish, wrap = true, onChange = function(event) self.wish = event.value end}},
            ui.formField{label = 'Weight of the houses', ui.slider{id = 'share', min = 0.2, max = 4, step = 0.2, value = self.share, showValue = true, onChange = function(event) self.share = event.value self:grow() end}},
            ui.button{id = 'another', text = 'Another town', onClick = function() self.seed = self.seed + 1 self:grow() end},
            ui.button{id = 'clear', text = 'Forget the wishes', onClick = function() self.wished = {} self:grow() end},
        },
    })
end

-- Draws every kind of tile as one batch, and a pin over each place where the person asked for something.
function Tiles:buildModels()
    local world = self:renderWorld()
    self.batches = {}
    for number, kind in ipairs(Tiles.kinds) do
        if kind.model then
            self.batches[number - 1] = world:add(self[kind.model](self))
        end
    end
    self.pinShape = self:join({
        {mesh = primitives.cylinder({topRadius = 0.13, bottomRadius = 0, height = 0.3, tangents = false}), paint = 'accent', at = m.vec3(0, 0.25, 0)},
        {mesh = primitives.sphere({radius = 0.14, tangents = false}), paint = 'accent', at = m.vec3(0, 0.44, 0)},
    })
    self.pins = world:add(self.pinShape)
end

-- Joins parts into one mesh, each with its paint, a name of the palette or a list of them for a part with several materials.
function Tiles:join(parts)
    local meshes, places, materials = {}, {}, {}
    for index, part in ipairs(parts) do
        meshes[index] = part.mesh
        places[index] = m.compose(part.at or m.vec3(0, 0, 0))
        for _, name in ipairs(type(part.paint) == 'table' and part.paint or {part.paint}) do
            materials[#materials + 1] = self:material(name)
        end
    end
    return {mesh = graphics3d.newMesh(graphics3d.meshTools.merge(meshes, places)), materials = materials}
end

-- A slab of a cell with the size and the middle of its top on the ground of the cell.
function Tiles.slab(width, depth, top, paint, x, z)
    return {mesh = primitives.box({size = m.vec3(width, top, depth), tangents = false}), paint = paint, at = m.vec3(x or 0, top / 2, z or 0)}
end

function Tiles:makeGarden()
    return self:join({
        Tiles.slab(1, 1, 0.05, 'good'),
        {mesh = primitives.cylinder({topRadius = 0.04, bottomRadius = 0.05, height = 0.2, tangents = false}), paint = 'wood', at = m.vec3(0, 0.15, 0)},
        {mesh = primitives.cylinder({topRadius = 0, bottomRadius = 0.26, height = 0.5, tangents = false}), paint = 'good', at = m.vec3(0, 0.45, 0)},
    })
end

function Tiles:makeStraight()
    return self:join({Tiles.slab(1, 1, 0.05, 'good'), Tiles.slab(1, 0.46, 0.06, 'scenery')})
end

function Tiles:makeCorner()
    return self:join({Tiles.slab(1, 1, 0.05, 'good'), Tiles.slab(0.73, 0.46, 0.06, 'scenery', 0.135), Tiles.slab(0.46, 0.27, 0.06, 'scenery', 0, 0.365)})
end

function Tiles:makeFork()
    return self:join({Tiles.slab(1, 1, 0.05, 'good'), Tiles.slab(1, 0.46, 0.06, 'scenery'), Tiles.slab(0.46, 0.27, 0.06, 'scenery', 0, 0.365)})
end

-- The walls of a tile leave a hand of room to the next one. A building gives the model its walls, its windows and its roof.
function Tiles.building(options)
    local half = 0.46
    return {mesh = procedural3d.buildingMesh({{-half, -half}, {half, -half}, {half, half}, {-half, half}}, options), paint = {'stone', 'body', 'bad'}}
end

-- The ground floor has its door at the back side, where the road comes, under an awning between two windows.
function Tiles:makeHouse()
    return self:join({
        Tiles.building({
            floors = 1, floorHeight = Tiles.cell.y, roof = {parapetHeight = 0},
            windows = {size = {0.16, 0.3}, sill = 0.28, spacing = 0.56, margin = 0.08, depth = 0.03},
        }),
        Tiles.slab(0.22, 0.03, 0.46, 'wood', 0, 0.47),
        {mesh = primitives.box({size = m.vec3(0.36, 0.04, 0.12), tangents = false}), paint = 'accent', at = m.vec3(0, 0.52, 0.52)},
        Tiles.slab(0.46, 0.04, 0.06, 'scenery', 0, 0.48),
    })
end

function Tiles:makeFloor()
    return self:join({Tiles.building({
        floors = 1, floorHeight = Tiles.cell.y, roof = {parapetHeight = 0},
        windows = {size = {0.2, 0.34}, sill = 0.24, spacing = 0.4, margin = 0.1, depth = 0.03},
    })})
end

function Tiles:makeHip()
    return self:join({Tiles.building({floors = 1, floorHeight = 0.02, roof = {shape = 'hip', pitch = 0.75, overhang = 0.03, thickness = 0.04}})})
end

function Tiles:makeGable()
    return self:join({Tiles.building({floors = 1, floorHeight = 0.02, roof = {shape = 'gable', pitch = 0.75, overhang = 0.03, thickness = 0.04}})})
end

function Tiles:makeTerrace()
    return self:join({
        Tiles.building({floors = 1, floorHeight = 0.03, roof = {parapetHeight = 0.12, parapetWidth = 0.05}}),
        {mesh = primitives.sphere({radius = 0.15, tangents = false}), paint = 'good', at = m.vec3(0.18, 0.15, 0.18)},
        {mesh = primitives.sphere({radius = 0.1, tangents = false}), paint = 'good', at = m.vec3(-0.2, 0.1, 0.1)},
    })
end

-- A tower is a floor of a house high over the ground, and everything under and over it follows from the rules.
function Tiles:fixedCells()
    local fixed = procedural3d.newTileGrid({width = Tiles.width, height = Tiles.height, depth = Tiles.depth})
    for key, wish in pairs(self.wished) do
        local x, z = key:match('(%d+):(%d+)')
        if wish == 'tower' then
            fixed:setTile({tonumber(x), Tiles.height - 2, tonumber(z)}, Tiles.floor)
        else
            fixed:setTile({tonumber(x), 0, tonumber(z)}, Tiles.garden)
        end
    end
    return fixed
end

-- Fills the town and draws it, and returns whether the wishes left a way to fill it.
function Tiles:fill()
    local tiles = {}
    for number, kind in ipairs(Tiles.kinds) do
        tiles[number] = {sides = kind.sides, turns = kind.turns, weight = number - 1 == Tiles.house and self.share or kind.weight}
    end
    local rules = {tiles = tiles, connections = Tiles.connections, oneSided = Tiles.oneSided}
    local options = {width = Tiles.width, height = Tiles.height, depth = Tiles.depth, border = Tiles.border, fixed = self:fixedCells(), attempts = 50, seed = self.seed}
    for key, value in pairs(rules) do
        options[key] = value
    end

    local town = procedural3d.waveFunctionCollapse(options)
    if not town then
        return false
    end
    self.town, self.number = town, self.seed
    for number, batch in pairs(self.batches) do
        self:renderWorld():setBatch(batch, town:matrices(number, {cellSize = Tiles.cell, origin = Tiles.origin}))
    end
    self:placePins()
    local fits = procedural3d.waveFunctionCollapseRules(rules):valid(town)
    self.results:set('fit', fits and 'pass' or 'fail', 'Every tile fits its neighbors', string.format('The town %d %s.', self.seed, fits and 'follows the rules in every cell' or 'breaks the rules'))
    self:count()
    return true
end

-- Grows the town again after a change of the controls. A seed that leaves no way to fill it keeps the town on screen.
function Tiles:grow()
    if not self:fill() then
        self:log('Town %d finds no way to fill every cell, so town %d stays.', self.seed, self.number)
    end
end

-- The first cell of a column with nothing in it, counted from the ground.
function Tiles:topOf(x, z)
    local y = 0
    while y < Tiles.height and self.town:tileAt({x, y, z}) ~= 0 do
        y = y + 1
    end
    return y
end

function Tiles:placePins()
    local pins = procedural3d.newTileGrid({width = Tiles.width, height = Tiles.height + 1, depth = Tiles.depth})
    for key in pairs(self.wished) do
        local x, z = key:match('(%d+):(%d+)')
        pins:setTile({tonumber(x), self:topOf(tonumber(x), tonumber(z)), tonumber(z)}, 0)
    end
    self:renderWorld():setBatch(self.pins, pins:matrices(0, {cellSize = Tiles.cell, origin = Tiles.origin}))
end

function Tiles:count()
    self.houses, self.floors, self.roads = 0, 0, 0
    for z = 0, Tiles.depth - 1 do
        for y = 0, Tiles.height - 1 do
            for x = 0, Tiles.width - 1 do
                local tile = self.town:tileAt({x, y, z})
                self.houses = self.houses + (tile == Tiles.house and 1 or 0)
                self.floors = self.floors + ((tile == Tiles.house or tile == Tiles.floor) and 1 or 0)
                self.roads = self.roads + ((tile > Tiles.garden and tile < Tiles.house) and 1 or 0)
            end
        end
    end
end

-- The column of a tap is the one whose tiles the ray meets first.
function Tiles:columnOf(ray)
    local nearest, column
    for z = 0, Tiles.depth - 1 do
        for x = 0, Tiles.width - 1 do
            local low = Tiles.origin + m.vec3(x, 0, z)
            local hit = ray:cast(m.box3d(low, low + m.vec3(1, self:topOf(x, z) * Tiles.cell.y, 1)))
            if hit and (not nearest or hit.distance < nearest) then
                nearest, column = hit.distance, string.format('%d:%d', x, z)
            end
        end
    end
    return column
end

function Tiles:act(ray)
    local column = self:columnOf(ray)
    if not column then
        return
    end
    local before = self.wished[column]
    self.wished[column] = self.wish ~= 'free' and self.wish or nil
    if not self:fill() then
        self.wished[column] = before
        self:log('No town fits all of these wishes, so the last one stays out.')
    end
end

function Tiles:update(dt)
    Tiles.super.update(self, dt)
    self:status(string.format('Town %d: %d houses with %d floors, %d cells of road', self.number, self.houses, self.floors, self.roads))
end

return Tiles
