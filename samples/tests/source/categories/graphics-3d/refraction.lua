-- Glass and refraction: a ball of glass that lets the light behind it through, over a floor of tiles in front of a row of colored bars, which it bends, blurs and tints. The person drags the ball across the floor, picks glass, water, diamond, thin glass or frosted ice, sets the index of refraction, the thickness, the roughness and the tint of the glass, and cuts round holes through it. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Refraction = haylen.class('Refraction', Stage3D)

-- Each kind of glass with its index of refraction, its thickness in meters, the width of the sphere of glass that the light crosses, its roughness and whether it takes a tint inside its volume.
Refraction.kinds = {
    {id = 'glass', text = 'Glass', ior = 1.5, thickness = 1.1, roughness = 0.02, tint = false},
    {id = 'water', text = 'Water', ior = 1.33, thickness = 1.1, roughness = 0.02, tint = false},
    {id = 'diamond', text = 'Diamond', ior = 2.4, thickness = 1.1, roughness = 0, tint = false},
    {id = 'thin', text = 'Thin glass', ior = 1.5, thickness = 0, roughness = 0.02, tint = false},
    {id = 'ice', text = 'Frosted ice', ior = 1.31, thickness = 1.1, roughness = 0.35, tint = true},
}

-- The color that the light takes inside a tinted glass and the meters after which it takes it.
Refraction.tintColor = {r = 0.55, g = 0.8, b = 1, a = 1}
Refraction.tintDistance = 0.6

-- The pixels along one tile of the holes, the share of the tile that a hole takes and how often the tile repeats around and down the ball.
Refraction.tileSize = 128
Refraction.holeRadius = 0.3
Refraction.holeTiles = m.vec2(12, 6)

-- The radius of the ball and the part of the floor it rolls over.
Refraction.radius = 0.55
Refraction.room = m.box3d({-2, Refraction.radius, -0.9}, {2, Refraction.radius, 2})

-- The colors of the bars behind the ball.
Refraction.bars = {
    {r = 0.9, g = 0.25, b = 0.25, a = 1},
    {r = 0.95, g = 0.6, b = 0.2, a = 1},
    {r = 0.95, g = 0.85, b = 0.25, a = 1},
    {r = 0.35, g = 0.8, b = 0.35, a = 1},
    {r = 0.25, g = 0.7, b = 0.9, a = 1},
    {r = 0.3, g = 0.4, b = 0.95, a = 1},
    {r = 0.7, g = 0.35, b = 0.9, a = 1},
}

Refraction.code = [[
local glass = graphics3d.newMaterial({transmission = 1, ior = 1.50, refraction = 'sphere'})
glass.thickness, glass.roughness = 1.10, 0.02
glass.attenuationDistance = math.huge
ball.transform = m.compose({0.00, 0.55, 0.60})]]

-- Paints one tile of white with a round hole in its alpha, whose soft edge lets the cut run smoothly between pixels.
function Refraction.paintHoles()
    local size = Refraction.tileSize
    local image = graphics.newImage(size, size, {r = 1, g = 1, b = 1, a = 1})
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local distance = m.vec2((x + 0.5) / size - 0.5, (y + 0.5) / size - 0.5):length()
            local alpha = m.clamp(0.5 + (distance - Refraction.holeRadius) * 8, 0, 1)
            image:setPixel(x, y, {r = 1, g = 1, b = 1, a = alpha})
        end
    end
    return graphics.newTexture(image, {filter = 'linear', wrap = 'repeat', mipmaps = true})
end

