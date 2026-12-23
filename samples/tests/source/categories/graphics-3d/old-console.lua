-- The surfaces of an old console: a tiled floor, a crate that turns and a knot, drawn with plain materials on the left of a line that the person drags and with the surface shader `retro` of the engine on the right. The vertices land on a coarse grid of the view, so the edges tremble while the crate turns, and the tiles bend along the two triangles of the floor, since the texture leaves its perspective. The person picks the grid, turns the perspective of the textures back on, and adds the coarse pixels and the dither of the picture of such a console. The code card shows the material and the chain of the camera with their values.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local WipeStage = require('categories.graphics-3d.wipe-stage')

local OldConsole = haylen.class('OldConsole', WipeStage)

OldConsole.bounds = m.box3d({-1.2, 0, -0.9}, {1.2, 0.95, 0.9})
OldConsole.yaw = math.rad(-24)
OldConsole.pitch = math.rad(22)
OldConsole.turnSeconds = 9

OldConsole.grids = {{id = '320', text = '320 by 240'}, {id = '160', text = '160 by 120'}, {id = '80', text = '80 by 60'}, {id = '0', text = 'No grid'}}

-- The layers of what each side of the line shows: the camera on the left sees the plain surfaces, the one on the right the retro ones, and both the plinth.
OldConsole.plainLayer = 2
OldConsole.retroLayer = 4

function OldConsole:enter()
    self.grid = 160
    self.swims = true
    self.coarse = true
    self:look({bounds = OldConsole.bounds, yaw = OldConsole.yaw, pitch = OldConsole.pitch})
    self:ground().layers = 1
    self.before.layers = 1 | OldConsole.plainLayer
    local eye = self:eye()
    eye.layers = 1 | OldConsole.retroLayer
    eye.samples = 1

    local primitives = graphics3d.primitives
    local tiles = OldConsole.checks(8, {111, 143, 166}, {226, 214, 190})
    local planks = OldConsole.checks(4, {176, 122, 69}, {146, 96, 52})
    self.retro = {}
    self:addBoth(primitives.quad({size = m.vec2(2.4, 1.8)}), tiles, m.compose({0, 0.01, 0}, m.fromAxisAngle(m.vec3(1, 0, 0), -math.pi / 2)))
    self.crates = {self:addBoth(primitives.box({size = m.vec3(0.55, 0.55, 0.55)}), planks, m.compose({-0.55, 0.3, 0.1}))}
    self:addBoth(primitives.torusKnot({radius = 0.24, tube = 0.08, tubularSegments = 48, radialSegments = 8}), OldConsole.checks(2, {240, 142, 62}, {255, 201, 60}), m.compose({0.55, 0.5, -0.1}))
    self.time = 0
    self:apply()

    self:setLabels('Plain surfaces', 'Old console')
    self:frame({
        hint = 'The first consoles of 3D placed vertices on whole pixels and stretched textures without perspective, so edges tremble and straight lines of a texture bend at the diagonal of the floor.',
        controls = {
            ui.formField{label = 'Grid of the vertices', ui.stepper{id = 'grid', items = OldConsole.grids, selected = '160', wrap = true, onChange = function(event) self:change('grid', tonumber(event.value)) end}},
            ui.toggle{id = 'swims', text = 'Textures without perspective', checked = true, onChange = function(event) self:change('swims', event.checked) end},
            ui.toggle{id = 'coarse', text = 'Coarse pixels and dither', checked = true, onChange = function(event) self:change('coarse', event.checked) end},
        },
    })
end

-- A small texture of squares in two colors of bytes, with a darker rim around each square, which draws its texels as they are.
function OldConsole.checks(count, first, second)
    local size = 32
    local cell = size // count
    local bytes = {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local color = (x // cell + y // cell) % 2 == 0 and first or second
            local rim = (x % cell == 0 or y % cell == 0) and 0.75 or 1
            bytes[#bytes + 1] = string.char(math.floor(color[1] * rim), math.floor(color[2] * rim), math.floor(color[3] * rim), 255)
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'nearest'})
end

-- Adds a solid for each side of the line, with a plain material and with the retro surface, and returns both.
function OldConsole:addBoth(data, texture, transform)
    local world = self:renderWorld()
    local mesh = graphics3d.newMesh(data)
    local plain = graphics3d.newMaterial({baseColorTexture = texture, roughness = 0.8})
    local retro = graphics3d.newMaterial({shader = graphics3d.surfaceShader('retro')})
    retro:set('retro_color', {1, 1, 1, 1})
    retro:set('retro_settings', {0.8, 0, 1, 0})
    retro:setTexture('retro_texture', texture)
    self.retro[#self.retro + 1] = retro
    return world:add({mesh = mesh, materials = {plain}, transform = transform, layers = OldConsole.plainLayer}), world:add({mesh = mesh, materials = {retro}, transform = transform, layers = OldConsole.retroLayer})
end

function OldConsole:change(key, value)
    self[key] = value
    self:apply()
end

-- Gives the retro materials the grid and the swim, the camera its chain, and the card both.
function OldConsole:apply()
    local down = self.grid * 3 // 4
    local swim = self.swims and 1 or 0
    for _, material in ipairs(self.retro) do
        material:set('retro_grid', {self.grid, down, swim, 0})
    end

    local eye = self:eye()
    local post = {toneMapping = eye.post.toneMapping}
    if self.coarse then
        post.effects = {'pixelation', 'posterize'}
        post.pixelation = {size = 3, depthEdge = 0, normalEdge = 0}
        post.posterize = {levels = 12, size = 3}
    end
    eye.post = post
    self:setCode(string.format([[
local crate = graphics3d.newMaterial({shader = graphics3d.surfaceShader('retro')})
crate:set('retro_grid', {%d, %d, %d, 0})  -- The cells across and down, and the swim.
crate:setTexture('retro_texture', planks)
camera.samples = 1
camera.post = {effects = {%s}}]], self.grid, down, swim, self.coarse and "'pixelation', 'posterize'" or ''))
end

function OldConsole:update(dt)
    OldConsole.super.update(self, dt)
    self.time = self.time + dt
    local transform = m.compose({-0.55, 0.3, 0.1}, m.fromAxisAngle(m.up(), self.time / OldConsole.turnSeconds * 2 * math.pi))
    for _, crate in ipairs(self.crates) do
        crate.transform = transform
    end
    self:status(string.format('%s, textures %s perspective', self.grid > 0 and string.format('Vertices on %d by %d cells', self.grid, self.grid * 3 // 4) or 'Vertices where they are', self.swims and 'without' or 'with'))
end

return OldConsole
