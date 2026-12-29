-- Streamed tiles: a rover drives a wide loop over a land of terrain tiles that stream around it, each tile filled from one noise of the whole land and placed a few per frame nearest first, shaded in a checker so every tile reads, while the tiles past the unload radius go. Two rings over the rover show the load and unload radii, which the person sets, and the chunks of tiles side by side meet without cracks. The code card shows the loop of the streaming.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')
local terrain3d = require('haylen.terrain3d')
local ui = require('haylen.ui')

local Test = require('harness.test')
local TerrainChunks = require('categories.terrain-3d.chunks')
local outdoors = require('categories.graphics-3d.outdoors')

local StreamedTiles = haylen.class('StreamedTiles', Test)

-- The samples along each side of a tile, its meters, the meters that the highest hill reaches and the radius of the loop of the rover.
StreamedTiles.resolution = 33
StreamedTiles.size = 32
StreamedTiles.relief = 18
StreamedTiles.loop = 70

-- The tiles that the streaming places in one frame at most, so the land grows around the rover over a few frames.
StreamedTiles.placesPerFrame = 2

-- The load and unload radii in meters that the person picks between.
StreamedTiles.radiiItems = {{id = 'near', text = 'Near'}, {id = 'middle', text = 'Middle'}, {id = 'far', text = 'Far'}}
StreamedTiles.radii = {near = {load = 32, unload = 48}, middle = {load = 48, unload = 72}, far = {load = 72, unload = 108}}

-- The two greens of the checker of the tiles.
StreamedTiles.greens = {'#FF7BC74D', '#FF5FA83E'}

-- The height of the rings of the radii, over the highest hill.
StreamedTiles.ringHeight = 21

StreamedTiles.code = [[
local land = terrain3d.newTiles({tile = {resolution = 33, size = 32, height = 24, chunkCells = 8},
    loadRadius = 48, unloadRadius = 72})
for _, key in ipairs(land:update(rover).wanted) do
    local tile = land:newTile(key.column, key.row)
    tile:setHeights(heightsOf(key.column, key.row))
    land:place(key.column, key.row, tile)
end]]

function StreamedTiles:enter()
    self.time = 0
    self.speed = 0.12
    self.noise = m.noise2d(17)
    self.heights = collections.newFloatBuffer(StreamedTiles.resolution * StreamedTiles.resolution)
    self.world = graphics3d.renderWorld(scene.world(self))
    self.greens = {}
    for index, color in ipairs(StreamedTiles.greens) do
        self.greens[index] = graphics3d.newMaterial({baseColor = m.color(color), roughness = 0.95})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.9, a = 1}, groundColor = {r = 0.3, g = 0.26, b = 0.2, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.92, b = 0.8, a = 1}, intensity = 3, direction = m.vec3(-0.6, -0.8, -0.4), castsShadows = true, shadowDistance = 120})

    local primitives = graphics3d.primitives
    local amber = graphics3d.newMaterial({baseColor = m.color('#FFFFC93C'), roughness = 0.45})
    self.rover = self.world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(2, 1, 3), radius = 0.25, segments = 3})), materials = {amber}})
    local ring = graphics3d.newMesh(primitives.ring({innerRadius = 0.97, outerRadius = 1, thetaSegments = 128}))
    self.loadRing = self.world:add({mesh = ring, materials = {graphics3d.newMaterial({model = 'unlit', baseColor = m.color('#FFFFC93C')})}, castsShadows = false})
    self.unloadRing = self.world:add({mesh = ring, materials = {graphics3d.newMaterial({model = 'unlit', baseColor = m.color('#FFF0473E')})}, castsShadows = false})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 60, 60), farPlane = 400, clearColor = {r = 0.62, g = 0.76, b = 0.92, a = 1}})
    self:stream(StreamedTiles.radii.middle)
    self:frame({
        hint = 'The tiles nearest the rover come first, a few in each frame, the yellow ring is the load radius and the red ring the unload radius, so a tile goes only once the rover left it far behind and a tile it turns back to stays. The checker shows where each tile starts, and the hills run across the seams without a step or a crack.',
        controls = {
            ui.formField{label = 'Radii', ui.stepper{id = 'radii', items = StreamedTiles.radiiItems, selected = 'middle', onChange = function(event) self:stream(StreamedTiles.radii[event.selected]) end}},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = 0, max = 0.4, step = 0.02, value = self.speed, showValue = true, onChange = function(event) self.speed = event.value end}},
        },
        focus = 'radii',
    })
