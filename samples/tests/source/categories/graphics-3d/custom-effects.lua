-- Effects of the app: a ball, a ring, a crate and glowing lamps that stand deeper and deeper on the plinth, seen without post materials on the left of a line that the person drags and with them on the right. Two shaders of the test project run on the image of the right camera: a glow at the stage of the lens, which keeps the light above a threshold on an image of a quarter of the size, spreads it in a second pass and adds it to the view in a third, and a depth fog at the stage of the display, which reads the depth and the normals of the view, mixes a haze into each surface by its distance and whitens the tops that face up with a frost. The person picks the effects, sets the threshold and the strength of the glow and the density, the start and the frost of the fog, and lets a tween pulse the strength of the glow, since every value of a post material is a field that tweens animate. The code card shows the calls with the values on screen.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local WipeStage = require('categories.graphics-3d.wipe-stage')

local CustomEffects = haylen.class('CustomEffects', WipeStage)

CustomEffects.bounds = m.box3d({-1.3, 0, -1.7}, {1.3, 1.2, 0.7})
CustomEffects.yaw = math.rad(-24)
CustomEffects.pitch = math.rad(22)

-- The middle of the crate, which stands far behind the ball under the line, so the line cuts through both and the fog shows on the one and hardly on the other.
CustomEffects.crate = m.vec3(0.45, 0.275, -1.3)

-- The effects that the stepper picks, each with the names of the post effects that the right camera runs.
CustomEffects.choices = {
    {id = 'both', text = 'Glow and fog', effects = {'glow', 'fog'}},
    {id = 'glow', text = 'Glow', effects = {'glow'}},
    {id = 'fog', text = 'Fog', effects = {'fog'}},
    {id = 'none', text = 'None', effects = {}},
}

-- The haze of the fog, a blue darker than the plinth, so what it hazes keeps its shape, and the seconds of one half of a pulse of the glow.
CustomEffects.fogColor = '#9DB3CC'
CustomEffects.pulseSeconds = 0.9

