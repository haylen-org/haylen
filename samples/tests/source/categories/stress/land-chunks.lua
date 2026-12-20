-- The chunks of land of the test "Streamed 3D world" around the balloon. The land comes from a seed: its heights are fractal noise, sand by the water, grass, rock on steep slopes and high up, and snow on the peaks. Every frame it wants the chunks within the view distance of the balloon, builds the missing ones nearest first, a few at a time, and unloads the chunks that fell far behind. A build samples the heights of the chunk on the task pool with "sampleGridAsync", makes its vertices and picks its trees in a job of "haylen.jobs", and makes its mesh on the frame thread, with three levels of detail over one set of vertices and a skirt along its edges that hides the gaps between chunks of different levels.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local jobs = require('haylen.jobs')
local m = require('haylen.math')
local scene = require('haylen.scene')

local Lathe = require('categories.stress.lathe')

local LandChunks = haylen.class('LandChunks')

-- A chunk spans this many meters with a vertex every meter, and the noise of the land stretches over this many meters.
LandChunks.size = 32
LandChunks.scale = 140
LandChunks.octaves = 5

-- The heights of the land in meters: how far the noise lifts it, the level of the water, and where sand, rock and snow begin.
LandChunks.relief = 24
LandChunks.lift = 4
LandChunks.water = 0
LandChunks.sandLine = 1.2
LandChunks.rockLine = 11
LandChunks.snowLine = 17

-- The skirt hangs this far below the edges, and each chunk tries this many places for its trees.
LandChunks.skirt = 4
LandChunks.treeTries = 36
LandChunks.maximumBuilds = 4

-- The levels of detail of a chunk: every vertex near the camera, then every second and every fourth below a share of the narrower side of the view.
LandChunks.levels = {{step = 1}, {step = 2, screenSize = 0.5}, {step = 4, screenSize = 0.22}}

LandChunks.colors = {
    sand = {0.74, 0.6, 0.36}, grass = {0.22, 0.48, 0.16}, meadow = {0.36, 0.56, 0.2},
    rock = {0.4, 0.38, 0.36}, snow = {0.92, 0.94, 0.96},
}

function LandChunks:init(owner, world, seed)
    self.owner = owner
    self.world = world
    self.loaded = {}
    self.building = {}
    self.buildCount = 0
    self.loadedCount = 0
    self.treeCount = 0
    self.waiting = 0
    self.generation = 0
    self.ground = graphics3d.newMaterial({roughness = 0.92, doubleSided = true})
    self.leaves = graphics3d.newMaterial({roughness = 0.8})
    local green, wood = {0.2, 0.42, 0.2}, {0.4, 0.27, 0.16}
    self.tree = Lathe.mesh({
        {profile = {{0, 0.9, wood}, {0.22, 0.9, wood}, {0.22, 0, wood}, {0, 0, wood}}},
        {profile = {{0, 3.6, green}, {1, 2, green}, {0, 2, green}}},
        {profile = {{0, 2.6, green}, {1.4, 0.8, green}, {0, 0.8, green}}},
    }, {{segments = 9}, {segments = 6, screenSize = 0.04}, {segments = 4, screenSize = 0.015}}, 'stress-tree')
    LandChunks.indices = LandChunks.indices or LandChunks.grid()
    self:reseed(seed)
end

-- The height of the land for a value of the noise: hills above the water and shallow beds below it.
function LandChunks.shape(noise)
    local height = noise * LandChunks.relief + LandChunks.lift
    if height < LandChunks.water then
        return height * 0.3
    end
    return height
end

-- The height of the land at a point of the world.
function LandChunks:heightAt(x, z)
    return LandChunks.shape(self.noise:fractal(x / LandChunks.scale, z / LandChunks.scale, LandChunks.octaves))
end

