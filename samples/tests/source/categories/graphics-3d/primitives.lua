-- Primitives and mesh tools: a shelf of the solids that the generators make, from a box to a teapot, a turned vase and an extruded star, as they come, simplified to a quarter of their triangles or smoothed by subdivision, with the triangles of the shelf.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')

local Primitives = haylen.class('Primitives', Test)

local kModes = {{id = 'original', text = 'As generated'}, {id = 'simplified', text = 'Simplified to a quarter'}, {id = 'smoothed', text = 'Subdivided'}}

local kCode = [[
local primitives = graphics3d.primitives
local vase = primitives.lathe(outline, {segments = 48})
local star = primitives.extrude({points}, {depth = 0.2, bevelSize = 0.03, bevelThickness = 0.03})
local quarter = graphics3d.meshTools.simplify(vase, {ratio = 0.25})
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
    self.versions = {}
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.32, g = 0.3, b = 0.28, a = 1}, roughness = 0.9})
    self.world:add({mesh = graphics3d.newMesh(primitives.plane({size = m.vec2(8, 8)})), materials = {ground}})
    local colors = {{0.85, 0.45, 0.3}, {0.35, 0.6, 0.85}, {0.9, 0.75, 0.35}, {0.45, 0.75, 0.45}}
    self.items = {}
    for index = 1, #self.sources do
        local color = colors[(index - 1) % #colors + 1]
        local clay = graphics3d.newMaterial({baseColor = {r = color[1], g = color[2], b = color[3], a = 1}, roughness = 0.55})
        self.items[index] = self.world:add({mesh = graphics3d.newMesh(self.sources[index]), materials = {clay}})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.6, b = 0.7, a = 1}, groundColor = {r = 0.2, g = 0.18, b = 0.15, a = 1}, intensity = 1})
    self.world:addLight({type = 'directional', direction = m.vec3(-0.4, -1, -0.5), intensity = 3, castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.6, 3.1), clearColor = {r = 0.6, g = 0.7, b = 0.8, a = 1}})
    self.eye:lookAt(m.vec3(0, 0.25, 0))
    self.mode = 'original'
    self:frame({
        hint = 'Each solid comes from one call of the generators. Simplified, the round solids turn faceted with a quarter of their triangles while their outline stays, and subdivided, the low solids, such as the dodecahedron and the box, round off into smooth shapes with four times the triangles at each step.',
        code = kCode,
        controls = {ui.formField{label = 'Meshes', ui.stepper{id = 'mode', items = kModes, selected = 'original', onChange = function(event) self:choose(event.value) end}}},
        focus = 'mode',
    })
    self:choose('original')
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
    for index, instance in ipairs(self.items) do
        instance.mesh = self.versions[mode][index]
        triangles = triangles + instance.mesh.indexCount // 3
    end
    self.triangles = triangles
end

function Primitives:update(dt)
    Primitives.super.update(self, dt)
    self.time = self.time + dt
    local turn = m.fromAxisAngle(m.vec3(0, 1, 0), self.time * 0.5)
    for index, instance in ipairs(self.items) do
        local column = (index - 1) % 6
        local row = (index - 1) // 6
        instance.transform = m.compose({-1.5 + column * 0.6, 0.3, -0.35 + row * 0.75}, turn)
    end
    self:status(string.format('Triangles %d', self.triangles))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function Primitives:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return Primitives