function Refraction:enter()
    self:look({bounds = m.box3d({-2.3, 0, -2}, {2.3, 1.8, 1.3})})
    local world = self:renderWorld()
    local light = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.83, b = 0.78, a = 1}, roughness = 0.8})
    local dark = graphics3d.newMaterial({baseColor = {r = 0.25, g = 0.25, b = 0.28, a = 1}, roughness = 0.8})
    local tile = shapes.floor(0.5)
    for row = 0, 9 do
        for column = 0, 9 do
            local material = (row + column) % 2 == 0 and light or dark
            world:add({mesh = tile, materials = {material}, transform = m.compose({-2.25 + column * 0.5, 0, -2.25 + row * 0.5})})
        end
    end
    local bar = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    for index, color in ipairs(Refraction.bars) do
        local paint = graphics3d.newMaterial({baseColor = color, roughness = 0.6})
        world:add({mesh = bar, materials = {paint}, transform = m.compose({-1.8 + (index - 1) * 0.6, 0.9, -1.8}, nil, {0.3, 1.8, 0.3})})
    end
    self.glass = graphics3d.newMaterial({transmission = 1, ior = 1.5, refraction = 'sphere', thickness = 1.1, roughness = 0.02})
    self.glass.baseColorTransform = {scale = Refraction.holeTiles}
    self.holes = Refraction.paintHoles()
    self.pierced = false
    self.tinted = false
    self.ballPoint = m.vec3(0, Refraction.radius, 0.6)
    local sphere = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Refraction.radius, widthSegments = 64, heightSegments = 32}))
    self.ball = world:add({mesh = sphere, materials = {self.glass}})
    self:eye().clear = 'color'
    self:eye().clearColor = {r = 0.2, g = 0.24, b = 0.3, a = 1}
    local items = {}
    for _, kind in ipairs(Refraction.kinds) do
        items[#items + 1] = {id = kind.id, text = kind.text}
    end

    self:addHandle({id = 'ball', text = 'Glass', box = Refraction.room, color = Test.accent, get = function() return self.ballPoint end, set = function(point) self.ballPoint = point end})
    self:frame({
        hint = 'Solid glass turns the bars and the tiles behind it upside down like a lens, and a higher index of refraction bends them more. Thin glass, with a thickness of 0, shows them as they are, a rough glass blurs them as frosted ice does, and a tint darkens the light where it crosses more of the ball. Its shadow lets the light through as the glass does, pale under clear glass and blue under the tint. Round holes cut the glass by the alpha of its texture, so the bars show straight through them and bent beside them, and the light falls whole through each hole in the shadow.',
        act = 'Roll the glass where you point',
        controls = {
            ui.formField{label = 'Kind', ui.stepper{id = 'kind', items = items, selected = 'glass', wrap = true, onChange = function(event) self:pick(event.selected) end}},
            ui.formField{label = 'Index of refraction', ui.slider{id = 'ior', min = 1, max = 2.5, value = self.glass.ior, showValue = true, onChange = function(event) self.glass.ior = event.value end}},
            ui.formField{label = 'Thickness', ui.slider{id = 'thickness', min = 0, max = 1.5, value = self.glass.thickness, showValue = true, onChange = function(event) self.glass.thickness = event.value end}},
            ui.formField{label = 'Roughness', ui.slider{id = 'roughness', min = 0, max = 0.6, value = self.glass.roughness, showValue = true, onChange = function(event) self.glass.roughness = event.value end}},
            ui.toggle{id = 'tint', text = 'Blue tint inside', checked = false, onChange = function(event) self:tint(event.checked) end},
            ui.toggle{id = 'holes', text = 'Round holes', checked = false, onChange = function(event) self:pierce(event.checked) end},
        },
    })
end

-- Takes the values of a kind of glass into the material and into the controls.
function Refraction:pick(id)
    for _, kind in ipairs(Refraction.kinds) do
        if kind.id == id then
            self.glass.ior = kind.ior
            self.glass.thickness = kind.thickness
            self.glass.roughness = kind.roughness
            self:tint(kind.tint)
            self:set('ior', {value = kind.ior})
            self:set('thickness', {value = kind.thickness})
            self:set('roughness', {value = kind.roughness})
            self:set('tint', {checked = kind.tint})
        end
    end
end

function Refraction:tint(on)
    self.tinted = on
    self.glass.attenuationColor = on and Refraction.tintColor or {r = 1, g = 1, b = 1, a = 1}
    self.glass.attenuationDistance = on and Refraction.tintDistance or math.huge
end

-- Cuts the holes through the glass by the alpha of its texture or closes them.
function Refraction:pierce(on)
    self.pierced = on
    self.glass.baseColorTexture = on and self.holes or nil
    self.glass.alphaMode = on and 'mask' or 'opaque'
end

-- A tap or the action button rolls the glass to the point of the floor that the ray meets.
function Refraction:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), self.ballPoint))
    if hit then
        local room = Refraction.room
        self.ballPoint = m.vec3(m.clamp(hit.point.x, room.min.x, room.max.x), Refraction.radius, m.clamp(hit.point.z, room.min.z, room.max.z))
    end
end

-- The card follows the glass on screen, written again only when a value it shows changes.
function Refraction:showCode()
    local glass = self.glass
    local point = self.ballPoint
    local lines = {
        string.format("local glass = graphics3d.newMaterial({transmission = 1, ior = %.2f, refraction = 'sphere'})", glass.ior),
        string.format('glass.thickness, glass.roughness = %.2f, %.2f', glass.thickness, glass.roughness),
    }
    if self.tinted then
        local color = Refraction.tintColor
        lines[#lines + 1] = string.format('glass.attenuationColor = {r = %.2f, g = %.2f, b = %.2f, a = 1}', color.r, color.g, color.b)
        lines[#lines + 1] = string.format('glass.attenuationDistance = %.2f', Refraction.tintDistance)
    else
        lines[#lines + 1] = 'glass.attenuationDistance = math.huge'
    end
    if self.pierced then
        lines[#lines + 1] = "glass.baseColorTexture, glass.alphaMode = holes, 'mask'"
    end
    lines[#lines + 1] = string.format('ball.transform = m.compose({%.2f, %.2f, %.2f})', point.x, point.y, point.z)
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Refraction:update(dt)
    Refraction.super.update(self, dt)
    self.ball.transform = m.compose(self.ballPoint)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Index %.2f, thickness %.2f meters, roughness %.2f, passes %d', self.glass.ior, self.glass.thickness, self.glass.roughness, rendering.passes or 0))
end

return Refraction
