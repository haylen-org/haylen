-- Layers of materials: eight objects on two shelves, each a plain material with one layer of the lit model over it, the clear coat of a lacquered ball, the flakes of car paint, the thin film of tempered steel, the stretched highlight of brushed metal, the sheen of a velvet cushion, the light under the skin of a block of wax, the paint of a road sign that sends light back where it comes from and the glow of a lamp through its paper shade. A tap turns the layer of one object off and on again, so the person sees what the layer adds, the lamp that the person drags moves the highlights and shines through the wax from behind, and a light beside the camera lights the road sign up. The code card shows the lines of the layer that changed last.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local MaterialLayers = haylen.class('MaterialLayers', Stage3D)

MaterialLayers.yaw = math.rad(-12)
MaterialLayers.pitch = math.rad(17)

-- The shelf behind the front row, its middle and its size in meters.
MaterialLayers.shelfAt = m.vec3(0, 0.25, -0.6)
MaterialLayers.shelfSize = m.vec3(4.3, 0.5, 0.8)

-- The room of the subject, with space for the labels over the shelf and in front of the front row.
MaterialLayers.bounds = m.box3d({-2.15, 0, -1}, {2.15, 1.35, 1.15})

-- The lamp starts behind the cushion and the block of wax, so its light grazes the velvet and shines through the wax, and moves past both rows.
MaterialLayers.lampAt = m.vec3(-1, 0.62, 0.1)
MaterialLayers.lampBox = m.box3d({-2, 0.2, -0.1}, {2, 1.7, 1.6})

-- The bulb inside the paper shade.
MaterialLayers.bulbAt = m.vec3(1.5, 0.34, 0.45)

-- The objects from left to right, the back row first: what the label says, the property of the layer with its value while the layer is on and off, the options of the material under it with those that tune the layer, the mesh, the place of its middle and half of its size, which the label keeps clear of and a tap finds.
MaterialLayers.subjects = {
    {
        text = 'Clear coat', property = 'clearcoat', on = 1, off = 0, shown = '1',
        material = {baseColor = '#FFB3261E', roughness = 0.6, clearcoatRoughness = 0.03},
        mesh = 'ball', at = m.vec3(-1.5, 0.78, -0.6), half = m.vec3(0.28, 0.28, 0.28),
    },
    {
        text = 'Metal flakes', property = 'flakes', on = 0.55, off = 0, shown = '0.55',
        material = {baseColor = '#FF1F4FA0', roughness = 0.5, flakeDensity = 140, flakeTilt = 0.35, flakeRoughness = 0.25, flakeColor = '#FFCFE2FF'},
        mesh = 'ball', at = m.vec3(-0.5, 0.78, -0.6), half = m.vec3(0.28, 0.28, 0.28),
    },
    {
        text = 'Thin film', property = 'iridescence', on = 1, off = 0, shown = '1',
        material = {baseColor = '#FF8C8F98', metallic = 1, roughness = 0.18, iridescenceIor = 1.8, iridescenceThicknessMaximum = 380},
        mesh = 'ball', at = m.vec3(0.5, 0.78, -0.6), half = m.vec3(0.28, 0.28, 0.28),
    },
    {
        text = 'Anisotropy', property = 'anisotropy', on = 0.9, off = 0, shown = '0.9',
        material = {baseColor = '#FFD6D9DE', metallic = 1, roughness = 0.35},
        mesh = 'ball', at = m.vec3(1.5, 0.78, -0.6), half = m.vec3(0.28, 0.28, 0.28),
    },
    {
        text = 'Sheen', property = 'sheenColor', on = m.color('#FFFFB3DC'), off = m.color('#FF000000'), shown = "'#FFFFB3DC'",
        material = {baseColor = '#FF5A1E4A', roughness = 0.95, sheenRoughness = 0.35},
        mesh = 'cushion', at = m.vec3(-1.5, 0.18, 0.45), half = m.vec3(0.32, 0.18, 0.28),
    },
    {
        text = 'Subsurface', property = 'subsurface', on = 1, off = 0, shown = '1',
        material = {baseColor = '#FFF1D6A8', roughness = 0.45, subsurfaceRadius = 0.09, thickness = 0.08},
        mesh = 'wax', at = m.vec3(-0.5, 0.26, 0.45), half = m.vec3(0.17, 0.26, 0.15),
    },
    {
        text = 'Retroreflection', property = 'retroreflection', on = 1, off = 0, shown = '1',
        material = {baseColor = '#FFFFC93C', metallic = 1, roughness = 0.38},
        mesh = 'sign', at = m.vec3(0.5, 0.4, 0.45), half = m.vec3(0.26, 0.17, 0.015),
    },
    {
        text = 'Diffuse transmission', property = 'diffuseTransmission', on = 0.8, off = 0, shown = '0.8',
        material = {baseColor = '#FFF4E6CC', roughness = 0.9, diffuseTransmissionColor = '#FFFFD39A', doubleSided = true},
        mesh = 'shade', at = m.vec3(1.5, 0.36, 0.45), half = m.vec3(0.24, 0.17, 0.24),
    },
}

