-- Stylized effects: a ball, a ring, a crate, a lamp and a small moon that circles over them, as the camera sees them on the left of a line that the person drags and in the look that the person picks on the right: a drawing on paper, a cartoon, pixels, the tube of an old screen, two prints, a terminal, two old films, a broken signal, a dream, a kaleidoscope and a blur. Every look is a list of built-in effects of the post chain of the camera with their options, which the code card shows as the test runs them.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local WipeStage = require('categories.graphics-3d.wipe-stage')

local StylizedEffects = haylen.class('StylizedEffects', WipeStage)

StylizedEffects.bounds = m.box3d({-1.3, 0, -0.6}, {1.3, 1.25, 0.6})
StylizedEffects.yaw = math.rad(-18)
StylizedEffects.pitch = math.rad(20)

-- The circle of the moon over the solids: its height and its radii in meters, and the seconds of one turn.
StylizedEffects.moonHeight = 1.12
StylizedEffects.moonReach = m.vec2(1.1, 0.4)
StylizedEffects.moonSeconds = 5

-- Each look by the source of its post chain, which the camera takes and the code card shows.
StylizedEffects.looks = {
    {id = 'drawing', text = 'Drawing', post = "{effects = {'edgeLines'}, edgeLines = {color = '#FF22304A', background = '#FFF6F1E3', width = 1.5}}"},
    {id = 'cartoon', text = 'Cartoon', post = "{effects = {'edgeLines', 'posterize'}, edgeLines = {width = 2}, posterize = {levels = 6, dither = 'none'}}"},
    {id = 'pixels', text = 'Pixels', post = "{effects = {'pixelation'}, pixelation = {size = 6, depthEdge = 0.5, normalEdge = 0.4}}"},
    {id = 'tube', text = 'Old screen', post = "{effects = {'pixelation', 'posterize', 'crt'}, pixelation = {size = 3}, posterize = {levels = 8, size = 3}, crt = {lineHeight = 3, curvature = 0.08}}"},
    {id = 'print', text = 'Color print', post = "{effects = {'halftone'}, halftone = {size = 6}}"},
    {id = 'newspaper', text = 'Newspaper', post = "{effects = {'halftone'}, halftone = {mode = 'dots', size = 5, angle = 0.785}}"},
    {id = 'terminal', text = 'Terminal', post = "{effects = {'ascii'}, ascii = {size = 12, colored = false, ink = '#FF6CFF8A', paper = '#FF06140A'}}"},
    {id = 'sepia', text = 'Old photograph', post = "{effects = {'colorLook'}, colorLook = {look = 'sepia', strength = 0.9}}"},
    {id = 'film', text = 'Early color film', post = "{effects = {'colorLook'}, colorLook = {look = 'twoStrip'}}"},
    {id = 'signal', text = 'Broken signal', post = "{effects = {'glitch'}, glitch = {strength = 0.6, rate = 8}}"},
    {id = 'dream', text = 'Dream', post = "{effects = {'afterimage', 'colorLook'}, afterimage = {persistence = 1.5}, colorLook = {fade = '#26FFE9F4'}}"},
    {id = 'kaleidoscope', text = 'Kaleidoscope', post = "{effects = {'mirror'}, mirror = {mode = 'kaleidoscope', wedges = 10}}"},
    {id = 'blur', text = 'Blur', post = "{effects = {'blur'}, blur = {radius = 10}}"},
    {id = 'painting', text = 'Smooth painting', post = "{effects = {'blur'}, blur = {mode = 'bilateral', radius = 8, tolerance = 0.2}}"},
}

function StylizedEffects:enter()
    self:look({bounds = StylizedEffects.bounds, yaw = StylizedEffects.yaw, pitch = StylizedEffects.pitch})
    self:ground()
    local primitives = graphics3d.primitives
    local world = self:renderWorld()
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.4, widthSegments = 64, heightSegments = 32})), materials = {self:material('body')}, transform = m.compose({-0.75, 0.4, 0})})
    world:add({mesh = graphics3d.newMesh(primitives.torus({radius = 0.3, tube = 0.1, radialSegments = 32, tubularSegments = 96})), materials = {self:material('accent')}, transform = m.compose({0.15, 0.4, 0.1}, m.fromAxisAngle(m.up(), math.rad(-30)) * m.fromAxisAngle(m.right(), math.rad(90)))})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.5, 0.5, 0.5), radius = 0.04, segments = 4})), materials = {self:material('wood')}, transform = m.compose({0.9, 0.25, -0.15}, m.fromAxisAngle(m.up(), math.rad(20)))})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.1, widthSegments = 32, heightSegments = 16})), materials = {self:material('good', {emissive = 8})}, transform = m.compose({0.9, 0.6, -0.15}), castsShadows = false})
    self.moon = world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.08, widthSegments = 32, heightSegments = 16})), materials = {self:material('bad')}})
    self.time = 0
    self.moving = true
    self:placeMoon()

    local items = {}
    for index, look in ipairs(StylizedEffects.looks) do
        items[index] = {id = look.id, text = look.text}
    end
    self:pick('drawing')
    self:frame({
        hint = 'Each look is a list of effects that the camera runs in order on its finished image, so the same scene turns into a drawing, a print or an old screen without a change of its materials.',
        controls = {
            ui.formField{label = 'Look', ui.stepper{id = 'look', items = items, selected = 'drawing', loop = true, onChange = function(event) self:pick(event.selected) end}},
            ui.toggle{id = 'moving', text = 'Moon moves', checked = true, onChange = function(event) self.moving = event.checked end},
        },
    })
end

-- Gives the camera on the right the chain of a look and keeps the tone mapping of the stage.
function StylizedEffects:pick(id)
    for _, look in ipairs(StylizedEffects.looks) do
        if look.id == id then
            self.picked = look
        end
    end
    local eye = self:eye()
    local post = load('return ' .. self.picked.post, 'look', 't')()
    post.toneMapping = eye.post.toneMapping
    eye.post = post
    self:setLabels('Without', self.picked.text)
    self:setCode('camera.post = ' .. self.picked.post:gsub('}, (%a+) = {', '},\n    %1 = {'))
end

function StylizedEffects:placeMoon()
    local turn = self.time / StylizedEffects.moonSeconds * 2 * math.pi
    self.moon.transform = m.compose({math.cos(turn) * StylizedEffects.moonReach.x, StylizedEffects.moonHeight, math.sin(turn) * StylizedEffects.moonReach.y})
end

function StylizedEffects:update(dt)
    StylizedEffects.super.update(self, dt)
    if self.moving then
        self.time = self.time + dt
        self:placeMoon()
    end
    self:status(string.format('%s through %s, passes %d', self.picked.text, table.concat(self:eye().post.effects, ', '), debugging.stats().rendering.passes or 0))
end

return StylizedEffects
