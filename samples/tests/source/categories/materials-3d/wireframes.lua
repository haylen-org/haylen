-- Wireframes: a knot, a gift box and a globe whose materials draw smooth lines along the edges of their triangles, as wide in points of the screen from near and from afar. The knot shows its lines over its surface, the box shows how each flat face is two triangles, whose diagonals leave with the angle of the edges, and the globe draws its lines alone, so the core inside it shows between them. The person picks the width of the lines, whether the flat edges draw and whether the knot keeps its surface. The code card shows the mesh and the material with their values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Wireframes = haylen.class('Wireframes', Stage3D)

Wireframes.yaw = math.rad(-14)
Wireframes.pitch = math.rad(16)
Wireframes.bounds = m.box3d({-1.3, 0, -0.45}, {1.3, 1.15, 0.45})

Wireframes.widths = {{id = '1', text = '1 point'}, {id = '2', text = '2 points'}, {id = '4', text = '4 points'}}
Wireframes.edges = {{id = 'all', text = 'Every edge'}, {id = 'corners', text = 'Corners alone'}}
Wireframes.surfaces = {{id = 'over', text = 'Over it'}, {id = 'alone', text = 'Alone'}}

-- The angle in radians between two faces below which their edge draws no line, for each choice of the edges.
Wireframes.angles = {all = 0, corners = 0.1}
Wireframes.ink = '#FF231B33'
Wireframes.glow = '#FF59E6FF'

function Wireframes:enter()
    self.width = 2
    self.edge = 'all'
    self.surface = 'over'
    self:look({bounds = Wireframes.bounds, yaw = Wireframes.yaw, pitch = Wireframes.pitch})
    self:ground()

    local primitives = graphics3d.primitives
    local world = self:renderWorld()
    self.knotSkin = graphics3d.newMaterial({baseColor = '#FFF2A65A', roughness = 0.5, wireframeWidth = self.width, wireframeColor = Wireframes.ink})
    self.boxSkin = graphics3d.newMaterial({baseColor = '#FF58B8C9', roughness = 0.6, wireframeWidth = self.width, wireframeColor = Wireframes.ink})
    self.globeSkin = graphics3d.newMaterial({wireframeWidth = self.width, wireframeColor = Wireframes.glow, wireframeOnly = true})
    self.boxes = {}
    for name, angle in pairs(Wireframes.angles) do
        self.boxes[name] = Wireframes.lined(primitives.box({size = m.vec3(0.6, 0.6, 0.6)}), angle)
    end

    local knot = primitives.torusKnot({radius = 0.27, tube = 0.09, tubularSegments = 72, radialSegments = 10})
    self.knot = world:add({mesh = Wireframes.lined(knot, 0), materials = {self.knotSkin}, transform = m.compose({-0.88, 0.5, 0})})
    self.box = world:add({mesh = self.boxes[self.edge], materials = {self.boxSkin}, transform = m.compose({0, 0.3, 0}, m.fromAxisAngle(m.up(), 0.5))})
    self.globe = world:add({mesh = Wireframes.lined(primitives.icosphere({radius = 0.42, subdivisions = 3}), 0), materials = {self.globeSkin}, transform = m.compose({0.86, 0.5, 0})})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.16, widthSegments = 32, heightSegments = 16})), materials = {self:material('accent')}, transform = m.compose({0.86, 0.5, 0})})

    self:label({text = 'Lines over a surface', at = m.vec3(-0.88, 0.95, 0), around = Wireframes.bounds})
    self:label({text = 'Two triangles a face', at = m.vec3(0, 0.6, 0.2), around = Wireframes.bounds})
    self:label({text = 'Lines alone', at = m.vec3(0.86, 0.92, 0), around = Wireframes.bounds})
    self:showMaterial()
    self:frame({
        hint = 'The mesh keeps the place of every vertex in its triangles, so the lines need no geometry of their own and keep their width as the camera moves.',
        controls = {
            ui.formField{label = 'Width', ui.stepper{id = 'width', items = Wireframes.widths, selected = '2', loop = true, onChange = function(event) self:change('width', tonumber(event.selected)) end}},
            ui.formField{label = 'Box', ui.stepper{id = 'edge', items = Wireframes.edges, selected = 'all', loop = true, onChange = function(event) self:change('edge', event.selected) end}},
            ui.formField{label = 'Knot', ui.stepper{id = 'surface', items = Wireframes.surfaces, selected = 'over', loop = true, onChange = function(event) self:change('surface', event.selected) end}},
        },
    })
end

-- A mesh whose triangles know their edges.
function Wireframes.lined(data, angle)
    return graphics3d.newMesh((graphics3d.meshTools.addBarycentrics(data, {edgeAngle = angle})))
end

function Wireframes:change(key, value)
    self[key] = value
    for _, material in ipairs({self.knotSkin, self.boxSkin, self.globeSkin}) do
        material.wireframeWidth = self.width
    end
    self.knotSkin.wireframeOnly = self.surface == 'alone'
    self.box.mesh = self.boxes[self.edge]
    self:showMaterial()
end

-- The card shows the mesh of the box and the material of the knot with their values.
function Wireframes:showMaterial()
    self:setCode(string.format([[
local lined = graphics3d.meshTools.addBarycentrics(box, {edgeAngle = %g})
local knot = graphics3d.newMaterial({baseColor = '#FFF2A65A', wireframeWidth = %d,
    wireframeColor = '%s', wireframeOnly = %s})]], Wireframes.angles[self.edge], self.width, Wireframes.ink, tostring(self.surface == 'alone')))
end

function Wireframes:update(dt)
    Wireframes.super.update(self, dt)
    self:status(string.format('Lines of %d %s, %s of the box', self.width, self.width == 1 and 'point' or 'points', self.edge == 'all' and 'every edge' or 'the corners'))
end

return Wireframes