MaterialLayers.code = [[
local paint = graphics3d.newMaterial({baseColor = '#FFB3261E', roughness = 0.6})
paint.clearcoat = 1
paint.clearcoatRoughness = 0.03
paint.reflectionEnvironment = lighting3d.newEnvironment({sky = 'studio'})]]

function MaterialLayers:enter()
    self.layers = {}
    self.lampPoint = MaterialLayers.lampAt
    self:look({bounds = MaterialLayers.bounds, yaw = MaterialLayers.yaw, pitch = MaterialLayers.pitch})
    self:ground({size = m.vec2(5.4, 3.2), center = m.vec2(0, 0)})
    self:addFurniture()
    self:addSubjects()
    self:addLights()
    self:showCode(self.layers[1])

    self:frame({
        hint = 'Turn the view to follow the highlights. Move the lamp behind the wax and past the balls, and light the road sign from beside the camera.',
        act = 'Turn the layer of an object off and on',
        controls = {
            ui.row{gap = 12,
                ui.button{id = 'every', text = 'Every layer', grow = 1, onClick = function() self:setEvery(true) end},
                ui.button{id = 'none', text = 'No layer', grow = 1, onClick = function() self:setEvery(false) end},
            },
            ui.toggle{id = 'torch', text = 'Light beside the camera', checked = false, onChange = function(event) self.torch.visible = event.checked end},
            ui.toggle{id = 'lampOn', text = 'Lamp', checked = true, onChange = function(event) self.lamp.visible = event.checked end},
        },
    })
end

-- The shelf of the back row, the posts of the sign and of the paper shade on their feet, and the bulb inside the shade.
function MaterialLayers:addFurniture()
    local world = self:renderWorld()
    local size = MaterialLayers.shelfSize
    local shelf = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = size, radius = 0.04, segments = 4}))
    world:add({mesh = shelf, materials = {self:material('stone')}, transform = m.compose(MaterialLayers.shelfAt)})

    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.018, bottomRadius = 0.018, height = 0.3, radialSegments = 24}))
    local foot = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.1, bottomRadius = 0.12, height = 0.03, radialSegments = 48}))
    for _, place in ipairs({m.vec3(0.5, 0, 0.42), m.vec3(1.5, 0, 0.45)}) do
        world:add({mesh = post, materials = {self:material('metal')}, transform = m.compose(place + m.vec3(0, 0.15, 0))})
        world:add({mesh = foot, materials = {self:material('metal')}, transform = m.compose(place + m.vec3(0, 0.015, 0))})
    end
    local bulb = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.045, widthSegments = 32, heightSegments = 16}))
    world:add({mesh = bulb, materials = {self:material('accent', {emissive = 6})}, transform = m.compose(MaterialLayers.bulbAt), castsShadows = false})
end

-- Each kind of mesh of the objects, with enough vertices for smooth highlights.
function MaterialLayers.meshes()
    local primitives = graphics3d.primitives
    return {
        ball = graphics3d.newMesh(primitives.sphere({radius = 0.28, widthSegments = 96, heightSegments = 48})),
        cushion = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.64, 0.36, 0.56), radius = 0.17, segments = 16})),
        wax = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.34, 0.52, 0.3), radius = 0.09, segments = 12})),
        sign = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.52, 0.34, 0.03), radius = 0.014, segments = 4})),
        shade = graphics3d.newMesh(primitives.cylinder({topRadius = 0.15, bottomRadius = 0.24, height = 0.34, radialSegments = 96, capped = false})),
    }
end

