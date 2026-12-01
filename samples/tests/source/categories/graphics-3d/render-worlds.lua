-- Render worlds: a ring of cubes turns in a render world drawn through a 3D camera into the play area, in opaque, masked and blended materials, moved every frame from one float buffer in one call. The camera skips the cubes behind it and those outside its layers, and the status shows what the frame drew.
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')

local RenderWorlds = haylen.class('RenderWorlds', Test)

local kCounts = {{id = '12', text = '12 cubes'}, {id = '48', text = '48 cubes'}, {id = '192', text = '192 cubes'}, {id = '768', text = '768 cubes'}}

-- The layers of the cubes: the opaque and masked ones on the first, the blended ones on the second.
local kSolidLayer = 1
local kGlassLayer = 2

-- The six faces of a cube of 1 meter, each with its normal axis and the two axes along it, whose corners run counter-clockwise seen from outside.
local kFaces = {
    {normal = {1, 0, 0}, u = {0, 0, -1}, v = {0, 1, 0}},
    {normal = {-1, 0, 0}, u = {0, 0, 1}, v = {0, 1, 0}},
    {normal = {0, 1, 0}, u = {1, 0, 0}, v = {0, 0, -1}},
    {normal = {0, -1, 0}, u = {1, 0, 0}, v = {0, 0, 1}},
    {normal = {0, 0, 1}, u = {1, 0, 0}, v = {0, 1, 0}},
    {normal = {0, 0, -1}, u = {-1, 0, 0}, v = {0, 1, 0}},
}

local kCode = [[
local world = graphics3d.newRenderWorld()
local cube = world:add({mesh = mesh, materials = {glass}, layers = 2})
world:setTransforms(cubes, buffer)  -- 16 floats per cube, in one call.
camera.layers = showGlass and 3 or 1
graphics3d.render(world, camera)
graphics2d.beginScreen({order = 1})]]

-- A cube of 24 vertices with a color for each face, whose corners take the alpha of `corners`, one value for each corner of a face.
function RenderWorlds.makeCube(colors, corners)
    local positions, faceColors, indices = {}, {}, {}
    for face, axes in ipairs(kFaces) do
        local n, u, v = axes.normal, axes.u, axes.v
        local base = #positions
        for corner, sign in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
            local su, sv = sign[1] * 0.5, sign[2] * 0.5
            positions[base + corner] = m.vec3(n[1] * 0.5 + u[1] * su + v[1] * sv, n[2] * 0.5 + u[2] * su + v[2] * sv, n[3] * 0.5 + u[3] * su + v[3] * sv)
            local color = colors[(face - 1) % #colors + 1]
            faceColors[base + corner] = {r = color[1], g = color[2], b = color[3], a = corners[corner]}
        end
        for _, index in ipairs({1, 2, 3, 1, 3, 4}) do
            indices[#indices + 1] = base + index
        end
    end
    return graphics3d.newMesh({positions = positions, colors = faceColors, indices = indices})
end

function RenderWorlds:enter()
    self.count = 48
    self.showGlass = true
    self.time = 0
    local shades = {{0.95, 0.62, 0.20}, {0.85, 0.45, 0.15}, {0.25, 0.55, 0.85}, {0.20, 0.40, 0.70}, {0.40, 0.75, 0.35}, {0.30, 0.60, 0.25}}
    self.solidCube = RenderWorlds.makeCube(shades, {1, 1, 1, 1})
    self.lattice = RenderWorlds.makeCube(shades, {1, 0, 1, 0})
    -- The cubes show the colors of their faces as they are, with no lights in their world.
    self.solid = graphics3d.newMaterial({model = 'unlit'})
    self.masked = graphics3d.newMaterial({model = 'unlit', alphaMode = 'mask', alphaCutoff = 0.5, doubleSided = true})
    self.glass = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.75, g = 0.9, b = 1, a = 0.45}, alphaMode = 'blend'})
    -- The camera stands in the middle of the ring, so the cubes behind it are outside its view.
    -- The cubes keep the exact colors of their faces and the stage its own, so the view clips its light without a curve of tone mapping.
    self.eye = graphics3d.newCamera({position = m.vec3(0, 2.5, 0), clearColor = Test.stageColor, layers = kSolidLayer | kGlassLayer, toneMapping = 'none'})
    self.eye:lookAt(m.vec3(0, 0, -7))
    self:build()
    self:frame({
        hint = 'The cubes behind the camera are skipped, the masked cubes draw only where their alpha reaches the cutoff and the glass cubes draw last, from the farthest to the nearest.',
        code = kCode,
        controls = {
            ui.formField{label = 'Cubes', ui.stepper{id = 'count', items = kCounts, selected = '48', onChange = function(event)
                self.count = tonumber(event.value)
                self:build()
            end}},
            ui.toggle{id = 'glass', text = 'Glass cubes', checked = true, onChange = function(event)
                self.showGlass = event.checked
                self.eye.layers = event.checked and (kSolidLayer | kGlassLayer) or kSolidLayer
            end},
        },
        focus = 'count',
    })
end

-- Places the cubes on a ring around the camera, a third of them in each material.
function RenderWorlds:build()
    self.world = graphics3d.newRenderWorld()
    self.cubes = {}
    self.buffer = collections.newFloatBuffer(16 * self.count)
    for index = 1, self.count do
        local kind = index % 3
        local options = {mesh = self.solidCube, materials = {self.solid}, layers = kSolidLayer}
        if kind == 1 then
            options = {mesh = self.lattice, materials = {self.masked}, layers = kSolidLayer}
        elseif kind == 2 then
            options = {mesh = self.solidCube, materials = {self.glass}, layers = kGlassLayer}
        end
        self.cubes[index] = self.world:add(options)
    end
    self:place()
end

-- Writes the matrix of each cube by columns into the buffer, a turn about the vertical axis and a place on the ring, and moves every cube in one call.
function RenderWorlds:place()
    local buffer, count, time = self.buffer, self.count, self.time
    local radius = 6 + count / 64
    for index = 1, count do
        local angle = index / count * math.pi * 2 + time * 0.2
        local spin = time + index
        local c, s = math.cos(spin), math.sin(spin)
        local base = (index - 1) * 16
        buffer[base + 1], buffer[base + 2], buffer[base + 3], buffer[base + 4] = c, 0, -s, 0
        buffer[base + 5], buffer[base + 6], buffer[base + 7], buffer[base + 8] = 0, 1, 0, 0
        buffer[base + 9], buffer[base + 10], buffer[base + 11], buffer[base + 12] = s, 0, c, 0
        buffer[base + 13], buffer[base + 14], buffer[base + 15], buffer[base + 16] = math.cos(angle) * radius, math.sin(spin * 0.5) * 0.5, math.sin(angle) * radius, 1
    end
    self.world:setTransforms(self.cubes, self.buffer)
end

function RenderWorlds:update(dt)
    RenderWorlds.super.update(self, dt)
    self.time = self.time + dt
    self:place()
    local rendering = debugging.stats().rendering
    self:status(string.format('Drawn %d, skipped %d, draw calls %d', rendering.instances3D or 0, rendering.culled3D or 0, rendering.drawCalls or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function RenderWorlds:render()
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

return RenderWorlds
