-- Primitives and mesh tools: a shelf of the solids that the generators make on the plinth of the stage, from a box to a teapot, a turned vase and an extruded star, each resting on the plinth and turning, as they come, simplified to a quarter of their triangles or smoothed by subdivision, with the triangles of the shelf.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Primitives = haylen.class('Primitives', Stage3D)

Primitives.modes = {{id = 'original', text = 'As generated'}, {id = 'simplified', text = 'Simplified to a quarter'}, {id = 'smoothed', text = 'Subdivided'}}

-- The colors of the palette that the solids take in turn, the room between two solids of a row and between the rows, in meters, and how many solids a row holds.
Primitives.colors = {'body', 'accent', 'good', 'bad', 'soft', 'wood'}
Primitives.spacing = 0.68
Primitives.rowSpacing = 0.75
Primitives.perRow = 4

-- The box of the shelf that the camera frames.
Primitives.bounds = m.box3d({-1.25, 0, -1.15}, {1.25, 0.72, 1.15})

Primitives.yaw = math.rad(-18)
Primitives.pitch = math.rad(26)

Primitives.code = [[
local primitives = graphics3d.primitives
local vase = primitives.lathe(outline, {segments = 48})
local star = primitives.extrude({points}, {depth = 0.12, bevelSize = 0.03, bevelThickness = 0.03})
local quarter = graphics3d.meshTools.simplify(vase, {ratio = 0.25, maxError = 0.05})
world:add({mesh = graphics3d.newMesh(quarter), materials = {clay}})]]

-- The outline of a vase on the plane of the axis, from its foot to its lip.
function Primitives.vaseOutline()
    local outline = {}
    for step = 0, 16 do
        local t = step / 16
        outline[#outline + 1] = m.vec2(0.12 + 0.1 * math.sin(t * math.pi * 1.6 + 0.4), t * 0.7)
    end
    return outline
end

-- The outline of a star of five points around the origin.
function Primitives.starOutline()
    local points = {}
    for corner = 0, 9 do
        local radius = corner % 2 == 0 and 0.3 or 0.13
        local angle = math.pi / 2 + corner * math.pi / 5
        points[#points + 1] = m.vec2(math.cos(angle) * radius, math.sin(angle) * radius)
    end
    return points
end

function Primitives:enter()
    self.time = 0
    local primitives = graphics3d.primitives
    self.sources = {
        primitives.box({size = m.vec3(0.4, 0.4, 0.4)}),
        primitives.roundedBox({size = m.vec3(0.4, 0.4, 0.4), radius = 0.08}),
        primitives.sphere({radius = 0.24}),
        primitives.icosphere({radius = 0.24, subdivisions = 1}),
        primitives.capsule({radius = 0.15, height = 0.55}),
        primitives.cylinder({topRadius = 0, bottomRadius = 0.24, height = 0.5}),
        primitives.torus({radius = 0.2, tube = 0.07}),
        primitives.torusKnot({radius = 0.18, tube = 0.05}),
        primitives.dodecahedron({radius = 0.26}),
        primitives.teapot({size = 0.4}),
        primitives.lathe(Primitives.vaseOutline(), {segments = 48, capped = true}),
        primitives.extrude({Primitives.starOutline()}, {depth = 0.12, bevelSize = 0.03, bevelThickness = 0.03}),
    }
    self:look({bounds = Primitives.bounds})
    self:ground()
    local world = self:renderWorld()
    self.versions = {}
    self.items = {}
    for index, source in ipairs(self.sources) do
        local color = Primitives.colors[(index - 1) % #Primitives.colors + 1]
        local column = (index - 1) % Primitives.perRow
        local row = (index - 1) // Primitives.perRow
        local box = source.box
        -- Each solid turns around the middle of its footprint and rests on the plinth with its lowest point.
        local middle = (box.min + box.max) * 0.5
        local spot = m.vec3((column - (Primitives.perRow - 1) / 2) * Primitives.spacing, -box.min.y, (row - 1) * Primitives.rowSpacing)
        local instance = world:add({mesh = graphics3d.newMesh(source), materials = {self:material(color)}})
        self.items[index] = {instance = instance, spot = spot, middle = m.vec3(middle.x, 0, middle.z)}
    end
    self.mode = 'original'
    self:choose('original')
    self:frame({
        hint = 'Each solid comes from one call of the generators. Simplified, the round solids turn faceted with a quarter of their triangles while their outline stays, and subdivided, the low solids, such as the dodecahedron and the box, round off into smooth shapes with four times the triangles.',
        controls = {ui.formField{label = 'Meshes', ui.stepper{id = 'mode', items = Primitives.modes, selected = 'original', wrap = true, onChange = function(event) self:choose(event.selected) end}}},
    })
end

-- Makes the meshes of the mode once and keeps them, so going back to a mode changes only which mesh each instance draws.
function Primitives:choose(mode)
    self.mode = mode
    local tools = graphics3d.meshTools
    if not self.versions[mode] then
        local meshes = {}
        for index, source in ipairs(self.sources) do
            local data = source
            if mode == 'simplified' then
                data = tools.simplify(source, {ratio = 0.25, maxError = 0.05})
            elseif mode == 'smoothed' then
                data = tools.subdivide(tools.weld(source, {attributeTolerance = 10}), {scheme = 'loop', iterations = 1})
            end
            meshes[index] = graphics3d.newMesh(data)
        end
        self.versions[mode] = meshes
    end
    local triangles = 0
    for index, item in ipairs(self.items) do
        item.instance.mesh = self.versions[mode][index]
        triangles = triangles + item.instance.mesh.indexCount // 3
    end
    self.triangles = triangles
end

function Primitives:update(dt)
    Primitives.super.update(self, dt)
    self.time = self.time + dt
    local turn = m.fromAxisAngle(m.up(), self.time * 0.5)
    for _, item in ipairs(self.items) do
        item.instance.transform = m.compose(item.spot) * m.compose(m.vec3(0, 0, 0), turn) * m.compose(-item.middle)
    end
    self:status(string.format('Triangles %d', self.triangles))
end

return Primitives
