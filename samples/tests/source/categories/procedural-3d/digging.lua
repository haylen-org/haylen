-- Digging: a rock with a tunnel on the plinth, made of a distance field, which the person digs out, piles up or paints where a tap or the action button lands. The field is cut into regions with a mesh each, and an edit builds again only the regions that the box it returns touches. The person picks the radius and the blend of the edit and the method that turns the solid into triangles, and the code card shows the last edit with its values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Digging = haylen.class('Digging', Stage3D)

Digging.yaw = math.rad(-32)
Digging.pitch = math.rad(24)

-- The box of the rock that the camera frames.
Digging.bounds = m.box3d({-4.2, 0, -3.8}, {4.2, 3.8, 3.8})

-- The regions along each side and up, and the meters of one of them, which together hold the field.
Digging.sideRegions = 4
Digging.heightRegions = 2
Digging.regionSize = m.vec3(3, 2.7, 3)

Digging.tools = {{id = 'subtract', text = 'Dig'}, {id = 'add', text = 'Pile up'}, {id = 'paint', text = 'Paint'}}
Digging.methods = {{id = 'surfaceNets', text = 'Surface nets'}, {id = 'marchingCubes', text = 'Marching cubes'}}

-- The colors of the solid in linear light: the rock that an edit piles up, the grass on its top and the paint of the person.
Digging.stone = m.color('#FFB4A48F'):linear()
Digging.grass = m.color('#FF7BC74D'):linear()
Digging.paint = m.color('#FFFFC93C'):linear()

Digging.code = [[
local rock = procedural3d.newDistanceField({width = 61, height = 28, depth = 61, spacing = 0.2})
rock:apply({shape = 'sphere', radius = 3, relief = {seed = 4, frequency = 0.25}})
local changed = rock:apply({operation = 'subtract', shape = 'sphere', center = hit.point, radius = 0.6})
local mesh = procedural3d.surface(rock, {region = region})]]

function Digging:enter()
    self:look({bounds = Digging.bounds, yaw = Digging.yaw, pitch = Digging.pitch})
    self:ground()
    self.edit = {operation = 'subtract', shape = 'sphere', radius = 0.6, blend = 0.2}
    self.method = 'surfaceNets'
    self.surface = graphics3d.newMaterial({roughness = 0.85})
    self.pieces = {}
    self.edits = 0
    self.built = 0
    self.rock = Digging.newRock()
    self:build(self.rock.bounds)
    self:frame({
        hint = 'Dig cuts a ball out of the rock, Pile up adds one and Paint only colors the surface. The blend rounds the seam between the ball and the rock. Surface nets give even triangles with soft edges, and marching cubes keep every detail of the solid.',
        act = 'Change the rock under the pointer',
        controls = {
            ui.formField{label = 'Tool', ui.stepper{id = 'tool', items = Digging.tools, selected = self.edit.operation, onChange = function(event) self.edit.operation = event.selected end}},
            ui.formField{label = 'Radius in meters', ui.slider{id = 'radius', min = 0.3, max = 1.5, step = 0.1, value = self.edit.radius, showValue = true, onChange = function(event) self.edit.radius = event.value end}},
            ui.formField{label = 'Blend in meters', ui.slider{id = 'blend', min = 0, max = 0.8, step = 0.1, value = self.edit.blend, showValue = true, onChange = function(event) self.edit.blend = event.value end}},
            ui.formField{label = 'Method', ui.stepper{id = 'method', items = Digging.methods, selected = self.method, onChange = function(event) self:setMethod(event.selected) end}},
            ui.button{id = 'restart', text = 'New rock', onClick = function() self:restart() end},
        },
    })
end

-- The rock before anyone digs: a rough ball with a shoulder, a tunnel through it and grass on its top, cut to a box that ends inside the field, so its surface closes everywhere.
function Digging.newRock()
    return procedural3d.newDistanceField({width = 61, height = 28, depth = 61, spacing = 0.2, origin = {-6, -0.6, -6}, edits = {
        {shape = 'sphere', center = {0.4, 0.6, 0}, radius = 2.9, color = Digging.stone, relief = {seed = 4, frequency = 0.25, amplitude = 0.7, octaves = 3}},
        {shape = 'sphere', center = {-2.4, 0.2, 1.2}, radius = 1.4, blend = 0.8, color = Digging.stone},
        {operation = 'subtract', shape = 'capsule', center = {0.6, 1.3, 0}, rotation = m.fromAxisAngle(m.right(), math.rad(90)), radius = 0.8, height = 9, blend = 0.4},
        {operation = 'paint', shape = 'box', center = {0, 4, 0}, size = {12, 3.2, 12}, blend = 0.6, color = Digging.grass},
        {operation = 'intersect', shape = 'box', center = {0, 2.1, 0}, size = {11, 4.5, 11}},
    }})
end

-- Builds the meshes of the regions that the box touches.
function Digging:build(box)
    for layer = 0, Digging.sideRegions - 1 do
        for row = 0, Digging.heightRegions - 1 do
            for column = 0, Digging.sideRegions - 1 do
                local size = Digging.regionSize
                local low = self.rock.origin + m.vec3(column * size.x, row * size.y, layer * size.z)
                local region = m.box3d(low, low + size)
                if region:intersects(box) then
                    self:buildRegion(string.format('%d:%d:%d', column, row, layer), region)
                end
            end
        end
    end
end

-- Replaces the mesh of a region, which has none where the surface misses it.
function Digging:buildRegion(key, region)
    local world = self:renderWorld()
    local old = self.pieces[key]
    if old then
        world:remove(old)
    end
    local mesh = procedural3d.surface(self.rock, {method = self.method, region = region})
    self.pieces[key] = mesh and world:add({mesh = graphics3d.newMesh(mesh), materials = {self.surface}})
    self.built = self.built + 1
end

-- A tap or the action button edits the rock where the ray meets it.
function Digging:act(ray)
    local hit = self.rock:raycast(ray)
    if not hit then
        return
    end
    local edit = self.edit
    edit.center = hit.point
    edit.color = edit.operation == 'add' and Digging.stone or edit.operation == 'paint' and Digging.paint or nil
    local changed = self.rock:apply(edit)
    if changed then
        self:build(changed)
        self.edits = self.edits + 1
        self:showEdit(hit.point)
    end
end

function Digging:setMethod(method)
    self.method = method
    self:build(self.rock.bounds)
end

function Digging:restart()
    self.rock = Digging.newRock()
    self.edits = 0
    self:build(self.rock.bounds)
end

-- The card shows the call of the last edit with its values and the point it landed on.
function Digging:showEdit(point)
    local edit = self.edit
    self:setCode(table.concat({
        string.format("local changed = rock:apply({operation = '%s', shape = 'sphere',", edit.operation),
        string.format('    center = m.vec3(%.2f, %.2f, %.2f), radius = %.1f, blend = %.1f})', point.x, point.y, point.z, edit.radius, edit.blend),
        string.format("local mesh = procedural3d.surface(rock, {method = '%s', region = region})", self.method),
    }, '\n'))
end

function Digging:update(dt)
    Digging.super.update(self, dt)
    local triangles = 0
    for _, piece in pairs(self.pieces) do
        triangles = triangles + piece.mesh.indexCount // 3
    end
    self:status(string.format('Edits %d, triangles %d, meshes built %d', self.edits, triangles, self.built))
end

return Digging