-- Every object reflects one studio, whose softboxes give the coats, the films and the metals something to mirror, while the light of the stage keeps lighting them.
function MaterialLayers:addSubjects()
    local world = self:renderWorld()
    local meshes = MaterialLayers.meshes()
    local studio = lighting3d.newEnvironment({sky = 'studio', intensity = 2.5})
    for index, subject in ipairs(MaterialLayers.subjects) do
        local material = graphics3d.newMaterial(subject.material)
        material.reflectionEnvironment = studio
        world:add({mesh = meshes[subject.mesh], materials = {material}, transform = m.compose(subject.at)})
        local box = m.box3d(subject.at - subject.half, subject.at + subject.half)
        local label = self:label({text = subject.text, at = subject.at, around = box, side = index <= 4 and 'above' or 'below'})
        self.layers[index] = {subject = subject, material = material, box = box, label = label, on = false}
        self:setLayer(self.layers[index], true)
    end
end

-- The lamp that the person moves, the bulb of the paper shade and the light beside the camera, which starts off.
function MaterialLayers:addLights()
    local world = self:renderWorld()
    self.lamp = world:addLight({type = 'point', color = {r = 1, g = 0.86, b = 0.7, a = 1}, intensity = 4, range = 5, position = self.lampPoint})
    self:addHandle({id = 'lamp', text = 'Lamp', plane = 'wall', box = MaterialLayers.lampBox, color = Test.warm, get = function() return self.lampPoint end, set = function(point) self:moveLamp(point) end})
    world:addLight({type = 'point', color = {r = 1, g = 0.82, b = 0.6, a = 1}, intensity = 0.6, range = 0.7, position = MaterialLayers.bulbAt})
    self.torch = world:addLight({type = 'spot', intensity = 14, range = 30, innerConeAngle = 0.3, outerConeAngle = 0.6})
    self.torch.visible = false
end

function MaterialLayers:moveLamp(point)
    self.lampPoint = point
    self.lamp.position = point
end

-- Turns the layer of one object on or off, whose label is struck out while the layer is off, so it keeps its size and its place.
function MaterialLayers:setLayer(layer, on)
    local subject = layer.subject
    layer.on = on
    layer.material[subject.property] = on and subject.on or subject.off
    Stage3D.setLabel(layer.label, on and subject.text or string.format('[s]%s[/s]', subject.text))
end

function MaterialLayers:setEvery(on)
    for _, layer in ipairs(self.layers) do
        self:setLayer(layer, on)
    end
    self:showCode(self.shown)
end

-- A tap or the action button turns the layer of the nearest object under it off or on.
function MaterialLayers:act(ray)
    local nearest, distance = nil, math.huge
    for _, layer in ipairs(self.layers) do
        local hit = ray:cast(layer.box)
        if hit and hit.distance < distance then
            nearest, distance = layer, hit.distance
        end
    end
    if nearest then
        self:setLayer(nearest, not nearest.on)
        self:showCode(nearest)
    end
end

-- The card shows the material of the object that changed last, with the options that tune its layer in the order of their names.
function MaterialLayers:showCode(layer)
    self.shown = layer
    local subject = layer.subject
    local names = {}
    for name in pairs(subject.material) do
        names[#names + 1] = name
    end
    table.sort(names)
    local options = {}
    for _, name in ipairs(names) do
        local value = subject.material[name]
        options[#options + 1] = string.format(type(value) == 'string' and "%s = '%s'" or '%s = %s', name, tostring(value))
    end
    local off = subject.property == 'sheenColor' and "'#FF000000'" or '0'
    self:setCode(string.format([[
local studio = lighting3d.newEnvironment({sky = 'studio', intensity = 2.5})
local material = graphics3d.newMaterial({%s})
material.reflectionEnvironment = studio
material.%s = %s]], table.concat(options, ', '), subject.property, layer.on and subject.shown or off))
end

-- The light beside the camera follows it and shines where it looks.
function MaterialLayers:update(dt)
    MaterialLayers.super.update(self, dt)
    local eye = self:eye()
    self.torch.position = eye.position
    self.torch.direction = eye.forward
    local count = 0
    for _, layer in ipairs(self.layers) do
        count = count + (layer.on and 1 or 0)
    end
    self:status(string.format('%d of %d layers on, the lamp at %.1f, %.1f, %.1f m', count, #self.layers, self.lampPoint.x, self.lampPoint.y, self.lampPoint.z))
end

return MaterialLayers