function CustomEffects:enter()
    self:look({bounds = CustomEffects.bounds, yaw = CustomEffects.yaw, pitch = CustomEffects.pitch})
    self:ground()
    local world = self:renderWorld()
    local lamp = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.09, widthSegments = 32, heightSegments = 16}))
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.03, bottomRadius = 0.04, height = 1, radialSegments = 24}))
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.35, widthSegments = 64, heightSegments = 32})), materials = {self:material('body')}, transform = m.compose({-0.2, 0.35, 0.3})})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.torus({radius = 0.3, tube = 0.1, radialSegments = 32, tubularSegments = 96})), materials = {self:material('accent')}, transform = m.compose({-0.95, 0.4, -0.05}, m.fromAxisAngle(m.up(), math.rad(-30)) * m.fromAxisAngle(m.right(), math.rad(90)))})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.55, 0.55, 0.55), radius = 0.04})), materials = {self:material('wood')}, transform = m.compose(CustomEffects.crate, m.fromAxisAngle(m.vec3(0, 1, 0), math.rad(20)))})
    for _, place in ipairs({m.vec3(0.95, 0, 0.4), m.vec3(0.95, 0, -0.6), m.vec3(0.95, 0, -1.5)}) do
        world:add({mesh = post, materials = {self:material('metal')}, transform = m.compose({place.x, 0.5, place.z})})
        world:add({mesh = lamp, materials = {self:material('good', {emissive = 8})}, transform = m.compose({place.x, 1.08, place.z}), castsShadows = false})
    end

    self.glow = graphics3d.newPostMaterial(assets.shader('shaders/post-glow.shader'), {stage = 'lens', passes = {{features = {'bright'}, scale = 4}, {features = {'blur'}, scale = 4}, {}}, threshold = 1, strength = 0.6})
    self.fog = graphics3d.newPostMaterial(assets.shader('shaders/post-fog.shader'), {stage = 'display', color = CustomEffects.fogColor, density = 0.5, start = 3.5, frost = 0.25})
    graphics3d.addPostEffect('glow', self.glow, {owner = self})
    graphics3d.addPostEffect('fog', self.fog, {owner = self})
    self.choice = CustomEffects.choices[1]
    self.strength = 0.6
    self:applyPost()

    self:label({text = 'Lamps', at = m.vec3(0.95, 1.08, 0.4), around = m.box3d({0.86, 0.95, -1.6}, {1.04, 1.2, 0.5})})
    self:label({text = 'Far crate', at = CustomEffects.crate + m.vec3(0, 0.275, 0), around = m.box3d(CustomEffects.crate - m.vec3(0.36, 0.275, 0.36), CustomEffects.crate + m.vec3(0.36, 0.275, 0.36)), side = 'above'})
    local stepperItems = {}
    for _, choice in ipairs(CustomEffects.choices) do
        stepperItems[#stepperItems + 1] = {id = choice.id, text = choice.text}
    end
    self:showCode()
    self:frame({
        hint = 'The glow spreads the light of the lamps around them through two passes on a small image, and the fog hazes the crate at the back more than the ball in front and whitens the tops of the ball and the plinth from the normals of the view, while the left side keeps the image of the camera.',
        controls = {
            ui.formField{label = 'Effects', ui.stepper{id = 'effects', items = stepperItems, selected = self.choice.id, wrap = true, onChange = function(event) self:choose(event.selected) end}},
            ui.formField{label = 'Glow threshold', ui.slider{id = 'threshold', min = 0.2, max = 4, step = 0.1, value = 1, showValue = true, onChange = function(event) self.glow.threshold = event.value end}},
            ui.formField{label = 'Glow strength', ui.slider{id = 'strength', min = 0, max = 2, step = 0.05, value = self.strength, showValue = true, onChange = function(event) self:setStrength(event.value) end}},
            ui.toggle{id = 'pulse', text = 'Pulse the glow', onChange = function(event) self:setPulse(event.checked) end},
            ui.formField{label = 'Fog density', ui.slider{id = 'density', min = 0, max = 2, step = 0.05, value = 0.5, showValue = true, onChange = function(event) self.fog.density = event.value end}},
            ui.formField{label = 'Fog start, meters', ui.slider{id = 'start', min = 0, max = 5, step = 0.1, value = 3.5, showValue = true, onChange = function(event) self.fog.start = event.value end}},
            ui.formField{label = 'Frost', ui.slider{id = 'frost', min = 0, max = 1, step = 0.05, value = 0.25, showValue = true, onChange = function(event) self.fog.frost = event.value end}},
        },
    })
end

-- The right camera runs the effects of the choice, in the order of their stages.
function CustomEffects:applyPost()
    local eye = self:eye()
    local post = eye.post
    post.effects = self.choice.effects
    eye.post = post
    self:setLabels('Without', #post.effects > 0 and 'With ' .. self.choice.text:lower() or 'With none')
end

function CustomEffects:choose(id)
    for _, choice in ipairs(CustomEffects.choices) do
        if choice.id == id then
            self.choice = choice
        end
    end
    self:applyPost()
end

-- The slider sets the strength that the glow keeps, and a pulse that runs starts again from it.
function CustomEffects:setStrength(value)
    self.strength = value
    self.glow.strength = value
    if self.pulse then
        self:setPulse(true)
    end
end

-- A pulse is a tween that takes the strength of the glow down to nothing and back for ever, and stopping it gives the glow the strength of the slider again.
function CustomEffects:setPulse(on)
    if self.pulse then
        self.pulse:cancel()
        self.pulse = nil
    end
    self.glow.strength = self.strength
    if on then
        self.pulse = tween.to(self.glow, CustomEffects.pulseSeconds, {strength = 0}, {ease = 'sineInOut', loopMode = 'pingPong', repeatCount = -1, owner = self})
    end
end

-- The card follows the effects that are on and their values, written again only when a value it shows changes.
function CustomEffects:showCode()
    local effects = {}
    for _, name in ipairs(self.choice.effects) do
        effects[#effects + 1] = string.format("'%s'", name)
    end
    local lines = {
        string.format("local glow = graphics3d.newPostMaterial(assets.shader('shaders/post-glow.shader'), {stage = 'lens', passes = {{features = {'bright'}, scale = 4}, {features = {'blur'}, scale = 4}, {}}, threshold = %.1f, strength = %.2f})", self.glow.threshold, self.strength),
        string.format("local fog = graphics3d.newPostMaterial(assets.shader('shaders/post-fog.shader'), {stage = 'display', color = '%s', density = %.2f, start = %.1f, frost = %.2f})", CustomEffects.fogColor, self.fog.density, self.fog.start, self.fog.frost),
        "graphics3d.addPostEffect('glow', glow, {owner = self})",
        "graphics3d.addPostEffect('fog', fog, {owner = self})",
        string.format('camera.post = {effects = {%s}}', table.concat(effects, ', ')),
    }
    if self.pulse then
        lines[#lines + 1] = string.format("tween.to(glow, %.1f, {strength = 0}, {ease = 'sineInOut', loopMode = 'pingPong', repeatCount = -1, owner = self})", CustomEffects.pulseSeconds)
    end
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function CustomEffects:update(dt)
    CustomEffects.super.update(self, dt)
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('%s, glow strength %.2f, passes %d', self.choice.text, self.glow.strength, rendering.passes or 0))
end

return CustomEffects
