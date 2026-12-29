-- Effect masks: a ball, a crate and a ring on the plinth under one effect of the screen, soft scanlines or a posterize, which a mask of the post chain of the camera limits to some of them. The ball and the crate share the layer 2 and carry the stencils 1 and 2, while the ring and the plinth keep the layer 1, so the person picks the mask by layer or by stencil, inverts it to change every other pixel, and picks the effect. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local EffectMasks = haylen.class('EffectMasks', Stage3D)

EffectMasks.bounds = m.box3d({-1.3, 0, -0.6}, {1.3, 1.0, 0.6})
EffectMasks.yaw = math.rad(-18)
EffectMasks.pitch = math.rad(20)

EffectMasks.maskItems = {{id = 'both', text = 'Layer 2'}, {id = 'ball', text = 'Stencil 1'}, {id = 'crate', text = 'Stencil 2'}, {id = 'none', text = 'None'}}

-- Each mask of the stepper by its id, as the post chain takes it, with the words of its label.
EffectMasks.masks = {
    both = {mask = {layers = 2}, words = 'the ball and the crate'},
    ball = {mask = {stencil = 1}, words = 'the ball'},
    crate = {mask = {stencil = 2}, words = 'the crate'},
    none = {words = 'everything'},
}
-- The engine has an effect `posterize` of its own, so the one of the test project joins the effects as `colorSteps`. Each effect names its shader and the options of its material on the card, and the words of the status.
EffectMasks.effects = {{id = 'scanlines', text = 'Scanlines'}, {id = 'colorSteps', text = 'Posterize'}}
EffectMasks.sources = {
    scanlines = {shader = 'post-scanlines', options = '', words = 'scanlines change'},
    colorSteps = {shader = 'post-posterize', options = ", {stage = 'output', levels = 3}", words = 'posterize changes'},
}

EffectMasks.code = [[
local ball = world:add({mesh = sphere, materials = {body}, layers = 3, stencil = 1})
local crate = world:add({mesh = box, materials = {wood}, layers = 3, stencil = 2})
graphics3d.addPostEffect('scanlines', graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader')), {owner = self})
camera.post = {effects = {'scanlines'}, scanlines = {strength = 0.6, mask = {layers = 2, invert = false}}}]]

function EffectMasks:enter()
    self:look({bounds = EffectMasks.bounds, yaw = EffectMasks.yaw, pitch = EffectMasks.pitch})
    self:ground().layers = 1
    local world = self:renderWorld()
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.4, widthSegments = 64, heightSegments = 32})), materials = {self:material('body')}, transform = m.compose({-0.75, 0.4, 0}), layers = 3, stencil = 1})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.55, 0.55, 0.55), radius = 0.04})), materials = {self:material('wood')}, transform = m.compose({0.1, 0.275, -0.1}, m.fromAxisAngle(m.vec3(0, 1, 0), math.rad(20))), layers = 3, stencil = 2})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.torus({radius = 0.25, tube = 0.08, radialSegments = 32, tubularSegments = 96})), materials = {self:material('accent')}, transform = m.compose({0.85, 0.33, 0.1}, m.fromAxisAngle(m.up(), math.rad(-30)) * m.fromAxisAngle(m.right(), math.rad(90))), layers = 1})

    graphics3d.addPostEffect('scanlines', graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader'), {stage = 'display'}), {owner = self})
    graphics3d.addPostEffect('colorSteps', graphics3d.newPostMaterial(assets.shader('shaders/post-posterize.shader'), {stage = 'output', levels = 3, dither = 0}), {owner = self})
    self.chosen = {effect = 'scanlines', mask = EffectMasks.masks.both, invert = false}
    self:applyPost()

    self:label({text = 'Ball, layer 2, stencil 1', at = m.vec3(-0.75, 0.8, 0), around = EffectMasks.bounds})
    self:label({text = 'Crate, layer 2, stencil 2', at = m.vec3(0.1, 0.55, -0.1), around = EffectMasks.bounds})
    self:label({text = 'Ring, layer 1', at = m.vec3(0.85, 0.6, 0.1), around = EffectMasks.bounds})
    self:frame({
        hint = 'The effect changes only the pixels whose nearest surface belongs to the mask: the instances whose layers share a bit with the layers of the mask and, when it names one, whose stencil equals its stencil. Invert changes every other pixel instead, and the edges of the mask keep the smooth edges of the view.',
        controls = {
            ui.formField{label = 'Effect', ui.stepper{id = 'effect', items = EffectMasks.effects, selected = 'scanlines', wrap = true, onChange = function(event) self:choose('effect', event.selected) end}},
            ui.formField{label = 'Mask', ui.stepper{id = 'mask', items = EffectMasks.maskItems, selected = 'both', wrap = true, onChange = function(event) self:chooseMask(event.selected) end}},
            ui.toggle{id = 'invert', text = 'Invert', onChange = function(event) self:choose('invert', event.checked) end},
        },
    })
end

-- The camera runs the chosen effect with the chosen mask, or on every pixel without one.
function EffectMasks:applyPost()
    local settings = {}
    if self.chosen.effect == 'scanlines' then
        settings.strength = 0.6
    end
    if self.chosen.mask.mask then
        settings.mask = {layers = self.chosen.mask.mask.layers, stencil = self.chosen.mask.mask.stencil, invert = self.chosen.invert}
    end
    local eye = self:eye()
    local post = eye.post
    post.effects = {self.chosen.effect}
    post.scanlines, post.colorSteps = nil, nil
    if next(settings) then
        post[self.chosen.effect] = settings
    end
    eye.post = post
end

function EffectMasks:choose(key, value)
    self.chosen[key] = value
    self:applyPost()
end

function EffectMasks:chooseMask(id)
    self.chosen.mask = EffectMasks.masks[id]
    self:applyPost()
end

-- The card follows the effect and the mask on screen, written again only when a value it shows changes.
function EffectMasks:showCode()
    local effect = self.chosen.effect
    local mask = self.chosen.mask.mask
    local parts = {}
    if effect == 'scanlines' then
        parts[#parts + 1] = 'strength = 0.6'
    end
    if mask then
        local keys = mask.layers and string.format('layers = %d', mask.layers) or string.format('stencil = %d', mask.stencil)
        parts[#parts + 1] = string.format('mask = {%s, invert = %s}', keys, tostring(self.chosen.invert))
    end
    local source = EffectMasks.sources[effect]
    local settings = #parts > 0 and string.format(', %s = {%s}', effect, table.concat(parts, ', ')) or ''
    local lines = {
        'local ball = world:add({mesh = sphere, materials = {body}, layers = 3, stencil = 1})',
        'local crate = world:add({mesh = box, materials = {wood}, layers = 3, stencil = 2})',
        string.format("graphics3d.addPostEffect('%s', graphics3d.newPostMaterial(assets.shader('shaders/%s.shader')%s), {owner = self})", effect, source.shader, source.options),
        string.format("camera.post = {effects = {'%s'}%s}", effect, settings),
    }
    local text = table.concat(lines, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function EffectMasks:update(dt)
    EffectMasks.super.update(self, dt)
    self:showCode()
    local changed = self.chosen.invert and 'everything but ' .. self.chosen.mask.words or self.chosen.mask.words
    if not self.chosen.mask.mask then
        changed = 'everything'
    end
    self:status(string.format('The %s %s', EffectMasks.sources[self.chosen.effect].words, changed))
end

return EffectMasks
