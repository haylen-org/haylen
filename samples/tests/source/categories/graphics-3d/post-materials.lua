-- Post materials: a ball, a ring, a crate and a glowing lamp on the plinth, seen without post materials on the left of a line that the person drags and with them on the right. Two shaders of the test project run on the image of the right camera: soft scanlines at the stage of the display, on the colors of the display after the tone mapping, and a posterize at the stage of the output, on the encoded colors of the screen, so its steps look even. The person turns each one on and off, sets the strength and the count of the scanlines, which the post chain of the camera gives the material as its settings, and the levels and the dither of the posterize, which the material keeps. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local WipeStage = require('categories.graphics-3d.wipe-stage')

local PostMaterials = haylen.class('PostMaterials', WipeStage)

PostMaterials.bounds = m.box3d({-1.3, 0, -0.6}, {1.3, 1.1, 0.6})
PostMaterials.yaw = math.rad(-18)
PostMaterials.pitch = math.rad(20)

-- The engine has an effect `posterize` of its own, so the one of the test project joins the effects as `colorSteps`.
PostMaterials.words = {scanlines = 'scanlines', colorSteps = 'posterize'}

PostMaterials.switches = {{id = 'on', text = 'On'}, {id = 'off', text = 'Off'}}

PostMaterials.code = [[
local scanlines = graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader'), {stage = 'display'})
local posterize = graphics3d.newPostMaterial(assets.shader('shaders/post-posterize.shader'), {stage = 'output', levels = 5})
graphics3d.addPostEffect('scanlines', scanlines, {owner = self})
graphics3d.addPostEffect('colorSteps', posterize, {owner = self})
camera.post = {effects = {'scanlines', 'colorSteps'}, scanlines = {strength = 0.35, lines = 160}}]]

function PostMaterials:enter()
    self:look({bounds = PostMaterials.bounds, yaw = PostMaterials.yaw, pitch = PostMaterials.pitch})
    self:ground()
    local world = self:renderWorld()
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.4, widthSegments = 64, heightSegments = 32})), materials = {self:material('body')}, transform = m.compose({-0.75, 0.4, 0})})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.torus({radius = 0.3, tube = 0.1, radialSegments = 32, tubularSegments = 96})), materials = {self:material('accent')}, transform = m.compose({0.15, 0.4, 0.1}, m.fromAxisAngle(m.up(), math.rad(-30)) * m.fromAxisAngle(m.right(), math.rad(90)))})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.5, 0.5, 0.5), radius = 0.04})), materials = {self:material('wood')}, transform = m.compose({0.85, 0.25, -0.15}, m.fromAxisAngle(m.vec3(0, 1, 0), math.rad(20)))})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.1, widthSegments = 32, heightSegments = 16})), materials = {self:material('good', {emissive = 8})}, transform = m.compose({0.85, 0.62, -0.15}), castsShadows = false})

    self.scanlines = graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader'), {stage = 'display'})
    self.posterize = graphics3d.newPostMaterial(assets.shader('shaders/post-posterize.shader'), {stage = 'output', levels = 5, dither = 0})
    graphics3d.addPostEffect('scanlines', self.scanlines, {owner = self})
    graphics3d.addPostEffect('colorSteps', self.posterize, {owner = self})
    self.chosen = {scanlines = true, posterize = true}
    self.settings = {strength = 0.35, lines = 160}
    self:applyPost()

    self:label({text = 'Ball', at = m.vec3(-0.75, 0.8, 0), around = PostMaterials.bounds})
    self:label({text = 'Lamp', at = m.vec3(0.85, 0.72, -0.15), around = PostMaterials.bounds})
    self:frame({
        hint = 'The scanlines darken the right side in soft lines and its corners after the tone mapping. The posterize rounds the colors of the screen to a few even steps, which the dither breaks into a fine noise, and the left side keeps the smooth colors of the camera.',
        controls = {
            ui.formField{label = 'Scanlines, display', ui.stepper{id = 'scanlines', items = PostMaterials.switches, selected = 'on', wrap = true, onChange = function(event) self:choose('scanlines', event.selected == 'on') end}},
            ui.formField{label = 'Scanline strength', ui.slider{id = 'strength', min = 0, max = 1, step = 0.05, value = self.settings.strength, showValue = true, onChange = function(event) self:tune('strength', event.value) end}},
            ui.formField{label = 'Scanlines over the view', ui.slider{id = 'lines', min = 40, max = 240, step = 20, value = self.settings.lines, showValue = true, onChange = function(event) self:tune('lines', event.value) end}},
            ui.formField{label = 'Posterize, output', ui.stepper{id = 'posterize', items = PostMaterials.switches, selected = 'on', wrap = true, onChange = function(event) self:choose('posterize', event.selected == 'on') end}},
            ui.formField{label = 'Levels', ui.slider{id = 'levels', min = 2, max = 8, step = 1, value = 5, showValue = true, onChange = function(event) self.posterize:set('levels', event.value) end}},
            ui.toggle{id = 'dither', text = 'Dither', onChange = function(event) self.posterize:set('dither', event.checked and 1 or 0) end},
        },
    })
end

-- The right camera runs the materials that are on, in the order of their stages, and gives the scanlines the settings on screen.
function PostMaterials:applyPost()
    local eye = self:eye()
    local post = eye.post
    post.effects = {}
    post.scanlines = nil
    if self.chosen.scanlines then
        post.effects[#post.effects + 1] = 'scanlines'
        post.scanlines = {strength = self.settings.strength, lines = self.settings.lines}
    end
    if self.chosen.posterize then
        post.effects[#post.effects + 1] = 'colorSteps'
    end
    eye.post = post
    local words = {}
    for index, effect in ipairs(post.effects) do
        words[index] = PostMaterials.words[effect]
    end
    self:setLabels('Without', #words > 0 and 'With ' .. table.concat(words, ' and ') or 'With none')
end

function PostMaterials:choose(name, on)
    self.chosen[name] = on
    self:applyPost()
end

function PostMaterials:tune(key, value)
    self.settings[key] = value
    self:applyPost()
end

-- The card follows the materials that are on and their values, written again only when a value it shows changes.
function PostMaterials:showCode()
    local effects, settings = {}, ''
    if self.chosen.scanlines then
        effects[#effects + 1] = "'scanlines'"
        settings = string.format(', scanlines = {strength = %.2f, lines = %d}', self.settings.strength, self.settings.lines)
    end
    if self.chosen.posterize then
        effects[#effects + 1] = "'colorSteps'"
    end
    local lines = {
        "local scanlines = graphics3d.newPostMaterial(assets.shader('shaders/post-scanlines.shader'), {stage = 'display'})",
        string.format("local posterize = graphics3d.newPostMaterial(assets.shader('shaders/post-posterize.shader'), {stage = 'output', levels = %d, dither = %d})", self.posterize:get('levels'), self.posterize:get('dither')),
        "graphics3d.addPostEffect('scanlines', scanlines, {owner = self})",
        "graphics3d.addPostEffect('colorSteps', posterize, {owner = self})",
        string.format('camera.post = {effects = {%s}%s}', table.concat(effects, ', '), settings),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function PostMaterials:update(dt)
    PostMaterials.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Scanlines %s, posterize %s with %d levels, passes %d', self.chosen.scanlines and 'on' or 'off', self.chosen.posterize and 'on' or 'off', self.posterize:get('levels'), rendering.passes or 0))
end

return PostMaterials
