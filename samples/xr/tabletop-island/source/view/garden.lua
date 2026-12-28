-- The plants on the screen: one batch for each kind. The shader springs them up, sways them and shrinks them away by the times that each copy carries, so a batch changes only as a plant comes, leaves or moves with the ground.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')

local Copies = require('view.copies')
local Plants = require('life.plants')

local Garden = haylen.class('Garden')

-- The kinds that lie too low for a shadow that anyone would miss.
Garden.low = {flowers = true, lily = true, coral = true}

function Garden:init(world, island)
    self.world, self.island = world, island
    self.material = graphics3d.newMaterial({shader = assets.shader('shaders/plant.shader')})
    self.material:set('plant_feel', {0.85, 0, 0, 0})
    self.beds = {}
    for _, name in ipairs(Plants.names) do
        -- A plant that leaves still stands for a moment beside the one that took its place.
        local most = Plants.kinds[name].most * 2
        self.beds[name] = {
            instance = world:add({mesh = assets.load('models/' .. name .. '.glb').meshes[1], materials = {self.material}, castsShadows = not Garden.low[name]}),
            most = most,
            matrices = collections.newFloatBuffer(16 * most),
            data = collections.newFloatBuffer(4 * most),
            visible = collections.newFloatBuffer(most),
        }
    end
end

-- The height at which a plant stands: a lily floats, and everything else stands on the ground.
function Garden:heightOf(plant)
    if plant.kind == 'lily' then
        return self.island.water:surfaceAt(plant.x, plant.z)
    end
    return self.island.land:heightAt(plant.x, plant.z)
end

function Garden:update()
    local plants, land = self.island.plants, self.island.land
    self.world.time = plants.time + self.island:progress() * self.island.step
    local floats = plants:count('lily') > 0 and self.island.steps or 0
    if self.revision == plants.revision and self.landRevision == land.revision and self.floats == floats then
        return
    end
    self.revision, self.landRevision, self.floats = plants.revision, land.revision, floats

    local counts = {}
    for _, plant in ipairs(plants.list) do
        local bed = self.beds[plant.kind]
        local copy = counts[plant.kind] or 0
        if copy < bed.most then
            counts[plant.kind] = copy + 1
            Copies.write(bed.matrices, copy * 16, plant.x, self:heightOf(plant), plant.z, plant.turn, plant.size)
            bed.data:set(copy * 4 + 1, plant.bornAt, plant.leftAt or 0, plant.seed, Plants.kinds[plant.kind].sway)
            bed.visible[copy + 1] = 1
        end
    end
    for name, bed in pairs(self.beds) do
        for copy = (counts[name] or 0) + 1, bed.most do
            bed.visible[copy] = 0
        end
        bed.instance.visible = counts[name] ~= nil
        self.world:setBatch(bed.instance, bed.matrices, {customData = bed.data, visible = bed.visible})
    end
end

return Garden
