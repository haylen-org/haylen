-- Lens flares: a low sun behind a portico of tall pillars and a lamp on a post, whose lights scatter the glow and the ghosts of a lens along the line through the middle of the view, which fade while a pillar hides the light. The person drags the sun across the sky, behind the pillars and between them, or taps the sky to put it there, drags the lamp across the floor, turns the flares and the flare of each light on and off, picks the default or warm elements and sets the intensity of the flares and the radius that measures what hides a light. The code card shows the calls with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local LowSun = require('categories.graphics-3d.low-sun')
local shapes = require('categories.graphics-3d.shapes')

local LensFlares = haylen.class('LensFlares', Stage3D)

LensFlares.elementSets = {{id = 'default', text = 'Default'}, {id = 'warm', text = 'Warm'}}

-- The warm elements: a wide glow at the light and three ghosts across the view.
LensFlares.warmElements = {
    {distance = 0, size = 0.2, color = {r = 1, g = 0.8, b = 0.5, a = 1}},
    {distance = 0.6, size = 0.04, color = {r = 1, g = 0.6, b = 0.3, a = 1}},
    {distance = 1.4, size = 0.06, color = {r = 1, g = 0.7, b = 0.4, a = 1}},
    {distance = 1.8, size = 0.12, color = {r = 0.9, g = 0.5, b = 0.3, a = 1}},
}

LensFlares.yaw = math.rad(-15)
LensFlares.pitch = math.rad(8)

-- The middle of the portico, the height of the lamp and the part of the floor it stays over.
LensFlares.center = m.vec3(0, 3, 0)
LensFlares.lampHeight = 1.9
LensFlares.lampBox = m.box3d({-5, LensFlares.lampHeight, -4}, {5, LensFlares.lampHeight, 5})

-- Where the sun shows at the start, as shares of the free view across and down: in the clear sky beside the portico, so its glow and its ghosts show whole before the person drags it behind the pillars.
LensFlares.sunAt = m.vec2(0.86, 0.24)

LensFlares.code = [[
sun.lensFlare = true
sun.direction = m.vec3(-0.35, -0.10, 0.93)
local flares = graphics3d.newLensFlares({intensity = 1.00, occlusionRadius = 4})
graphics3d.addPostEffect('flares', flares, {owner = self})
camera.post = {effects = {'bloom', 'flares'}}]]

