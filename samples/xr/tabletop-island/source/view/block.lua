-- The block of land and sea on the screen: one mesh for the ground, one for the water and one batch of grass, which never change. The heights, the water and the soil reach their shaders as small textures of floats, so a hand that shapes the land rebuilds nothing.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Copies = require('view.copies')
local Grid = require('life.grid')
local Style = require('style')
local config = require('config')

local Block = haylen.class('Block')

-- The squares along each side of the sheet that bends into the round block, the rows of its rounded lip and of its cut, and the radius of the lip in meters.
Block.squares = 88
Block.lipRows = 4
Block.cutRows = 6
Block.lip = 0.0035

-- How far the swell moves the open sea, in meters, and how far its cut stands behind the cut of the land, so the two never fight.
Block.swell = 0.0007
Block.waterInset = 0.0004

-- The tufts of grass: how many, and the seed of their places.
Block.tufts = 2600
Block.tuftSeed = 9

function Block:init(world, island)
    self.world, self.island = world, island
    self.heights, self.heightField = Block.newField()
    self.soils, self.soilField = Block.newField()
    self.depths = collections.newFloatBuffer(Grid.count)
    self.waterFields = {}
    for index = 1, 2 do
        local _, field = Block.newField()
        self.waterFields[index] = field
    end
    self:addGround()
    self:addWater()
    self:addGrass()
    self:packSoil(1, #Grid.inside)
    self.soilField:update(self.soils)
    self:sendWater()
    self:sendWater()
end

-- A buffer of a float for each cell and the texture that takes its bytes as they are.
function Block.newField()
    local side = Grid.side
    return collections.newFloatBuffer(Grid.count), graphics.newTexture(side, side, {dynamic = true, filter = 'nearest', colorSpace = 'linear', fill = '#00000000', announcesLoss = false})
end

function Block:addGround()
    local look = {color_sand = 'sand', color_wet_sand = 'wetSand', color_dry = 'straw', color_grass = 'grass', color_lush = 'lush', color_rock = 'rock', color_snow = 'snow', color_soil = 'soil', color_clay = 'clay', color_stone = 'stone', color_depths = 'depths', color_bed = 'bed'}
    self.ground = graphics3d.newMaterial({shader = assets.shader('shaders/ground.shader')})
    for uniform, name in pairs(look) do
        self.ground:set(uniform, Style.land[name])
    end
    self.ground:set('block_shape', {config.land.radius, Block.lip, config.stand.cut, 0})
    self.ground:set('ground_field', self.heightField)
    self.ground:set('soil_field', self.soilField)
    self.groundMesh = self.world:add({mesh = Block.sheet(config.land.radius, Block.lip), materials = {self.ground}})
end

function Block:addWater()
    self.water = graphics3d.newMaterial({shader = assets.shader('shaders/water.shader'), alphaMode = 'blend'})
    self.water:set('color_shallow', Style.land.shallow)
    self.water:set('color_deep', Style.land.deep)
    self.water:set('color_foam', Style.land.foam)
    self.water:set('water_feel', {0.10, 0.014, 0, 0.16})
    self.water:set('ground_field', self.heightField)
    self.waterMesh = self.world:add({mesh = Block.sheet(config.land.radius - Block.waterInset, 0), materials = {self.water}, castsShadows = false})
end

-- A square sheet bent into a disc, with its cut hanging from its rim. The first texture coordinate is 1 on the cut, and the second one runs up the cut from 0 to 1. A rounded lip gets rows of its own between the two.
function Block.sheet(radius, lip)
    local count = Block.squares
    local sheet = {positions = {}, normals = {}, uv0 = {}, indices = {}}
    local flat = radius - lip
    for row = 0, count do
        for column = 0, count do
            local u, v = 2 * column / count - 1, 2 * row / count - 1
            Block.addPoint(sheet, u * math.sqrt(1 - v * v / 2) * flat, v * math.sqrt(1 - u * u / 2) * flat, 0, 0, m.up())
        end
    end
    for row = 0, count - 1 do
        for column = 0, count - 1 do
            local corner = row * (count + 1) + column + 1
            Block.addSquare(sheet, corner, corner + count + 1, corner + 1, corner + count + 2)
        end
    end

    local ring = Block.rim(count)
    if lip > 0 then
        for row = 1, Block.lipRows do
            local reach = flat + lip * math.sin(math.pi / 2 * row / Block.lipRows)
            ring = Block.addRing(sheet, ring, reach / flat, 0, 0)
            flat = reach
        end
    end
    ring = Block.addRing(sheet, ring, 1, 1, 1, true)
    for row = Block.cutRows - 1, 0, -1 do
        ring = Block.addRing(sheet, ring, 1, 1, row / Block.cutRows)
    end
    return graphics3d.newMesh(sheet)
end

function Block.addPoint(sheet, x, z, onCut, share, normal)
    local place = #sheet.positions + 1
    sheet.positions[place] = m.vec3(x, 0, z)
    sheet.normals[place] = normal
    sheet.uv0[place] = m.vec2(onCut, share)
    return place
end

-- Two triangles of a square whose corners come by columns, the ones of the first row and then the ones of the second.
function Block.addSquare(sheet, a, b, c, d)
    local indices = sheet.indices
    local first = #indices
    indices[first + 1], indices[first + 2], indices[first + 3] = a, b, d
    indices[first + 4], indices[first + 5], indices[first + 6] = a, d, c
end

-- The points of the sheet around its rim, once around the block.
function Block.rim(count)
    local ring = {}
    for column = 0, count - 1 do
        ring[#ring + 1] = column + 1
    end
    for row = 0, count - 1 do
        ring[#ring + 1] = row * (count + 1) + count + 1
    end
    for column = count, 1, -1 do
        ring[#ring + 1] = count * (count + 1) + column + 1
    end
    for row = count, 1, -1 do
        ring[#ring + 1] = row * (count + 1) + 1
    end
    return ring
end

-- Adds a ring of points outside or under another one and joins the two, or starts the cut with a ring of its own for `apart`, since its normals look out.
function Block.addRing(sheet, ring, scale, onCut, share, apart)
    local below = {}
    for index, point in ipairs(ring) do
        local from = sheet.positions[point]
        local x, z = from.x * scale, from.z * scale
        local normal = onCut == 1 and m.vec3(x, 0, z):normalized() or m.up()
        below[index] = Block.addPoint(sheet, x, z, onCut, share, normal)
    end
    if not apart then
        for index = 1, #ring do
            local after = index % #ring + 1
            Block.addSquare(sheet, ring[index], ring[after], below[index], below[after])
        end
    end
    return below
end

-- Spreads the tufts evenly over the block, each at its place for good.
function Block:addGrass()
    local random = m.random(Block.tuftSeed)
    local matrices = collections.newFloatBuffer(16 * Block.tufts)
    local data = collections.newFloatBuffer(4 * Block.tufts)
    local golden = math.pi * (3 - math.sqrt(5))
    for tuft = 0, Block.tufts - 1 do
        local reach = math.sqrt((tuft + 0.5) / Block.tufts) * (config.land.radius - 0.012)
        local x = reach * math.cos(tuft * golden) + random:range(-0.004, 0.004)
        local z = reach * math.sin(tuft * golden) + random:range(-0.004, 0.004)
        Copies.write(matrices, tuft * 16, x, 0.03, z, random:range(0, 2 * math.pi), random:range(0.75, 1.35))
        data[tuft * 4 + 1] = random:range(0, 1)
    end
    self.grass = graphics3d.newMaterial({shader = assets.shader('shaders/grass.shader'), doubleSided = true})
    self.grass:set('ground_field', self.heightField)
    self.grass:set('soil_field', self.soilField)
    self.meadow = self.world:add({mesh = assets.load('models/tuft.glb').meshes[1], materials = {self.grass}, castsShadows = false})
    self.world:setBatch(self.meadow, matrices, {customData = data})
end

-- Writes the soil of some cells as one number each, eight bits for the green, the wetness and the snow.
function Block:packSoil(first, last)
    local soils, green, wetness, snow = self.soils, self.island.soil.green, self.island.soil.wetness, self.island.soil.snow
    local floor = math.floor
    for place = first, last do
        local cell = Grid.inside[place]
        soils[cell] = floor(green[cell] * 255) + floor(wetness[cell] * 255) * 256 + floor(snow[cell] * 255) * 65536
    end
end

-- Copies a field into a buffer, row by row.
function Block.copy(buffer, field)
    local side = Grid.side
    for first = 1, Grid.count, side do
        buffer:set(first, table.unpack(field, first, first + side - 1))
    end
end

function Block:sendWater()
    Block.copy(self.depths, self.island.water.depths)
    self.waterFields[1], self.waterFields[2] = self.waterFields[2], self.waterFields[1]
    self.waterFields[1]:update(self.depths)
    self.water:set('water_field', self.waterFields[1])
    self.water:set('water_field_before', self.waterFields[2])
end

-- Shows the island of this frame, after a step of it ended for `stepped`.
function Block:update(stepped)
    local land = self.island.land
    if stepped or self.revision ~= land.revision then
        self.revision = land.revision
        Block.copy(self.heights, land.heights)
        self.heightField:update(self.heights)
    end
    if stepped then
        self:packSoil(self.island:lastSoilRange())
        self.soilField:update(self.soils)
        self:sendWater()
    end
    self.water:set('block_water', {config.land.radius, self.island:progress(), Block.swell, 0})
end

return Block
