-- Engraving from a material graph: a teapot, a ball and a ring on the plinth, as the camera sees them on the left of a line that the person drags and as an old engraving on the right. The post material comes from the nodes of `content/shaders/engraving.materialgraph`, which the build compiles: they cut lines of ink across the view that grow wider where the image is darker, on a sheet of paper. The controls set the values that the graph offers as its parameters.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local WipeStage = require('categories.graphics-3d.wipe-stage')

local GraphEngraving = haylen.class('GraphEngraving', WipeStage)

GraphEngraving.bounds = m.box3d({-1.3, 0, -0.6}, {1.3, 1.0, 0.6})
GraphEngraving.yaw = math.rad(-18)
GraphEngraving.pitch = math.rad(20)

-- The colors of the ink and the paper of each print, by the id of the stepper.
GraphEngraving.prints = {
    sepia = {ink = '#FF3A2415', paper = '#FFF3E3C3'},
    blueprint = {ink = '#FF16407A', paper = '#FFE4F0FA'},
    night = {ink = '#FF10131C', paper = '#FFFFC93C'},
}
GraphEngraving.items = {{id = 'sepia', text = 'Sepia'}, {id = 'blueprint', text = 'Blue'}, {id = 'night', text = 'Night'}}

function GraphEngraving:enter()
    self:look({bounds = GraphEngraving.bounds, yaw = GraphEngraving.yaw, pitch = GraphEngraving.pitch})
    self:ground()
    local world = self:renderWorld()
    local teapot = graphics3d.primitives.teapot({size = 0.5, segments = 32})
    world:add({mesh = graphics3d.newMesh(teapot), materials = {self:material('body')}, transform = m.compose(m.vec3(-0.7, -teapot.box.min.y, 0))})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.3, widthSegments = 64, heightSegments = 32})), materials = {self:material('accent')}, transform = m.compose(m.vec3(0.25, 0.3, 0.2))})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.torus({radius = 0.27, tube = 0.09, radialSegments = 32, tubularSegments = 96})), materials = {self:material('good')}, transform = m.compose(m.vec3(0.9, 0.36, -0.15), m.fromAxisAngle(m.up(), math.rad(25)) * m.fromAxisAngle(m.right(), math.rad(90)))})

    self.values = {print = 'sepia', line_count = 70, strength = 1}
    self.engraving = graphics3d.newPostMaterial(assets.shader('shaders/engraving.shader'), {stage = 'output'})
    graphics3d.addPostEffect('engraving', self.engraving, {owner = self})
    self:apply()
    WipeStage.changePost(self:eye(), {effects = {'engraving'}})

    self:setLabels('Camera', 'Engraving')
    self:frame({
        hint = 'The nodes of the graph read how bright each pixel is and cut lines of ink that grow wider in the shadows, so the light of the scene shows as the width of the lines.',
        controls = {
            ui.formField{label = 'Print', ui.stepper{id = 'print', items = GraphEngraving.items, selected = 'sepia', loop = true, onChange = function(event) self:choose('print', event.selected) end}},
            ui.formField{label = 'Lines over the view', ui.slider{id = 'lines', min = 20, max = 140, step = 10, value = self.values.line_count, showValue = true, onChange = function(event) self:choose('line_count', event.value) end}},
            ui.formField{label = 'Strength', ui.slider{id = 'strength', min = 0, max = 1, step = 0.05, value = self.values.strength, showValue = true, onChange = function(event) self:choose('strength', event.value) end}},
        },
    })
end

function GraphEngraving:choose(key, value)
    self.values[key] = value
    self:apply()
end

-- Writes the values on screen into the parameters of the graph and into the card.
function GraphEngraving:apply()
    local values = self.values
    local colors = GraphEngraving.prints[values.print]
    self.engraving:set('ink_color', m.color(colors.ink))
    self.engraving:set('paper_color', m.color(colors.paper))
    self.engraving:set('line_count', values.line_count)
    self.engraving:set('strength', values.strength)
    self:setCode(string.format([[
-- The build compiles content/shaders/engraving.materialgraph.
local engraving = graphics3d.newPostMaterial(assets.shader('shaders/engraving.shader'), {stage = 'output'})
engraving:set('ink_color', m.color('%s'))
engraving:set('paper_color', m.color('%s'))
engraving:set('line_count', %d)
engraving:set('strength', %.2f)
graphics3d.addPostEffect('engraving', engraving, {owner = self})
camera.post = {effects = {'engraving'}}]], colors.ink, colors.paper, values.line_count, values.strength))
end

function GraphEngraving:update(dt)
    GraphEngraving.super.update(self, dt)
    self:status(string.format('%d lines over the view, strength %.2f', self.values.line_count, self.values.strength))
end

return GraphEngraving
