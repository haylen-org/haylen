-- Alpha masks and both sides: two wooden screens on stands on the plinth that draw with one material, whose texture fades its alpha from the middle of each round hole out to the wood between them, so the alpha cutoff sets how large the holes cut. The left screen shows its front to the camera and the right one its back, which draws only when the material draws both sides. The person sets the alpha mode, the cutoff and both sides, and the cut holes let the sun through onto the plinth. The code card shows the material with its values.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Masks = haylen.class('Masks', Stage3D)

Masks.yaw = math.rad(-15)
Masks.pitch = math.rad(18)
Masks.bounds = m.box3d({-1.9, 0, -0.4}, {1.9, 1.5, 0.4})

-- The texels of the side of the texture of the screens and of each of its cells, which hold one hole each.
Masks.texels = 128
Masks.cell = 32

-- The size of a screen in meters and the height of its middle.
Masks.screen = m.vec2(1.5, 1.1)
Masks.middle = 0.85

Masks.modes = {{id = 'mask', text = 'Mask'}, {id = 'hashed', text = 'Hashed'}, {id = 'blend', text = 'Blend'}, {id = 'opaque', text = 'Opaque'}}

Masks.code = [[
local lattice = graphics3d.newMaterial({baseColorTexture = holes, alphaMode = 'mask',
    alphaCutoff = 0.5, doubleSided = false})]]

function Masks:enter()
    self:look({bounds = Masks.bounds, yaw = Masks.yaw, pitch = Masks.pitch})
    self:ground()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    self.lattice = graphics3d.newMaterial({baseColorTexture = Masks.holes(), alphaMode = 'mask', alphaCutoff = 0.5, roughness = 0.7})
    local screen = graphics3d.newMesh(primitives.quad({size = Masks.screen}))
    local stand = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(Masks.screen.x + 0.1, 0.12, 0.16), radius = 0.03, segments = 3}))
    local bottom = Masks.middle - Masks.screen.y / 2
    for _, side in ipairs({{x = -0.95, turn = 0}, {x = 0.95, turn = math.pi}}) do
        world:add({mesh = screen, materials = {self.lattice}, transform = m.compose({side.x, Masks.middle, 0}, m.fromAxisAngle(m.up(), side.turn))})
        world:add({mesh = stand, materials = {self:material('wood')}, transform = m.compose({side.x, bottom - 0.06, 0})})
    end
    self:label({text = 'Front toward the camera', at = m.vec3(-0.95, Masks.middle + Masks.screen.y / 2, 0)})
    self:label({text = 'Back toward the camera', at = m.vec3(0.95, Masks.middle + Masks.screen.y / 2, 0)})
    self:showMaterial()
    self:frame({
        hint = 'The mask cuts every texel whose alpha lies under the cutoff, so a higher cutoff opens larger holes with sharp edges, and the holes cut the shadows too. Hashed draws each texel by chance against its alpha, blend lays the screen over what lies behind, and opaque ignores the alpha. The right screen turns its back to the camera and shows only while the material draws both sides.',
        controls = {
            ui.formField{label = 'Alpha mode', ui.stepper{id = 'mode', items = Masks.modes, selected = 'mask', wrap = true, onChange = function(event) self:change('alphaMode', event.selected) end}},
            ui.formField{label = 'Alpha cutoff', ui.slider{id = 'cutoff', min = 0.05, max = 0.95, step = 0.05, value = 0.5, showValue = true, onChange = function(event) self:change('alphaCutoff', event.value) end}},
            ui.toggle{id = 'sides', text = 'Both sides', checked = false, onChange = function(event) self:change('doubleSided', event.checked) end},
        },
    })
end

-- The texture of the screens: wood whose alpha grows from 0 at the middle of each cell to 1 at its corners, so every cutoff cuts a round hole of its own size in each cell.
function Masks.holes()
    local size, cell = Masks.texels, Masks.cell
    local bytes = {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local u = ((x % cell) + 0.5) / cell * 2 - 1
            local v = ((y % cell) + 0.5) / cell * 2 - 1
            local alpha = math.min(1, math.sqrt(u * u + v * v) / math.sqrt(2))
            local grain = 0.9 + 0.1 * math.sin(y * 0.7 + math.sin(x * 0.11) * 3)
            bytes[#bytes + 1] = string.char(math.floor(176 * grain), math.floor(122 * grain), math.floor(69 * grain), math.floor(alpha * 255 + 0.5))
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'linear'})
end

-- Sets one property of the material of both screens.
function Masks:change(key, value)
    self.lattice[key] = value
    self:showMaterial()
end

-- The card shows the material with its values.
function Masks:showMaterial()
    local material = self.lattice
    local lines = {
        string.format("local lattice = graphics3d.newMaterial({baseColorTexture = holes, alphaMode = '%s',", material.alphaMode),
        string.format('    alphaCutoff = %.2f, doubleSided = %s})', material.alphaCutoff, tostring(material.doubleSided)),
    }
    self:setCode(table.concat(lines, '\n'))
end

function Masks:update(dt)
    Masks.super.update(self, dt)
    local material = self.lattice
    self:status(string.format('Alpha mode %s, cutoff %.2f, both sides %s', material.alphaMode, material.alphaCutoff, tostring(material.doubleSided)))
end

return Masks
