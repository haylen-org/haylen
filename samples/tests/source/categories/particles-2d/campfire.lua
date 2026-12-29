-- The campfires of the tests: a picture of stones and logs whose flames are particles. A fire burns between its logs, so the whole picture draws behind the flames and its front logs and stones draw once more in front of them, as a mesh cut out of the same image, which covers the feet of the flames. This is the one place that says where the wood of each picture burns.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')

local Town = require('categories.lighting-2d.town')

local Campfire = haylen.class('Campfire')

-- The painted flame stands on this share of its size under the middle of its frame, so an emitter sits that much over the wood.
Campfire.foot = 0.36

-- Each picture with its region of the image, the heart of its fire between the logs, where the flames stand, and the outlines of the logs and the stones in front of it, all in pixels of the picture.
Campfire.pictures = {
    embers = {
        path = 'effects/campfire.png',
        source = {0, 0, 256, 160},
        heart = {130, 103},
        front = {
            {{79, 57}, {79, 47}, {84, 37}, {92, 28}, {100, 24}, {105, 24}, {122, 37}, {141, 52}, {166, 66}, {184, 78}, {191, 83}, {194, 92}, {192, 104}, {161, 107}, {147, 97}, {133, 87}, {123, 78}, {110, 69}, {101, 71}},
            {{111, 65}, {125, 78}, {127, 83}, {119, 89}, {112, 97}, {106, 108}, {72, 104}, {71, 95}, {76, 88}, {90, 79}, {102, 71}},
            {{11, 104}, {14, 90}, {21, 80}, {28, 76}, {45, 80}, {60, 92}, {66, 101}, {72, 101}, {98, 105}, {116, 112}, {125, 121}, {129, 128}, {133, 120}, {145, 110}, {160, 104}, {180, 100}, {192, 101}, {200, 88}, {210, 78}, {221, 75}, {235, 85}, {243, 98}, {246, 110}, {240, 124}, {222, 132}, {208, 130}, {200, 142}, {180, 150}, {158, 154}, {138, 148}, {128, 140}, {115, 150}, {100, 153}, {82, 152}, {60, 143}, {49, 132}, {35, 133}, {18, 122}},
        },
    },
    logs = {
        path = 'particles-2d/props.png',
        source = {412, 398, 452, 264},
        heart = {216, 128},
        front = {
            {{114, 78}, {114, 64}, {117, 48}, {130, 38}, {160, 24}, {165, 25}, {186, 37}, {230, 64}, {300, 104}, {318, 118}, {327, 135}, {326, 155}, {316, 180}, {244, 176}, {228, 162}, {198, 141}, {145, 106}, {122, 88}},
            {{100, 126}, {103, 118}, {145, 102}, {202, 141}, {165, 162}, {115, 162}},
            {{163, 156}, {200, 138}, {232, 162}, {204, 190}, {190, 168}},
            {{72, 220}, {80, 185}, {112, 158}, {140, 154}, {175, 158}, {195, 170}, {204, 186}, {215, 176}, {245, 170}, {300, 168}, {318, 176}, {335, 150}, {360, 136}, {395, 134}, {420, 150}, {430, 180}, {432, 200}, {400, 230}, {355, 239}, {340, 230}, {330, 245}, {300, 254}, {215, 257}, {192, 245}, {160, 254}, {110, 247}, {80, 232}},
        },
    },
}

-- The argument `picture` names one of the pictures, and `width` is how wide it is in world units.
function Campfire:init(picture, width)
    local spec = Campfire.pictures[picture]
    local source, heart = spec.source, spec.heart
    self.texture = assets.texture(spec.path, {filter = 'linear'})
    self.unit = width / source[3]
    self.below = (source[4] - heart[2]) * self.unit
    self.back = {source = source, pivotX = heart[1] / source[3], pivotY = heart[2] / source[4]}
    self.front = {}

    local vertices, indices = {}, {}
    for _, outline in ipairs(spec.front) do
        local first = #vertices
        for _, point in ipairs(outline) do
            vertices[#vertices + 1] = {x = (point[1] - heart[1]) * self.unit, y = (point[2] - heart[2]) * self.unit, u = (source[1] + point[1]) / self.texture.width, v = (source[2] + point[2]) / self.texture.height}
        end
        for _, index in ipairs(m.triangulate(outline)) do
            indices[#indices + 1] = first + index
        end
    end
    self.mesh = graphics2d.newMesh(self.texture, vertices, indices)
    self.back.width, self.back.height = width, width * source[4] / source[3]
    self:place(0, 0)
end

-- Puts the picture with its lower edge on `ground` and returns where an emitter of flames of `size` units goes, so they stand in the wood.
function Campfire:stand(x, ground, size)
    self:place(x, ground - self.below)
    return x, self.y - size * Campfire.foot
end

-- Puts the wood under the flames of `size` units of an emitter at `x`, `y`, scaled and turned with it.
function Campfire:follow(x, y, size, scale, rotation)
    local reach = size * Campfire.foot * scale
    self:place(x - math.sin(rotation) * reach, y + math.cos(rotation) * reach, scale, rotation)
end

-- Puts the heart of the fire at `x`, `y`.
function Campfire:place(x, y, scale, rotation)
    self.x, self.y = x, y
    self.back.scaleX, self.back.scaleY, self.back.rotation = scale or 1, scale or 1, rotation or 0
    self.front.scaleX, self.front.scaleY, self.front.rotation = scale or 1, scale or 1, rotation or 0
end

-- Gives the fire flames of its own, for the scenes that show it as one of their props, with its lower edge on `ground`.
function Campfire:kindle(x, ground, seed)
    local size = self.back.width * 0.7
    local options = Town.flames(assets.load(Town.effects, 'spriteAtlas2d', {filter = 'linear'}), size, 24)
    options.layer, options.seed, options.maxParticles, options.shapeSize = 0, seed, 24, {size * 0.12, size * 0.03}
    options.colors = {'#00FFE7A8', '#FFFFD24A', '#F0FF8A1F', '#A0E8481F', '#00801010'}
    self.flames = particles2d.newEmitter(options)
    self.flames.position = {self:stand(x, ground, size)}
end

function Campfire:update(dt)
    self.flames:update(dt)
end

-- Draws the flames of the fire with its front logs over their feet, on `layer`, after the whole picture drew under them.
function Campfire:drawFire(layer)
    graphics2d.pushLayerOffset(layer)
    self.flames:draw()
    graphics2d.popLayerOffset()
    self:drawFront(layer)
end

-- Draws the whole picture behind the flames, on `layer`.
function Campfire:drawBack(layer)
    self.back.layer = layer
    graphics2d.draw(self.texture, self.x, self.y, self.back)
end

-- Draws the front logs and stones over the feet of the flames, after the flames drew, on their layer or above it.
function Campfire:drawFront(layer)
    self.front.layer = layer
    self.mesh:draw(self.x, self.y, self.front)
end

return Campfire
