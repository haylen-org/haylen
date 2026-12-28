-- The land as the rays of the controllers feel it: a coarse sheet over the ground that no camera shows, so a beam ends where it meets the island. It follows the land while a session runs.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local TouchSheet = haylen.class('TouchSheet')

-- The layer that only the rays see, the squares along each side and the seconds between two looks at the land.
TouchSheet.layer = 8
TouchSheet.squares = 26
TouchSheet.every = 0.25

function TouchSheet:init(world, land)
    self.land = land
    self.untilNext = 0
    local count = TouchSheet.squares
    self.places, self.positions = {}, {}
    local indices = {}
    for row = 0, count do
        for column = 0, count do
            local u, v = 2 * column / count - 1, 2 * row / count - 1
            local x, z = u * math.sqrt(1 - v * v / 2) * config.land.radius, v * math.sqrt(1 - u * u / 2) * config.land.radius
            self.places[#self.places + 1] = {x = x, z = z}
            if row < count and column < count then
                local corner = row * (count + 1) + column + 1
                for _, index in ipairs({corner, corner + count + 1, corner + count + 2, corner, corner + count + 2, corner + 1}) do
                    indices[#indices + 1] = index
                end
            end
        end
    end
    self:measure()
    local box = m.box3d({-config.land.radius, -0.01, -config.land.radius}, {config.land.radius, config.land.peak + 0.01, config.land.radius})
    self.mesh = graphics3d.newMesh({positions = self.positions, indices = indices, dynamic = true, pickable = true, bounds = box})
    self.instance = world:add({mesh = self.mesh, materials = {graphics3d.newMaterial({model = 'unlit'})}, layers = TouchSheet.layer, castsShadows = false})
end

function TouchSheet:measure()
    for index, place in ipairs(self.places) do
        self.positions[index] = m.vec3(place.x, math.max(0, self.land:heightAt(place.x, place.z)), place.z)
    end
end

function TouchSheet:update(dt)
    self.untilNext = self.untilNext - dt
    if self.untilNext > 0 or self.revision == self.land.revision then
        return
    end
    self.untilNext, self.revision = TouchSheet.every, self.land.revision
    self:measure()
    self.mesh:updateVertices({positions = self.positions})
end

return TouchSheet
