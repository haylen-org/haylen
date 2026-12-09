-- Shadow filters: four stands side by side, each a post and a plank that leans from the floor up over it, under a spot light of its own that filters its shadows with "pcf", "pcss", "vsm" and "evsm" from left to right, with the size of the source of the light, the blur of the variance filters and a sun that takes each filter in turn.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local ShadowFilters = haylen.class('ShadowFilters', Test)

local kFilters = {'pcf', 'pcss', 'vsm', 'evsm'}
local kSources = {{id = '0.02', text = 'Small source'}, {id = '0.1', text = 'Medium source'}, {id = '0.25', text = 'Large source'}}
local kBlurs = {{id = '0', text = 'No blur'}, {id = '2', text = '2 texels'}, {id = '4', text = '4 texels'}, {id = '8', text = '8 texels'}}
local kSuns = {{id = 'off', text = 'No sun'}, {id = 'pcf', text = 'PCF'}, {id = 'pcss', text = 'PCSS'}, {id = 'vsm', text = 'VSM'}, {id = 'evsm', text = 'EVSM'}}

local kCode = [[
world:addLight({type = 'spot', intensity = 40, range = 8,
    position = m.vec3(-0.3, 3.2, 0.2), castsShadows = true,
    shadowFilter = 'pcss', sourceRadius = 0.1})
world:addLight({type = 'spot', intensity = 40, range = 8,
    position = m.vec3(2.7, 3.2, 0.2), castsShadows = true,
    shadowFilter = 'vsm', shadowBlur = 2})]]

function ShadowFilters:enter()
    self.world = graphics3d.newRenderWorld()
    local floor = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})
    local wood = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.5, b = 0.3, a = 1}, roughness = 0.7})
    local red = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.18, b = 0.16, a = 1}, roughness = 0.4})
    local box = shapes.box(1)
    local sphere = shapes.sphere(0.2)
    self.world:add({mesh = shapes.floor(24), materials = {floor}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.2})
    self.spots = {}
    for index, filter in ipairs(kFilters) do
        local x = (index - 2.5) * 3
        -- The plank touches the floor at its front end, so its shadow starts sharp there and softens as it rises toward the back.
        self.world:add({mesh = box, materials = {wood}, transform = m.compose({x, 0.55, 0.2}, m.fromAxisAngle(m.vec3(1, 0, 0), 0.5), {0.5, 0.06, 2.2})})
        self.world:add({mesh = box, materials = {wood}, transform = m.compose({x - 0.6, 0.6, -0.6}, m.fromAxisAngle(m.up(), 0), {0.12, 1.2, 0.12})})
        self.world:add({mesh = sphere, materials = {red}, transform = m.compose({x + 0.6, 1.3, -1.5})})
        -- The spot shines from the right of its stand down toward the left, so every shadow falls on the open floor beside what casts it, where the camera sees it, and its narrow cone keeps to its own stand.
        self.spots[index] = self.world:addLight({type = 'spot', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 40, range = 8, position = m.vec3(x + 1.2, 3.2, 0.2), direction = m.vec3(-1.8, -3.2, -0.2), innerConeAngle = 0.25, outerConeAngle = 0.45, castsShadows = true, shadowFilter = filter, sourceRadius = 0.1})
    end
    self.sun = self.world:addLight({type = 'directional', color = {r = 1, g = 0.96, b = 0.88, a = 1}, intensity = 1.5, direction = m.vec3(-1, -2, -0.6), castsShadows = true, shadowCascades = 2, sourceAngle = 0.05, visible = false})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 4.6, 6.2), clearColor = Test.stageColor})
    self.eye:lookAt(m.vec3(0, 0.2, -0.2))
    self:frame({
        hint = 'From left to right the filters are PCF, PCSS, VSM and EVSM. Each spot shines from the right, so the shadows fall on the floor to the left of what casts them: the shadow of each plank starts sharp where it meets the floor, and the soft filters blur it more the higher the plank rises.',
        code = kCode,
        controls = {
            ui.formField{label = 'Source', ui.stepper{id = 'source', items = kSources, selected = '0.1', onChange = function(event) self:setSource(tonumber(event.value)) end}},
            ui.formField{label = 'Blur', ui.stepper{id = 'blur', items = kBlurs, selected = '2', onChange = function(event) self:setBlur(tonumber(event.value)) end}},
            ui.formField{label = 'Sun', ui.stepper{id = 'sun', items = kSuns, selected = 'off', wrap = true, onChange = function(event) self:setSun(event.value) end}},
        },
        focus = 'source',
    })
end

-- The radius of the source of the spots, and the angle of the sun, which grows with it.
function ShadowFilters:setSource(radius)
    for _, spot in ipairs(self.spots) do
        spot.sourceRadius = radius
    end
    self.sun.sourceAngle = radius * 0.5
end

function ShadowFilters:setBlur(texels)
    for _, spot in ipairs(self.spots) do
        spot.shadowBlur = texels
    end
    self.sun.shadowBlur = texels
end

function ShadowFilters:setSun(value)
    self.sun.visible = value ~= 'off'
    if value ~= 'off' then
        self.sun.shadowFilter = value
    end
end

function ShadowFilters:update(dt)
    ShadowFilters.super.update(self, dt)
    local rendering = debugging.stats().rendering
    self:status(string.format('Filters PCF, PCSS, VSM, EVSM, shadow tiles drawn %d, kept %d', rendering.shadowTiles3D or 0, rendering.shadowTilesCached3D or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function ShadowFilters:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return ShadowFilters
