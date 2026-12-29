-- Render worlds: rings of cubes turn on a floor in opaque, masked and glass materials, every cube moved each frame from one float buffer in one call. The person drags the rings across the floor and out of the view, sets how many cubes there are and how fast they turn, hides the layer of the glass cubes from the camera, and taps a cube to give it the next material. The status shows the cubes that the camera drew and those it skipped.
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local shapes = require('categories.graphics-3d.shapes')

local RenderWorlds = haylen.class('RenderWorlds', Stage3D)

RenderWorlds.counts = {{id = '12', text = '12 cubes'}, {id = '48', text = '48 cubes'}, {id = '192', text = '192 cubes'}, {id = '768', text = '768 cubes'}}

-- The kinds of cube in the order a tap steps through them, and the layers they lie on: the opaque and masked cubes on the first, the glass cubes on the second.
RenderWorlds.kinds = {'opaque', 'masked', 'glass'}
RenderWorlds.solidLayer = 1
RenderWorlds.glassLayer = 2

-- The side of a cube, the radius of the innermost ring, the room between two rings and between two cubes of a ring, and the height the cubes float at, in meters.
RenderWorlds.cubeSize = 0.8
RenderWorlds.innerRadius = 4
RenderWorlds.ringGap = 1.5
RenderWorlds.cubeGap = 1.3
RenderWorlds.height = 0.6

-- The least side of the plinth, which leaves room to drag the rings, in meters.
RenderWorlds.leastPlinth = 18

RenderWorlds.code = [[
local cubes = world:newInstanceList()  -- Opaque 16, masked 16 and glass 16.
cubes[2] = world:add({mesh = cube, materials = {glass}, layers = 2})
world:setTransforms(cubes, buffer)  -- 48 cubes, 16 floats each.
camera.layers = 3
graphics3d.render(world, camera)]]

-- A cube of 24 vertices with the normal and a color for each face, whose corners take the alpha of `corners`, one value for each corner of a face.
function RenderWorlds.makeCube(colors, corners)
    local positions, normals, faceColors, indices = {}, {}, {}, {}
    for face, axes in ipairs(shapes.faces) do
        local n, u, v = axes.normal, axes.u, axes.v
        local base = #positions
        for corner, sign in ipairs({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) do
            local su, sv = sign[1] * 0.5, sign[2] * 0.5
            positions[base + corner] = m.vec3(n[1] * 0.5 + u[1] * su + v[1] * sv, n[2] * 0.5 + u[2] * su + v[2] * sv, n[3] * 0.5 + u[3] * su + v[3] * sv)
            normals[base + corner] = m.vec3(n[1], n[2], n[3])
            local color = colors[(face - 1) % #colors + 1]
            faceColors[base + corner] = {r = color[1], g = color[2], b = color[3], a = corners[corner]}
        end
        for _, index in ipairs({1, 2, 3, 1, 3, 4}) do
            indices[#indices + 1] = base + index
        end
    end
    return graphics3d.newMesh({positions = positions, normals = normals, colors = faceColors, indices = indices})
end

function RenderWorlds:enter()
    self.count = 48
    self.spin = 1
    self.turn = 0
    self.showGlass = true
    self.center = m.vec3(0, RenderWorlds.height, 0)
    local world = self:renderWorld()
    local shades = {{0.95, 0.62, 0.20}, {0.85, 0.45, 0.15}, {0.25, 0.55, 0.85}, {0.20, 0.40, 0.70}, {0.40, 0.75, 0.35}, {0.30, 0.60, 0.25}}
    self.meshes = {opaque = RenderWorlds.makeCube(shades, {1, 1, 1, 1}), masked = RenderWorlds.makeCube(shades, {1, 0, 1, 0}), glass = RenderWorlds.makeCube({{1, 1, 1}}, {1, 1, 1, 1})}
    self.materials = {
        opaque = graphics3d.newMaterial({roughness = 0.5}),
        masked = graphics3d.newMaterial({roughness = 0.5, alphaMode = 'mask', alphaCutoff = 0.5, doubleSided = true}),
        glass = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.9, b = 1, a = 0.45}, alphaMode = 'blend', roughness = 0.1}),
    }
    self.cubeWorld = world
    self:eye().layers = RenderWorlds.solidLayer | RenderWorlds.glassLayer
    self:build()

    self:addHandle({id = 'rings', text = 'Rings', box = m.box3d({-8, RenderWorlds.height, -8}, {8, RenderWorlds.height, 8}), get = function() return self.center end, set = function(point) self.center = point end})
    self:frame({
        hint = 'The masked cubes draw only where their alpha reaches the cutoff, the glass cubes draw after the solid ones from the farthest to the nearest, and the camera skips every cube outside its view or its layers. Drag the rings out of the view or move closer to skip more.',
        act = 'Give a cube the next material',
        controls = {
            ui.formField{label = 'Cubes', ui.stepper{id = 'count', items = RenderWorlds.counts, selected = '48', onChange = function(event)
                self.count = tonumber(event.selected)
                self:build()
            end}},
            ui.formField{label = 'Turn speed', ui.slider{id = 'spin', min = 0, max = 3, value = 1, showValue = true, onChange = function(event) self.spin = event.value end}},
            ui.toggle{id = 'glass', text = 'Camera sees the glass layer', checked = true, onChange = function(event)
                self.showGlass = event.checked
                self:eye().layers = event.checked and (RenderWorlds.solidLayer | RenderWorlds.glassLayer) or RenderWorlds.solidLayer
            end},
        },
    })
