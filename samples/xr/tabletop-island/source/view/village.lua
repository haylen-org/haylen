-- The cottages on the screen, whose windows light as it gets dark.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Copies = require('view.copies')
local Village = require('life.village')

local VillageView = haylen.class('VillageView')

-- Where the smoke leaves the chimney of a cottage of the size 1, in its own space.
VillageView.chimney = {x = 0.009, y = 0.0435, z = -0.006}

-- The light that falls out of the windows at night: its strength, how far it reaches and how high it hangs before the door, in meters.
VillageView.lamp = {intensity = 0.0042, range = 0.16, height = 0.022, ahead = 0.03, color = '#FFFFB45E'}

function VillageView:init(world, island)
    self.world, self.island = world, island
    self.material = graphics3d.newMaterial({shader = assets.shader('shaders/plant.shader')})
    self.material:set('plant_feel', {0.8, 0, 0, 0})
    self.instance = world:add({mesh = assets.load('models/cottage.glb').meshes[1], materials = {self.material}, visible = false})
    self.matrices = collections.newFloatBuffer(16 * Village.most)
    self.data = collections.newFloatBuffer(4 * Village.most)
    self.visible = collections.newFloatBuffer(Village.most)
    self.lamps = {}
    for index = 1, Village.most do
        self.lamps[index] = world:addLight({type = 'point', color = VillageView.lamp.color, intensity = 0, range = VillageView.lamp.range})
    end
end

function VillageView:update(darkness, effects, dt)
    self.material:set('plant_glow', {1, 0.70, 0.32, 0.1 + 3.4 * darkness})
    local village, land = self.island.village, self.island.land
    for index, lamp in ipairs(self.lamps) do
        lamp.intensity = village.list[index] and VillageView.lamp.intensity * darkness or 0
    end
    for index, cottage in ipairs(village.list) do
        if not cottage.leftAt then
            effects:pour('smoke', cottage, self:chimneyOf(cottage), 1.6 * dt)
        end
    end
    if self.revision == village.revision and self.landRevision == land.revision then
        return
    end
    self.revision, self.landRevision = village.revision, land.revision
    self.instance.visible = #village.list > 0
    for index = 1, Village.most do
        local cottage = village.list[index]
        self.visible[index] = cottage and 1 or 0
        if cottage then
            Copies.write(self.matrices, (index - 1) * 16, cottage.x, land:heightAt(cottage.x, cottage.z), cottage.z, cottage.turn, cottage.size)
            local ahead = VillageView.lamp.ahead
            self.lamps[index].position = m.vec3(cottage.x + math.sin(cottage.turn) * ahead, land:heightAt(cottage.x, cottage.z) + VillageView.lamp.height, cottage.z + math.cos(cottage.turn) * ahead)
            self.data:set((index - 1) * 4 + 1, cottage.bornAt, cottage.leftAt or 0, cottage.seed, 0)
        end
    end
    self.world:setBatch(self.instance, self.matrices, {customData = self.data, visible = self.visible})
end

function VillageView:chimneyOf(cottage)
    local at, size = VillageView.chimney, cottage.size
    local cosine, sine = math.cos(cottage.turn) * size, math.sin(cottage.turn) * size
    return {x = cottage.x + at.x * cosine + at.z * sine, y = self.island.land:heightAt(cottage.x, cottage.z) + at.y * size, z = cottage.z - at.x * sine + at.z * cosine}
end

return VillageView
