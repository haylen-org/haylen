-- The chunks of a terrain, or of terrain tiles, in a render world: one mesh instance for each chunk that the viewer wants, whose mesh builds again only when an edit changed the samples of the chunk, and none for the chunks that the viewer no longer wants.
local haylen = require('haylen')
local m = require('haylen.math')

local TerrainChunks = haylen.class('TerrainChunks')

-- The table `options` takes the render `world`, the `source`, a `Terrain3D` or a `TerrainTiles3D`, `materials`, a function that returns the list of materials of the instance of a chunk, and the `lodDistance` of the choice of chunks, 2 by default.
function TerrainChunks:init(options)
    self.world = options.world
    self.source = options.source
    self.materials = options.materials
    self.lodDistance = options.lodDistance or 2
    self.kept = {}
    self.count = 0
    self.built = 0
end

-- The key of a chunk names its tile, its level, its place and the edges it stitches, so a chunk that stitches to another neighbor is another mesh.
function TerrainChunks.key(chunk)
    local tile = chunk.tile
    return string.format('%d:%d:%d:%d:%d:%d', tile.column, tile.row, chunk.level, chunk.column, chunk.row, chunk.stitches)
end

-- Keeps one instance for each chunk that the viewer at the `Vec3` wants, builds the mesh of a chunk again only when its revision changed, and removes the instances of the chunks it no longer wants. The field `built` counts the meshes built so far.
function TerrainChunks:update(viewer)
    local wanted = {}
    local count = 0
    for _, chunk in ipairs(self.source:selectChunks(viewer, {lodDistance = self.lodDistance})) do
        local key = TerrainChunks.key(chunk)
        local kept = self.kept[key]
        if kept and kept.revision ~= chunk.revision then
            self.world:remove(kept.instance)
            kept = nil
        end
        if not kept then
            local instance = self.world:add({mesh = self.source:newChunkMesh(chunk), materials = self.materials(chunk), transform = m.compose(chunk.origin)})
            kept = {instance = instance, revision = chunk.revision}
            self.built = self.built + 1
        end
        wanted[key] = kept
        count = count + 1
    end

    for key, kept in pairs(self.kept) do
        if not wanted[key] then
            self.world:remove(kept.instance)
        end
    end
    self.kept = wanted
    self.count = count
end

-- Removes the instance of every chunk, such as before the chunks of other terrain tiles take their place.
function TerrainChunks:clear()
    for _, kept in pairs(self.kept) do
        self.world:remove(kept.instance)
    end
    self.kept = {}
    self.count = 0
end

return TerrainChunks
