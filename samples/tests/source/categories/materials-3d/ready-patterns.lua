-- Ready patterns: a wall of bricks, a ball of marble, a block of wood, a checkered cube, a ball of lava and a teapot in the colors of its height, each a preset of `graphics3d.newMaterial` that needs no texture and lies in the space of its mesh, so it runs through the solid as if it was carved from it. A slider wets the solids, whose shared shader takes the rain over any pattern, and another one sizes the patterns. The code card shows both values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local ReadyStage = require('categories.materials-3d.ready-stage')

local ReadyPatterns = haylen.class('ReadyPatterns', ReadyStage)

-- The objects, the shelf first from left to right: the preset, the size of its pattern in meters, the middle of the object and half of its size.
ReadyPatterns.subjects = {
    {preset = 'brick', pattern = m.vec3(0.24, 0.08, 0.24), at = m.vec3(-1.3, 0.72, -0.65), half = m.vec3(0.42, 0.32, 0.14)},
    {preset = 'marble', pattern = m.vec3(0.4, 0.4, 0.4), at = m.vec3(0, 0.71, -0.65), half = m.vec3(0.31, 0.31, 0.31)},
    {preset = 'wood', pattern = m.vec3(0.04, 0.04, 0.04), at = m.vec3(1.3, 0.68, -0.65), half = m.vec3(0.3, 0.28, 0.24)},
    {preset = 'checker', pattern = m.vec3(0.13, 0.13, 0.13), at = m.vec3(-1.3, 0.26, 0.5), half = m.vec3(0.26, 0.26, 0.26)},
    {preset = 'lava', pattern = m.vec3(0.22, 0.22, 0.22), at = m.vec3(0, 0.3, 0.5), half = m.vec3(0.3, 0.3, 0.3)},
    {preset = 'colorMap', at = m.vec3(1.3, 0.24, 0.5), half = m.vec3(0.4, 0.24, 0.26)},
}

function ReadyPatterns:enter()
    self.solids = {}
    self.wetness = 0
    self.scale = 1
    self:stand()
    self:addSubjects()
    self:apply()
    self:frame({
        hint = 'Each pattern comes from a preset without a texture. Turn the view to see the rings of the wood run on from the top into the sides, and let it rain on the solids.',
        controls = {
            ui.formField{label = 'Rain', ui.slider{id = 'rain', min = 0, max = 1, step = 0.05, value = 0, showValue = true, onChange = function(event) self.wetness = event.value self:apply() end}},
            ui.formField{label = 'Size of the patterns', ui.slider{id = 'scale', min = 0.5, max = 2, step = 0.1, value = 1, showValue = true, onChange = function(event) self.scale = event.value self:apply() end}},
        },
    })
end

function ReadyPatterns:addSubjects()
    for _, subject in ipairs(ReadyPatterns.subjects) do
        local material = graphics3d.newMaterial({preset = subject.preset})
        if subject.preset == 'colorMap' then
            self:addTeapot(subject, material)
        else
            local half = subject.half
            local round = subject.preset == 'marble' or subject.preset == 'lava'
            local data = round and ReadyStage.ball(half.x) or ReadyStage.block(half * 2, 0.025)
            self:show(data, material, subject.at)
            self.solids[#self.solids + 1] = {material = material, pattern = subject.pattern}
        end
        self:nameObject(subject.preset, subject.at, subject.half)
    end
end

-- The map reads the height in the space of the mesh, from the foot of the teapot to the top of its lid.
function ReadyPatterns:addTeapot(subject, material)
    local data = graphics3d.primitives.teapot({size = subject.half.y * 2, segments = 24})
    local box = data.box
    material:set('color_map_source', 2)
    material:set('color_map_range', m.vec2(box.min.y, box.max.y))
    self:show(data, material, m.vec3(subject.at.x, -box.min.y, subject.at.z))
end

function ReadyPatterns:apply()
    for _, solid in ipairs(self.solids) do
        solid.material:set('wet_amount', self.wetness)
        solid.material:set('pattern_size', solid.pattern * self.scale)
    end
    local brick = ReadyPatterns.subjects[1].pattern * self.scale
    self:setCode(string.format([[
local wall = graphics3d.newMaterial({preset = 'brick'})
wall:set('pattern_size', m.vec3(%.3f, %.3f, %.3f))
wall:set('wet_amount', %.2f)
local heights = graphics3d.newMaterial({preset = 'colorMap', values = {color_map_source = 2, color_map_range = m.vec2(low, high)}})]], brick.x, brick.y, brick.z, self.wetness))
end

function ReadyPatterns:update(dt)
    ReadyPatterns.super.update(self, dt)
    self:status(string.format('Patterns at %.1f times their size, rain %.2f', self.scale, self.wetness))
end

return ReadyPatterns