function LensFlares:enter()
    self:look({bounds = m.box3d({-5, 0, -1.5}, {5, 6.6, 3}), yaw = LensFlares.yaw, pitch = LensFlares.pitch})
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local ground = graphics3d.newMaterial({baseColor = {r = 0.32, g = 0.3, b = 0.26, a = 1}, roughness = 0.9})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.5, b = 0.44, a = 1}, roughness = 0.8})
    local iron = graphics3d.newMaterial({baseColor = {r = 0.15, g = 0.15, b = 0.17, a = 1}, metallic = 1, roughness = 0.5})
    local flame = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.75, b = 0.45, a = 1}, emissiveStrength = 30})
    world:add({mesh = shapes.floor(400), materials = {ground}})
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    for index = -3, 3 do
        world:add({mesh = block, materials = {stone}, transform = m.compose({index * 1.4, 3, 0}, nil, {0.5, 6, 0.5})})
    end
    world:add({mesh = block, materials = {stone}, transform = m.compose({0, 6.3, 0}, nil, {9.3, 0.6, 0.8})})

    self.lampPoint = m.vec3(2.8, LensFlares.lampHeight, 2.4)
    self.post = world:add({mesh = block, materials = {iron}})
    self.head = world:add({mesh = shapes.sphere(0.1), materials = {flame}, castsShadows = false})
    self.lamp = world:addLight({type = 'point', color = {r = 1, g = 0.75, b = 0.45, a = 1}, intensity = 40, range = 5, lensFlare = true})
    self.sun = LowSun(pane.sun, LensFlares.center, m.vec3(-0.35, -0.1, 0.93))
    pane.sun.color = {r = 1, g = 0.85, b = 0.65, a = 1}
    pane.sun.lensFlare = true

    self.flares = graphics3d.newLensFlares()
    self.defaultElements = self.flares.elements
    graphics3d.addPostEffect('flares', self.flares, {owner = self})
    local eye = self:eye()
    eye.clear = 'color'
    eye.clearColor = {r = 0.45, g = 0.6, b = 0.85, a = 1}
    eye.antialiasing = 'temporal'
    Stage3D.changePost(self:eye(), {effects = {'bloom', 'flares'}})

    self:addHandle({id = 'sun', text = 'Sun', plane = 'sky', center = LensFlares.center, color = Test.warm, get = function() return self.sun:getPoint() end, set = function(point) self.sun:move(point) end})
    self:addHandle({id = 'lamp', text = 'Lamp', box = LensFlares.lampBox, color = '#FFFF9E52', get = function() return self.lampPoint end, set = function(point) self.lampPoint = point end})
    self:frame({
        hint = 'The glow and the ghosts of the sun lie on the line from the sun through the middle of the view, and move as the sun moves. Behind a pillar the flare fades out, and between two pillars it comes back. The lamp keeps a small flare of its own, which grows as the camera comes closer. A larger radius measures more of the pillars around a light, so its flare fades sooner and more smoothly.',
        act = 'Put the sun where you point',
        controls = {
            ui.row{gap = 12, wrap = true,
                ui.toggle{id = 'flares', text = 'Flares', checked = true, onChange = function(event) Stage3D.changePost(self:eye(), {effects = event.checked and {'bloom', 'flares'} or {'bloom'}}) end},
                ui.toggle{id = 'sunFlare', text = 'Sun', checked = true, onChange = function(event) self.sun.light.lensFlare = event.checked end},
                ui.toggle{id = 'lampFlare', text = 'Lamp', checked = true, onChange = function(event) self.lamp.lensFlare = event.checked end},
            },
            ui.formField{label = 'Elements', ui.stepper{id = 'elements', items = LensFlares.elementSets, selected = 'default', wrap = true, onChange = function(event) self:pick(event.selected) end}},
            ui.formField{label = 'Intensity', ui.slider{id = 'intensity', min = 0, max = 2, value = self.flares.intensity, showValue = true, onChange = function(event) self.flares.intensity = event.value end}},
            ui.formField{label = 'Radius of what hides a light', ui.slider{id = 'occlusion', min = 0, max = 16, step = 1, decimals = 0, value = self.flares.occlusionRadius, showValue = true, onChange = function(event) self.flares.occlusionRadius = event.value end}},
        },
    })
end

function LensFlares:pick(set)
    self.elementSet = set
    self.flares.elements = set == 'warm' and LensFlares.warmElements or self.defaultElements
end

function LensFlares:act(ray)
    self.sun:aim(ray)
end

-- The card follows the sun and the flares on screen, written again only when a value it shows changes.
function LensFlares:showCode()
    local direction = self.sun.light.direction
    local flares = self.flares
    local lines = {
        string.format('sun.lensFlare = %s', tostring(self.sun.light.lensFlare)),
        string.format('sun.direction = m.vec3(%.2f, %.2f, %.2f)', direction.x, direction.y, direction.z),
        string.format('local flares = graphics3d.newLensFlares({intensity = %.2f, occlusionRadius = %d})', flares.intensity, math.floor(flares.occlusionRadius + 0.5)),
    }
    if self.elementSet == 'warm' then
        lines[#lines + 1] = 'flares.elements = warmElements'
    end
    lines[#lines + 1] = "graphics3d.addPostEffect('flares', flares, {owner = self})"
    lines[#lines + 1] = #self:eye().post.effects > 1 and "camera.post = {effects = {'bloom', 'flares'}}" or "camera.post = {effects = {'bloom'}}"
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function LensFlares:update(dt)
    LensFlares.super.update(self, dt)
    local free = self.orbit.panes[1].free
    if not self.sunShown and free then
        self.sun:aim(self:rayAt(free.x + free.width * LensFlares.sunAt.x, free.y + free.height * LensFlares.sunAt.y))
        self.sunShown = true
    end
    local point = self.lampPoint
    self.post.transform = m.compose({point.x, point.y / 2, point.z}, nil, {0.08, point.y, 0.08})
    self.head.transform = m.compose({point.x, point.y + 0.12, point.z})
    self.lamp.position = m.vec3(point.x, point.y + 0.12, point.z)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Sun %d degrees high, effects %d, passes %d', self.sun:getElevation(), rendering.effects3D or 0, rendering.passes or 0))
end

return LensFlares