-- The indices that every chunk shares, counted from 1: the triangles of each level of detail, followed by the skirt of that level, with the submesh of each level.
function LandChunks.grid()
    local size = LandChunks.size
    local side = size + 1
    local indices, ranges = {}, {}
    local function vertex(column, row)
        return row * side + column + 1
    end
    local function skirt(edge, place)
        return side * side + edge * side + place + 1
    end
    local function add(a, b, c)
        indices[#indices + 1], indices[#indices + 2], indices[#indices + 3] = a, b, c
    end
    for _, level in ipairs(LandChunks.levels) do
        local first, step = #indices, level.step
        for row = 0, size - step, step do
            for column = 0, size - step, step do
                add(vertex(column, row), vertex(column, row + step), vertex(column + step, row + step))
                add(vertex(column, row), vertex(column + step, row + step), vertex(column + step, row))
            end
        end
        -- The skirts run along the rows 0 and the last, then the columns 0 and the last.
        for place = 0, size - step, step do
            for edge, top in ipairs({{vertex(place, 0), vertex(place + step, 0)}, {vertex(place, size), vertex(place + step, size)}, {vertex(0, place), vertex(0, place + step)}, {vertex(size, place), vertex(size, place + step)}}) do
                local low, high = skirt(edge - 1, place), skirt(edge - 1, place + step)
                add(top[1], low, high)
                add(top[1], high, top[2])
            end
        end
        ranges[#ranges + 1] = {firstIndex = first + 1, indexCount = #indices - first, material = 1}
    end
    local lods = {}
    for index = 2, #LandChunks.levels do
        lods[#lods + 1] = {screenSize = LandChunks.levels[index].screenSize, submeshes = {ranges[index]}}
    end
    return {list = indices, submeshes = {ranges[1]}, lods = lods}
end

-- Starts a new land: every chunk unloads, and the builds still running are dropped when they finish.
function LandChunks:reseed(seed)
    for _, chunk in pairs(self.loaded) do
        self:unload(chunk)
    end
    self.seed = seed
    self.noise = m.noise2d(seed)
    self.generation = self.generation + 1
    self.loaded = {}
    self.building = {}
    self.loadedCount = 0
    self.treeCount = 0
end

function LandChunks.key(chunkX, chunkZ)
    return chunkX * 65536 + chunkZ
end

function LandChunks:unload(chunk)
    self.world:remove(chunk.instance)
    for _, tree in ipairs(chunk.trees) do
        self.world:remove(tree)
    end
    self.treeCount = self.treeCount - #chunk.trees
    self.loadedCount = self.loadedCount - 1
end

-- Unloads the chunks beyond the view distance and two more, and starts the builds of the missing chunks within the view distance nearest to the point.
function LandChunks:stream(x, z, distance)
    local size = LandChunks.size
    local centerX, centerZ = x / size - 0.5, z / size - 0.5
    local keep = (distance + 2) * (distance + 2)
    for key, chunk in pairs(self.loaded) do
        if (chunk.x - centerX) ^ 2 + (chunk.z - centerZ) ^ 2 > keep then
            self:unload(chunk)
            self.loaded[key] = nil
        end
    end

    local missing = {}
    local reach = distance * distance
    for chunkZ = math.floor(centerZ - distance), math.ceil(centerZ + distance) do
        for chunkX = math.floor(centerX - distance), math.ceil(centerX + distance) do
            local away = (chunkX - centerX) ^ 2 + (chunkZ - centerZ) ^ 2
            local key = LandChunks.key(chunkX, chunkZ)
            if away <= reach and not self.loaded[key] and not self.building[key] then
                missing[#missing + 1] = {x = chunkX, z = chunkZ, away = away}
            end
        end
    end
    self.waiting = #missing
    if #missing == 0 or self.buildCount >= LandChunks.maximumBuilds then
        return
    end
    table.sort(missing, function(a, b) return a.away < b.away end)
    for index = 1, math.min(#missing, LandChunks.maximumBuilds - self.buildCount) do
        self:build(missing[index].x, missing[index].z, distance)
    end
end

-- Builds one chunk in a task that the owner holds, and keeps it only when the land is the same and the balloon still wants it.
function LandChunks:build(chunkX, chunkZ, distance)
    local key = LandChunks.key(chunkX, chunkZ)
    local generation, size, scale = self.generation, LandChunks.size, LandChunks.scale
    self.building[key] = true
    self.buildCount = self.buildCount + 1
    scene.spawn(self.owner, function()
        local heights, failure = self.noise:sampleGridAsync({columns = size + 3, rows = size + 3, x = (chunkX * size - 1) / scale, y = (chunkZ * size - 1) / scale, step = 1 / scale, octaves = LandChunks.octaves}):await()
        if not heights then
            error(failure, 0)
        end
        local data, problem = jobs.spawn(function() return LandChunks.vertices(heights, chunkX, chunkZ, self.seed) end, {owner = self.owner}).promise:await()
        if not data then
            error(problem, 0)
        end
        self.buildCount = self.buildCount - 1
        if generation == self.generation then
            self.building[key] = nil
            self:bake(key, chunkX, chunkZ, data)
        end
    end)
end

-- The vertices of a chunk from the heights of its grid and a border of one sample around it, with the normal of the slope and the color of the height at each, its skirt and the places of its trees.
function LandChunks.vertices(heights, chunkX, chunkZ, seed)
    local size = LandChunks.size
    local side, columns = size + 1, size + 3
    local count = side * side + 4 * side
    local positions, normals, colors = collections.newFloatBuffer(count * 3), collections.newFloatBuffer(count * 3), collections.newFloatBuffer(count * 4)
    local shape = LandChunks.shape
    local function height(column, row)
        return shape(heights[(row + 1) * columns + column + 2])
    end
    local function write(vertex, x, y, z, nx, ny, nz, color)
        local at, tint = (vertex - 1) * 3, (vertex - 1) * 4
        positions[at + 1], positions[at + 2], positions[at + 3] = x, y, z
        normals[at + 1], normals[at + 2], normals[at + 3] = nx, ny, nz
        colors[tint + 1], colors[tint + 2], colors[tint + 3], colors[tint + 4] = color[1], color[2], color[3], 1
    end

    local slopes = {}
    for row = 0, size do
        for column = 0, size do
            local y = height(column, row)
            local dx, dz = height(column + 1, row) - height(column - 1, row), height(column, row + 1) - height(column, row - 1)
            local length = math.sqrt(dx * dx + 4 + dz * dz)
            local nx, ny, nz = -dx / length, 2 / length, -dz / length
            local vertex = row * side + column + 1
            slopes[vertex] = ny
            write(vertex, column, y, row, nx, ny, nz, LandChunks.paint(y, ny, heights[(row + 1) * columns + column + 2]))
        end
        jobs.checkpoint()
    end
    for edge = 0, 3 do
        for place = 0, size do
            local column, row = place, 0
            if edge == 1 then
                row = size
            elseif edge == 2 then
                column, row = 0, place
            elseif edge == 3 then
                column, row = size, place
            end
            local from = (row * side + column) * 3
            local tint = (row * side + column) * 4
            write(side * side + edge * side + place + 1, column, positions[from + 2] - LandChunks.skirt, row, normals[from + 1], normals[from + 2], normals[from + 3], {colors[tint + 1], colors[tint + 2], colors[tint + 3]})
        end
    end

    local trees = {}
    local random = m.random(seed * 1000003 + chunkX * 7919 + chunkZ * 104729)
    for _ = 1, LandChunks.treeTries do
        local column, row = random:integer(1, size - 1), random:integer(1, size - 1)
        local y = height(column, row)
        if y > LandChunks.sandLine + 0.4 and y < LandChunks.rockLine - 1 and slopes[row * side + column + 1] > 0.85 then
            trees[#trees + 1] = {x = column + random:range(-0.4, 0.4), y = y - 0.1, z = row + random:range(-0.4, 0.4), size = random:range(0.8, 1.4), turn = random:range(0, math.pi * 2)}
        end
    end
    return {positions = positions, normals = normals, colors = colors, trees = trees}
end

-- The color of the land at a height and a slope, given as the up share of its normal, with the noise breaking the grass into patches.
function LandChunks.paint(height, up, noise)
    local colors = LandChunks.colors
    if height < LandChunks.sandLine then
        return colors.sand
    end
    if height > LandChunks.snowLine and up > 0.7 then
        return colors.snow
    end
    if height > LandChunks.rockLine or up < 0.75 then
        return colors.rock
    end
    return math.floor(noise * 40) % 2 == 0 and colors.grass or colors.meadow
end

-- Makes the mesh of a built chunk and its trees in the render world.
function LandChunks:bake(key, chunkX, chunkZ, data)
    local indices = LandChunks.indices
    local mesh = graphics3d.newMesh({positions = data.positions, normals = data.normals, colors = data.colors, indices = indices.list, submeshes = indices.submeshes, lods = indices.lods})
    local originX, originZ = chunkX * LandChunks.size, chunkZ * LandChunks.size
    local chunk = {x = chunkX, z = chunkZ, mesh = mesh, trees = {}}
    chunk.instance = self.world:add({mesh = mesh, materials = {self.ground}, transform = m.compose({originX, 0, originZ})})
    for index, tree in ipairs(data.trees) do
        local transform = m.compose({originX + tree.x, tree.y, originZ + tree.z}, m.fromAxisAngle(m.vec3(0, 1, 0), tree.turn), {tree.size, tree.size, tree.size})
        chunk.trees[index] = self.world:add({mesh = self.tree, materials = {self.leaves}, transform = transform})
    end
    self.loaded[key] = chunk
    self.loadedCount = self.loadedCount + 1
    self.treeCount = self.treeCount + #chunk.trees
end

-- The triangles of the land in the loaded chunks at their finest level.
function LandChunks:triangles()
    return self.loadedCount * LandChunks.size * LandChunks.size * 2
end

return LandChunks
