-- Sculpting: a square of hills on the plinth that the person shapes with the brushes of a terrain, raising, lowering, smoothing or flattening the ground where a tap or the action button lands, with the radius, the strength and the falloff of the brush, and undoes and redoes every stroke, while only the chunks that a stroke touched build their meshes again. The code card shows the last stroke with its values.
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local TerrainChunks = require('categories.terrain-3d.chunks')
local diorama = require('categories.terrain-3d.diorama')

local Sculpting = haylen.class('Sculpting', Stage3D)

Sculpting.yaw = math.rad(-30)
Sculpting.pitch = math.rad(38)

Sculpting.brushes = {{id = 'raise', text = 'Raise'}, {id = 'lower', text = 'Lower'}, {id = 'smooth', text = 'Smooth'}, {id = 'flatten', text = 'Flatten'}}

Sculpting.code = [[
local hills = terrain3d.newTerrain({resolution = 65, size = 12, height = 8, chunkCells = 16})
local edit = hills:applyBrush({kind = 'raise', center = point, radius = 1.5,
    strength = 0.4, falloff = 0.5, undo = true})
hills:undo(edit)]]

function Sculpting:enter()
    self:look({bounds = diorama.bounds, yaw = Sculpting.yaw, pitch = Sculpting.pitch})
    self:ground()
    local world = self:renderWorld()
    local grass = diorama.material()
    self.hills = diorama.newTerrain()
    self.chunks = TerrainChunks({world = world, source = self.hills, lodDistance = diorama.lodDistance, materials = function() return {grass} end})
    self.brush = {kind = 'raise', radius = 1.5, strength = 0.4, falloff = 0.5}
    self.strokes = {}
    self.redos = {}
    self.ring = world:add({mesh = diorama.ring(), materials = {self:material('accent', {emissive = 6})}, castsShadows = false, visible = false})
    self:frame({
        hint = 'Raise piles the ground up under the brush, Lower digs it out, Smooth rounds off what the brush covers and Flatten pulls it toward the height where the brush lands. A falloff of 0 cuts a hard step, and a falloff of 1 fades the whole stroke into the ground around it. Undo and Redo bring the samples back as they were.',
        act = 'Sculpt the ground under the brush',
        controls = {
            ui.formField{label = 'Brush', ui.stepper{id = 'brush', items = Sculpting.brushes, selected = 'raise', onChange = function(event) self.brush.kind = event.selected end}},
            ui.formField{label = 'Radius in meters', ui.slider{id = 'radius', min = 0.5, max = 4, step = 0.1, value = 1.5, showValue = true, onChange = function(event) self.brush.radius = event.value end}},
            ui.formField{label = 'Strength', ui.slider{id = 'strength', min = 0.05, max = 1, step = 0.05, value = 0.4, showValue = true, onChange = function(event) self.brush.strength = event.value end}},
            ui.formField{label = 'Falloff', ui.slider{id = 'falloff', min = 0, max = 1, step = 0.05, value = 0.5, showValue = true, onChange = function(event) self.brush.falloff = event.value end}},
            ui.button{id = 'undo', text = 'Undo', onClick = function() self:undoStroke() end},
            ui.button{id = 'redo', text = 'Redo', onClick = function() self:redoStroke() end},
        },
    })
end

-- A tap or the action button sculpts where the ray meets the ground, and a new stroke drops the strokes that wait to be redone.
function Sculpting:act(ray)
    local point = diorama.hit(self.hills, ray)
    if not point then
        return
    end
    local brush = self.brush
    local edit = self.hills:applyBrush({kind = brush.kind, center = point, radius = brush.radius, strength = brush.strength, falloff = brush.falloff, target = point.y, undo = true})
    self.strokes[#self.strokes + 1] = edit
    self.redos = {}

    self.ring.transform = m.compose(m.vec3(point.x, point.y + 0.04, point.z), nil, {brush.radius, 1, brush.radius})
    self.ring.visible = true
    self:showStroke(point)
end

-- Writes back what the last stroke changed, and keeps the edit that redoes it.
function Sculpting:undoStroke()
    local edit = table.remove(self.strokes)
    if edit then
        self.redos[#self.redos + 1] = self.hills:undo(edit)
    end
end

-- Applies again the last stroke that was undone.
function Sculpting:redoStroke()
    local edit = table.remove(self.redos)
    if edit then
        self.strokes[#self.strokes + 1] = self.hills:undo(edit)
    end
end

-- The card shows the call of the last stroke with the values of the brush and the point it landed on.
function Sculpting:showStroke(point)
    local brush = self.brush
    local lines = {
        string.format("local edit = hills:applyBrush({kind = '%s', center = m.vec3(%.2f, %.2f, %.2f),", brush.kind, point.x, point.y, point.z),
        string.format('    radius = %.1f, strength = %.2f, falloff = %.2f, target = %.2f, undo = true})', brush.radius, brush.strength, brush.falloff, point.y),
        'hills:undo(edit)',
    }
    self:setCode(table.concat(lines, '\n'))
end

function Sculpting:update(dt)
    Sculpting.super.update(self, dt)
    self.chunks:update(self:eye().position)
    self:status(string.format('Strokes %d, undone %d, chunks %d, meshes built %d, revision %d', #self.strokes, #self.redos, self.chunks.count, self.chunks.built, self.hills.revision))
end

return Sculpting