end

-- Lays the cubes out on rings around the center, as many on each ring as its length holds, a third of them in each material, on a plinth that reaches past them, and frames the rings.
function RenderWorlds:build()
    local world = self.cubeWorld
    for _, cube in ipairs(self.cubes or {}) do
        world:remove(cube)
    end
    self.picked = nil
    self.cubes, self.kinds, self.radii, self.phases = world:newInstanceList(), {}, {}, {}
    local radius, ring, placed = RenderWorlds.innerRadius, 0, 0
    while placed < self.count do
        local holds = math.min(math.floor(2 * math.pi * radius / RenderWorlds.cubeGap), self.count - placed)
        for slot = 1, holds do
            local index = placed + slot
            self.radii[index] = radius
            -- The rings turn one way and the other in turn, so each ring reads apart from its neighbors.
            self.phases[index] = {angle = slot / holds * math.pi * 2, way = ring % 2 == 0 and 1 or -1}
            self:setKind(index, RenderWorlds.kinds[index % 3 + 1])
        end
        placed = placed + holds
        radius = radius + RenderWorlds.ringGap
        ring = ring + 1
    end
    self.buffer = collections.newFloatBuffer(16 * self.count)
    local reach = radius + 1
    self:look({bounds = m.box3d({-reach, 0, -reach}, {reach, 1.5, reach})})
    if self.plinth then
        world:remove(self.plinth)
    end
    local side = math.max(RenderWorlds.leastPlinth, 2 * reach - 1)
    self.plinth = self:ground({size = m.vec2(side, side)})
    self:place()
end

-- Gives a cube a kind: its mesh, its material and its layer.
function RenderWorlds:setKind(index, kind)
    local layer = kind == 'glass' and RenderWorlds.glassLayer or RenderWorlds.solidLayer
    local cube = self.cubes[index]
    if cube then
        cube.mesh = self.meshes[kind]
        cube.materials = {self.materials[kind]}
        cube.layers = layer
    else
        self.cubes[index] = self.cubeWorld:add({mesh = self.meshes[kind], materials = {self.materials[kind]}, layers = layer})
    end
    self.kinds[index] = kind
end

-- Writes the matrix of each cube by columns into the buffer, a turn about the vertical axis, its size and a place on its ring, and moves every cube in one call.
function RenderWorlds:place()
    local buffer, center, turn, size = self.buffer, self.center, self.turn, RenderWorlds.cubeSize
    for index = 1, self.count do
        local phase = self.phases[index]
        local angle = phase.angle + phase.way * turn * 0.2
        local spin = turn + index
        local c, s = math.cos(spin) * size, math.sin(spin) * size
        local radius = self.radii[index]
        local base = (index - 1) * 16
        buffer[base + 1], buffer[base + 2], buffer[base + 3], buffer[base + 4] = c, 0, -s, 0
        buffer[base + 5], buffer[base + 6], buffer[base + 7], buffer[base + 8] = 0, size, 0, 0
        buffer[base + 9], buffer[base + 10], buffer[base + 11], buffer[base + 12] = s, 0, c, 0
        buffer[base + 13], buffer[base + 14], buffer[base + 15], buffer[base + 16] = center.x + math.cos(angle) * radius, center.y + math.sin(spin * 0.5) * 0.2, center.z + math.sin(angle) * radius, 1
    end
    self.cubeWorld:setTransforms(self.cubes, buffer)
end

-- A tap or the action button gives the nearest cube under it the next material, and the glass layer only counts while the camera sees it.
function RenderWorlds:act(ray)
    local nearest, nearestDistance = nil, math.huge
    for index, cube in ipairs(self.cubes) do
        local seen = self.showGlass or self.kinds[index] ~= 'glass'
        local hit = seen and ray:cast(cube.bounds)
        if hit and hit.distance < nearestDistance then
            nearest, nearestDistance = index, hit.distance
        end
    end
    if not nearest then
        return
    end
    local place = 1
    for position, kind in ipairs(RenderWorlds.kinds) do
        if kind == self.kinds[nearest] then
            place = position
        end
    end
    self:setKind(nearest, RenderWorlds.kinds[place % #RenderWorlds.kinds + 1])
    self.picked = nearest
end

-- The card counts the cubes of each kind and follows the last cube a tap changed, the cube count and the layers of the camera.
function RenderWorlds:showCode()
    local counts = {opaque = 0, masked = 0, glass = 0}
    for _, kind in ipairs(self.kinds) do
        counts[kind] = counts[kind] + 1
    end
    local picked = self.picked or 2
    local kind = self.kinds[picked]
    local layer = kind == 'glass' and RenderWorlds.glassLayer or RenderWorlds.solidLayer
    local lines = {
        string.format('local cubes = world:newInstanceList()  -- Opaque %d, masked %d and glass %d.', counts.opaque, counts.masked, counts.glass),
        string.format('cubes[%d] = world:add({mesh = cube, materials = {%s}, layers = %d})', picked, kind, layer),
        string.format('world:setTransforms(cubes, buffer)  -- %d cubes, 16 floats each.', self.count),
        string.format('camera.layers = %d', self:eye().layers),
        'graphics3d.render(world, camera)',
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function RenderWorlds:update(dt)
    RenderWorlds.super.update(self, dt)
    self.turn = self.turn + dt * self.spin
    self:place()
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Cubes %d, drawn %d, skipped %d, draw calls %d', self.count, rendering.instances3D or 0, rendering.culled3D or 0, rendering.drawCalls or 0))
end

return RenderWorlds