end

-- Starts the streaming again with other radii: the tiles and their chunks go, and the land fills again around the rover.
function StreamedTiles:stream(radii)
    if self.chunks then
        self.chunks:clear()
    end
    self.radii = radii
    self.land = terrain3d.newTiles({tile = {resolution = StreamedTiles.resolution, size = StreamedTiles.size, height = 24, chunkCells = 8}, loadRadius = radii.load, unloadRadius = radii.unload})
    self.chunks = TerrainChunks({world = self.world, source = self.land, materials = function(chunk) return {self:green(chunk.tile)} end})
    self.queue = {}
    self.placed = 0
end

-- The green of a tile, which alternates like the squares of a checker.
function StreamedTiles:green(tile)
    return self.greens[(tile.column + tile.row) % 2 + 1]
end

-- The height in meters of the land at a point of x and z, from one noise for the whole land, so tiles side by side agree on their shared edges.
function StreamedTiles:heightAt(x, z)
    local hills = self.noise:fractal(x / 60, z / 60, {octaves = 4}) * 0.5 + 0.5
    return hills * StreamedTiles.relief
end

-- Fills the tile at the column and the row with the heights of the land and places it.
function StreamedTiles:placeTile(column, row)
    local count = StreamedTiles.resolution
    local spacing = StreamedTiles.size / (count - 1)
    local heights = self.heights
    for sample = 0, count - 1 do
        for across = 0, count - 1 do
            local x = column * StreamedTiles.size + across * spacing
            local z = row * StreamedTiles.size + sample * spacing
            heights[sample * count + across + 1] = self:heightAt(x, z)
        end
    end
    local tile = self.land:newTile(column, row)
    tile:setHeights(heights)
    self.land:place(column, row, tile)
    self.placed = self.placed + 1
end

-- Queues the tiles that the streaming wants now, nearest first, and places a few of the queue in each frame, skipping those it no longer waits for.
function StreamedTiles:streamAround(viewer)
    local news = self.land:update(viewer)
    for _, key in ipairs(news.wanted) do
        self.queue[#self.queue + 1] = key
    end
    local placed = 0
    while placed < StreamedTiles.placesPerFrame and #self.queue > 0 do
        local key = table.remove(self.queue, 1)
        if self.land:isWanted(key.column, key.row) then
            self:placeTile(key.column, key.row)
            placed = placed + 1
        end
    end
end

-- Drives the rover around its loop on the ground of the placed tiles, and keeps the camera behind it and above it.
function StreamedTiles:drive(dt)
    self.time = self.time + dt * self.speed
    local angle = self.time
    local loop = StreamedTiles.loop
    local x, z = math.cos(angle) * loop, math.sin(angle) * loop
    local position = m.vec3(x, self:heightAt(x, z) + 0.5, z)
    local heading = m.vec3(-math.sin(angle), 0, math.cos(angle))
    self.rover.transform = m.compose(position, m.fromAxisAngle(m.up(), math.atan(heading.x, heading.z)))
    local middle = m.vec3(x, StreamedTiles.ringHeight, z)
    self.loadRing.transform = m.compose(middle, nil, {self.radii.load, 1, self.radii.load})
    self.unloadRing.transform = m.compose(middle, nil, {self.radii.unload, 1, self.radii.unload})
    self.eye.position = position - heading * 70 + m.vec3(0, 75, 0)
    self.eye:lookAt(position)
    return position
end

function StreamedTiles:update(dt)
    StreamedTiles.super.update(self, dt)
    local viewer = self:drive(dt)
    self:streamAround(viewer)
    self.chunks:update(self.eye.position)
    self:status(string.format('Tiles %d, waiting %d, placed so far %d, chunks %d, meshes built %d', self.land.tileCount, #self.queue, self.placed, self.chunks.count, self.chunks.built))
end

function StreamedTiles:render()
    outdoors.render(self, self.world, self.eye)
end

return StreamedTiles
