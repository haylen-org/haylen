-- Materials: a grid of 25 spheres from one glTF file, whose materials run from plastic in the front row to metal in the back row and from smooth on the left to rough on the right. The person picks a sphere with a tap or the action button, and the card and the status show the material that the file gives it and the material of the engine made from it, and drags a lamp over the grid to see how each surface answers the light.
local graphics2d = require('haylen.graphics2d')
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Materials = haylen.class('Materials', Stage3D)

Materials.file = 'models-3d/materials.glb'
Materials.radius = 0.3
Materials.lampHeight = 1.4

Materials.code = [[
local source = document.materials[13]
local color = source.baseColorFactor
local material = graphics3d.newMaterial({
    baseColor = m.fromLinear(m.color(color.x, color.y, color.z, color.w)),
    metallic = source.metallicFactor, roughness = source.roughnessFactor})
world:add({mesh = mesh, materials = {material}})]]

function Materials:enter()
    local world = self:renderWorld()
    self.model = Model(gltf.read(Materials.file), {owner = self, world = world})
    self.lamp = world:addLight({type = 'point', color = {r = 1, g = 0.9, b = 0.75, a = 1}, intensity = 12, range = 6, position = m.vec3(1.2, Materials.lampHeight, 1.2)})

    -- Every sphere of the file is a node with a mesh and a name that tells its material, and the stand under them is the one other.
    self.spheres = {}
    for _, entry in ipairs(self.model.instances) do
        local source = entry.source
        if source.name ~= 'Stand' then
            self.spheres[#self.spheres + 1] = {node = entry.node, source = source, material = source.mesh.primitives[1].material}
        end
    end
    self.picked = self.spheres[13]
    self:look({bounds = m.box3d({-2, 0, -2}, {2, 0.9, 2})})
    self:ground()
    self:label({node = self:corner(0, 0).node, text = 'Plastic, smooth', size = Materials.radius, side = 'left'})
    self:label({node = self:corner(1, 1).node, text = 'Metal, rough', size = Materials.radius, side = 'above'})

    self:addHandle({id = 'lamp', text = 'Lamp', box = m.box3d({-2.5, Materials.lampHeight, -2.5}, {2.5, Materials.lampHeight, 2.5}), color = Test.warm, get = function() return self.lamp.position end, set = function(point) self.lamp.position = point end})
    self:frame({
        hint = 'The front row is plastic and the back row metal, and each row runs from smooth on the left to rough on the right. A smooth sphere shows a small sharp highlight and a rough one a wide soft glow, and the metal ones tint what they mirror with their own color.',
        act = 'Pick a sphere',
        controls = {
            ui.toggle{id = 'sun', text = 'Sun', checked = true, onChange = function(event) self.orbit.panes[1].sun.visible = event.checked end},
            ui.formField{label = 'Lamp brightness', ui.slider{id = 'lampIntensity', min = 0, max = 40, value = 12, showValue = true, onChange = function(event) self.lamp.intensity = event.value end}},
        },
    })
    self:showCode()
end

-- The sphere whose material of the file lies nearest to a metallic and a roughness, which names the corners of the grid.
function Materials:corner(metallic, roughness)
    local best, nearest = nil, math.huge
    for _, sphere in ipairs(self.spheres) do
        local material = sphere.material
        local distance = math.abs(material.metallicFactor - metallic) + math.abs(material.roughnessFactor - roughness)
        if distance < nearest then
            best, nearest = sphere, distance
        end
    end
    return best
end

-- A tap or the action button picks the sphere that the ray meets first.
function Materials:act(ray)
    local best, nearest = nil, math.huge
    for _, sphere in ipairs(self.spheres) do
        local hit = ray:cast(m.sphere3d(sphere.node.worldPosition, Materials.radius))
        if hit and hit.distance < nearest then
            best, nearest = sphere, hit.distance
        end
    end
    if best then
        self.picked = best
        self:showCode()
    end
end

-- The card shows the material of the file that the picked sphere has and the call that makes it.
function Materials:showCode()
    local source = self.picked.material
    local color = source.baseColorFactor
    local text = table.concat({
        string.format('local source = document.materials[%d] -- "%s"', source.index + 1, source.name),
        'local color = source.baseColorFactor',
        'local material = graphics3d.newMaterial({',
        '    baseColor = m.fromLinear(m.color(color.x, color.y, color.z, color.w)),',
        string.format('    metallic = %.2f, roughness = %.2f})', source.metallicFactor, source.roughnessFactor),
        string.format('-- baseColorFactor = m.vec4(%.3f, %.3f, %.3f, %.0f)', color.x, color.y, color.z, color.w),
    }, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function Materials:update(dt)
    Materials.super.update(self, dt)
    local source = self.picked.material
    local made = self.model.materials[source.index + 1]
    self:status(string.format('%s: metallic %.2f, roughness %.2f, base color %s', source.name, made.metallic, made.roughness, made.baseColor:toHex()))
end

function Materials:render()
    self.model:sync()
    Materials.super.render(self)
end

-- A ring marks the picked sphere.
function Materials:draw(area)
    local x, y, depth = self:eye():project(self.picked.node.worldPosition + m.vec3(0, Materials.radius + 0.12, 0))
    if depth > 0 then
        graphics2d.drawCircle(x, y - 10, 7, Test.warm, {layer = 40})
    end
end

return Materials
