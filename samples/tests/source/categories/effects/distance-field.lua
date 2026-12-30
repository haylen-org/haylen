-- Distance field: `graphics2d.newDistanceField` measures three turning crates, a pillar and an orb at the cursor over and over on the workers, `graphics2d.drawDistanceField` draws their soft shadows from a lamp that circles them, their glow, outline and fill, and drops of water that `emitter:setCollisionField` gives the same field bounce off every shape. The field covers what the play area shows, whatever the shape of the window, so no shadow ends before the edge of the view.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local ParticleTest = require('categories.particles-2d.particle-test')

local DistanceField = haylen.class('DistanceField', ParticleTest)

DistanceField.code = [[
local field = graphics2d.newDistanceField({area = {%d, %d, %d, %d}, columns = %d, rows = %d})
field:buildAsync({occluders = crates, circles = {{center = {x, y}, radius = 90}}, boxes = {pillar}}):await()
graphics2d.drawDistanceField(field, {light = lamp, softness = 0.125, glowRadius = 40, outlineWidth = 4})
drops:setCollisionField(field)  -- Water bounces off the same shapes.]]

-- The side of a cell of the field in world units, which grows for a view so long that it would need more cells than `most` along a side, and how many cells the field goes on past each edge of the view.
DistanceField.cell = 4
DistanceField.most = 2000
DistanceField.border = 4

DistanceField.pillar = {-60, 60, 120, 340}
DistanceField.crates = {{-560, -60, 90}, {520, 20, 110}, {-300, 250, 70}}

function DistanceField:init(entry)
    DistanceField.super.init(self, entry)
    self.crates = {}
    for index, crate in ipairs(DistanceField.crates) do
        local half = crate[3]
        self.crates[index] = lighting2d.newOccluder({points = {-half, -half, half, -half, half, half, -half, half}, x = crate[1], y = crate[2]})
    end
    self.orbs = {{center = {0, 0}, radius = 90}}
    self.boxes = {DistanceField.pillar}
    self.shapes = {occluders = self.crates, circles = self.orbs, boxes = self.boxes}
    self.style = {light = {0, 0}, softness = 0.125, fill = '#FF3B4566', outlineColor = '#FFFFE6A8', outlineWidth = 4, glowColor = '#C06AA8FF', glowRadius = 40, shadowColor = '#B0101420', layer = 1}
    self.shadows = true
    self.paused = false
    self.time = 0
    self.drops = particles2d.newEmitter(ParticleTest.look('droplet', {rate = 90, lifetime = {4, 5}, speed = {80, 140}, direction = 1.5708, spread = 0.5, gravity = {0, 900}, startSize = 18, endSize = 18, colors = {'#FFA8D8FF', '#FF6AB4F0', '#006AB4F0'}, colorTimes = {0, 0.8, 1}, shape = 'rectangle', shapeSize = {1500, 4}, collision = {type = 'field', bounce = 0.45, friction = 0.1, sizeScale = 0.6}, maxParticles = 600, layer = 3, seed = 225}))
    self.drops.y = -560
    self:cover(ParticleTest.view[1], ParticleTest.view[2])
end

-- Makes the field over a view of a width and a height in world units around the origin, with a border past its edges, for the drops and for the card.
function DistanceField:cover(width, height)
    local cell = math.max(DistanceField.cell, math.ceil(math.max(width, height) / DistanceField.most))
    local columns = math.ceil(width / cell / 2 + DistanceField.border) * 2
    local rows = math.ceil(height / cell / 2 + DistanceField.border) * 2
    local area = {-columns * cell // 2, -rows * cell // 2, columns * cell, rows * cell}
    self.field = graphics2d.newDistanceField({area = area, columns = columns, rows = rows})
    self.field:build(self.shapes)
    self.drops:setCollisionField(self.field)
    self.source = string.format(DistanceField.code, area[1], area[2], area[3], area[4], columns, rows)
end

-- The play area shows more of the world on a wide or a tall window, so the field takes its new shape.
function DistanceField:resize(area)
    DistanceField.super.resize(self, area)
    local zoom = math.min(area.width / ParticleTest.view[1], area.height / ParticleTest.view[2])
    self:cover(area.width / zoom, area.height / zoom)
    self:setCode(self.source)
end

function DistanceField:enter()
    self:frame{
        hint = 'The orb follows the cursor and pushes the water aside. A click, a tap, Enter, Space or the south button stops the crates turning or starts them again.',
        code = self.source,
        cursor = true,
        controls = {
            ui.toggle{id = 'shadows', text = 'Shadows from the lamp', checked = self.shadows, onChange = function(event) self.shadows = event.checked end},
            ui.formField{label = 'Shadow softness', ui.slider{id = 'softness', min = 0.03, max = 1, value = self.style.softness, showValue = true, decimals = 2, onChange = function(event) self.style.softness = event.value end}},
            ui.formField{label = 'Glow radius', ui.slider{id = 'glow', min = 0, max = 120, value = self.style.glowRadius, showValue = true, decimals = 0, onChange = function(event) self.style.glowRadius = event.value end}},
            ui.formField{label = 'Outline width', ui.slider{id = 'outline', min = 0, max = 16, value = self.style.outlineWidth, showValue = true, decimals = 0, onChange = function(event) self.style.outlineWidth = event.value end}},
        },
    }
end

-- Measures the shapes where they are now on the workers, one build after the other, so a field of many cells never holds a frame up.
function DistanceField:measure()
    if self.measuring then
        return
    end

    self.measuring = true
    haylen.spawn(function()
        self.field:buildAsync(self.shapes, {owner = self}):await()
        self.measuring = false
    end, {owner = self})
end

function DistanceField:update(dt)
    DistanceField.super.update(self, dt)
    if self.stage and self:pressed() then
        self.paused = not self.paused
    end
    if not self.paused then
        self.time = self.time + dt
        for index, crate in ipairs(self.crates) do
            crate.rotation = self.time * (0.4 + index * 0.15) * (index % 2 == 0 and -1 or 1)
        end
    end

    local orb = self.orbs[1].center
    orb[1], orb[2] = self.cursorX, self.cursorY
    self.style.light[1], self.style.light[2] = math.cos(self.time * 0.6) * 760, -380 + math.sin(self.time * 0.6) * 120
    self:measure()
    self.drops:update(dt)
    self:report('The field measures 5 shapes in %d by %d cells over and over on the workers, and %d drops of water bounce off them.', self.field.columns, self.field.rows, self.drops.count)
end

function DistanceField:draw(area)
    ParticleTest.backdrop({0.07, 0.08, 0.14}, {0.16, 0.13, 0.22})
    local light = self.style.light
    if not self.shadows then
        self.style.light = nil
    end
    graphics2d.drawDistanceField(self.field, self.style)
    self.style.light = light
    graphics2d.drawCircle(light[1], light[2], 26, '#FFFFE08A', {layer = 2})
    self.drops:draw()
end

return DistanceField
