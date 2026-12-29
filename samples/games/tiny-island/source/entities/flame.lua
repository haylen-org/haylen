-- The fire of the camp: the ring of stones with its logs, the flames, embers and smoke that rise from it, and the flickering light they cast. The fire burns between its logs, so the picture of the prop draws behind the flames and its front logs and stones draw once more over their feet, as a mesh cut out of the same picture. This is the one place that defines the campfire effect, and the island behind the menus and the run both draw their fire with it.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')

local art = require('systems.art')
local config = require('config')

local flame = {}
flame.__index = flame

-- The warm color of the firelight at full strength.
flame.glow = m.color('#FFFFB870')

-- Each layer of the effect rises from its own height above the logs, with its place in the order of the prop. The flames draw behind the front logs, whose place is 2.
local layers = {
    {effect = 'effects/campfire-smoke.particles2d', lift = 70, order = 3},
    {effect = 'effects/campfire-flames.particles2d', lift = 47, order = 1},
    {effect = 'effects/campfire-embers.particles2d', lift = 56, order = 4},
}
local frontOrder = 2

-- The outlines of the logs and the stones in front of the fire, in pixels of the picture of the prop.
local front = {
    {{41, 25}, {41, 14}, {50, 5}, {58, 2}, {67, 6}, {90, 28}, {108, 39}, {117, 45}, {119, 52}, {116, 60}, {106, 66}, {100, 70}, {90, 61}, {72, 47}, {60, 36}, {48, 29}},
    {{31, 47}, {34, 39}, {42, 34}, {60, 34}, {73, 47}, {62, 50}, {50, 56}, {48, 63}, {38, 58}},
    {{19, 84}, {22, 75}, {30, 66}, {38, 64}, {50, 69}, {58, 75}, {62, 81}, {70, 76}, {85, 74}, {100, 75}, {107, 78}, {110, 72}, {118, 64}, {128, 61}, {137, 66}, {143, 80}, {138, 90}, {125, 98}, {113, 98}, {105, 104}, {90, 107}, {75, 105}, {62, 98}, {55, 102}, {42, 101}, {28, 95}},
}

function flame.new(x, y)
    local self = setmetatable({x = x, y = y, time = 0, emitters = {}}, flame)
    self.atlas = art.props()
    self.source = self.atlas:source('campfire')
    self.front = flame.cut(self.atlas.texture, self.source)
    for index, spec in ipairs(layers) do
        local emitter = particles2d.newEmitter(assets.load(spec.effect, nil, art.options), {depth = y + spec.order})
        emitter.x = x
        emitter.y = y - spec.lift
        self.emitters[index] = emitter
    end
    return self
end

-- Returns the front logs and stones of the picture as a mesh around the point of the ground that the picture stands on.
function flame.cut(texture, source)
    local vertices, indices = {}, {}
    for _, outline in ipairs(front) do
        local first = #vertices
        for _, point in ipairs(outline) do
            vertices[#vertices + 1] = {x = point[1] - source.width / 2, y = point[2] - source.height, u = (source.x + point[1]) / texture.width, v = (source.y + point[2]) / texture.height}
        end
        for _, index in ipairs(m.triangulate(outline)) do
            indices[#indices + 1] = first + index
        end
    end
    return graphics2d.newMesh(texture, vertices, indices)
end

-- Stops sending particles while `burning` is false, so the last ones fade out when the fire dies.
function flame:update(dt, burning)
    self.time = self.time + dt
    for _, emitter in ipairs(self.emitters) do
        emitter.emitting = burning
        emitter:update(dt)
    end
end

function flame:draw()
    graphics2d.draw(self.atlas.texture, self.x, self.y + 26, {source = self.source, pivotX = 0.5, pivotY = 1, layer = config.layer.entities, depth = self.y})
    for _, emitter in ipairs(self.emitters) do
        emitter:draw()
    end
    self.front:draw(self.x, self.y + 26, {layer = config.layer.entities, depth = self.y + frontOrder})
end

-- Lights the island around the fire out to `radius` in `color`, wavering like the flames.
function flame:light(radius, color)
    local intensity = lighting2d.flicker(self.time, {speed = 7, amount = 0.12})
    graphics2d.drawLight({x = self.x, y = self.y - 24, radius = radius, color = color, intensity = intensity})
end

return flame
