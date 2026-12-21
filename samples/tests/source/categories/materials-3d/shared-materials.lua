-- Shared materials: a ball and a knot that draw with one material and a teapot that draws with a material of its own, on the plinth. The person taps a solid to pick its material, which an outline marks on every solid that draws with it, and sets its color, its metallic share, its roughness, its glow and its model, so a change of the shared material shows on the ball and the knot at once while the teapot keeps its own. The code card shows the picked material with its values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local SharedMaterials = haylen.class('SharedMaterials', Stage3D)

SharedMaterials.yaw = math.rad(-18)
SharedMaterials.pitch = math.rad(24)
SharedMaterials.bounds = m.box3d({-2.3, 0, -0.7}, {2.3, 1.2, 0.7})

-- The colors of the palette that the person picks between, and the models of light.
SharedMaterials.colors = {{id = 'body', text = 'Blue'}, {id = 'accent', text = 'Yellow'}, {id = 'good', text = 'Green'}, {id = 'bad', text = 'Red'}, {id = 'soft', text = 'Violet'}, {id = 'wood', text = 'Wood'}}
SharedMaterials.models = {{id = 'lit', text = 'Lit'}, {id = 'unlit', text = 'Unlit'}}

SharedMaterials.code = [[
local shared = graphics3d.newMaterial({baseColor = m.color('#FF4D8FE8'), roughness = 0.55})
world:add({mesh = ball, materials = {shared}})
world:add({mesh = knot, materials = {shared}})
shared.roughness = 0.2]]

function SharedMaterials:enter()
    self:look({bounds = SharedMaterials.bounds, yaw = SharedMaterials.yaw, pitch = SharedMaterials.pitch})
    self:ground()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    self.shared = SharedMaterials.newLook('body')
    self.own = SharedMaterials.newLook('accent')

    local ball = self:solid(primitives.sphere({radius = 0.5, widthSegments = 48, heightSegments = 24}), -1.6, self.shared.material)
    local knot = self:solid(primitives.torusKnot({radius = 0.38, tube = 0.13, tubularSegments = 160, radialSegments = 20}), 0, self.shared.material)
    local teapot = self:solid(primitives.teapot({size = 0.85}), 1.6, self.own.material)
    self.shared.instances = {ball, knot}
    self.own.instances = {teapot}
    self:label({text = 'Shared material', at = m.vec3(-0.8, 1.1, 0)})
    self:label({text = 'Its own material', at = m.vec3(1.6, 0.95, 0)})
    self.sameForBoth = ball.materials[1] == knot.materials[1]
    self.apartForTeapot = ball.materials[1] ~= teapot.materials[1]
    self:mark(self.shared)
    self:showMaterial()

    self:frame({
        hint = 'Every handle of one material is the same material, so the ball and the knot change together while the teapot keeps its own. Metal takes its color into its reflections, a rough surface spreads the light into a broad highlight, the glow shines in the color whatever lights it, and an unlit surface shows its color flat.',
        act = 'Pick the material of a solid',
        controls = {
            ui.formField{label = 'Color', ui.stepper{id = 'color', items = SharedMaterials.colors, selected = 'body', wrap = true, onChange = function(event) self:paint(event.value) end}},
            ui.formField{label = 'Metallic', ui.slider{id = 'metallic', min = 0, max = 1, step = 0.05, value = 0, showValue = true, onChange = function(event) self:change('metallic', event.value) end}},
            ui.formField{label = 'Roughness', ui.slider{id = 'roughness', min = 0, max = 1, step = 0.05, value = 0.55, showValue = true, onChange = function(event) self:change('roughness', event.value) end}},
            ui.formField{label = 'Glow in nits', ui.slider{id = 'glow', min = 0, max = 20, step = 0.5, value = 0, showValue = true, onChange = function(event) self:change('emissiveStrength', event.value) end}},
            ui.formField{label = 'Model', ui.stepper{id = 'model', items = SharedMaterials.models, selected = 'lit', onChange = function(event) self:change('model', event.value) end}},
        },
    })
end

-- A material of a color of the palette with the values that the controls show, and the name of its color.
function SharedMaterials.newLook(color)
    local entry = Stage3D.palette[color]
    local base = m.color(entry.color)
    local material = graphics3d.newMaterial({baseColor = base, emissiveColor = base, emissiveStrength = 0, roughness = entry.roughness, metallic = entry.metallic or 0})
    return {material = material, color = color}
end

-- Adds a solid at the place along x, resting on the plinth with its lowest point, and picks its triangles for the taps.
function SharedMaterials:solid(data, x, material)
    local mesh = graphics3d.newMesh(data, {pickable = true})
    return self:renderWorld():add({mesh = mesh, materials = {material}, transform = m.compose({x, -data.box.min.y, 0})})
end

-- A tap or the action button picks the material of the solid it hits.
function SharedMaterials:act(ray)
    local hit = self:renderWorld():raycast(ray)
    if not hit then
        return
    end
    local look = hit.instance.materials[1] == self.shared.material and self.shared or self.own
    self:pick(look)
end

-- Makes the controls edit the look and outlines every solid that draws with it.
function SharedMaterials:mark(look)
    self.picked = look
    for _, each in ipairs({self.shared, self.own}) do
        for _, instance in ipairs(each.instances) do
            instance.outline = each == look and {color = m.color('#FFFFC93C'), width = 2} or nil
        end
    end
end

-- Picks the look and shows its values on the controls.
function SharedMaterials:pick(look)
    self:mark(look)
    local material = look.material
    self:set('color', {selected = look.color})
    self:set('metallic', {value = material.metallic})
    self:set('roughness', {value = material.roughness})
    self:set('glow', {value = material.emissiveStrength})
    self:set('model', {selected = material.model})
    self:showMaterial()
end

-- Gives the picked material a color of the palette, which its glow takes too.
function SharedMaterials:paint(color)
    local base = m.color(Stage3D.palette[color].color)
    self.picked.color = color
    self.picked.material.baseColor = base
    self.picked.material.emissiveColor = base
    self:showMaterial()
end

-- Sets one property of the picked material.
function SharedMaterials:change(key, value)
    self.picked.material[key] = value
    self:showMaterial()
end

-- The card shows the picked material with its values, and the solids that draw with it.
function SharedMaterials:showMaterial()
    local look = self.picked
    local material = look.material
    local name = look == self.shared and 'shared' or 'own'
    local lines = {
        string.format("local %s = graphics3d.newMaterial({baseColor = m.color('%s'), model = '%s',", name, Stage3D.palette[look.color].color, material.model),
        string.format('    metallic = %.2f, roughness = %.2f, emissiveStrength = %.1f})', material.metallic, material.roughness, material.emissiveStrength),
    }
    if look == self.shared then
        lines[#lines + 1] = 'world:add({mesh = ball, materials = {shared}})'
        lines[#lines + 1] = 'world:add({mesh = knot, materials = {shared}})'
    else
        lines[#lines + 1] = 'world:add({mesh = teapot, materials = {own}})'
    end
    self:setCode(table.concat(lines, '\n'))
end

function SharedMaterials:update(dt)
    SharedMaterials.super.update(self, dt)
    local editing = self.picked == self.shared and 'shared' or 'own'
    self:status(string.format('Editing the %s material, one material for the ball and the knot %s, its own for the teapot %s', editing, tostring(self.sameForBoth), tostring(self.apartForTeapot)))
end

return SharedMaterials
