-- Shadow atlas: a hundred spot lights in a grid cast the shadows of the posts under them from tiles of one atlas, whose sides follow how much of the screen each light covers, and which the atlas keeps while nothing changes, with a post that bobs or every spot that sways, and the tiles that the frame drew and kept.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local ShadowAtlas = haylen.class('ShadowAtlas', Test)

local kGrid = 10
local kSpacing = 1.6
local kMotions = {{id = 'still', text = 'Still'}, {id = 'post', text = 'One post bobs'}, {id = 'spots', text = 'Every spot sways'}}

local kCode = [[
for index = 0, 99 do
    local position = m.vec3(index % 10 * 1.6, 2.4, math.floor(index / 10) * 1.6)
    world:addLight({type = 'spot', intensity = 12, range = 3, position = position,
        outerConeAngle = 0.6, castsShadows = true})
end
local kept = debug.stats().rendering.shadowTilesCached3D]]

function ShadowAtlas:enter()
    self.time = 0
    self.motion = 'still'
    self.world = graphics3d.newRenderWorld()
    local floor = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.9})
    local post = graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.5, b = 0.8, a = 1}, roughness = 0.6})
    local box = shapes.box(0.3)
    self.world:add({mesh = shapes.floor(24), materials = {floor}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.28, b = 0.2, a = 1}, intensity = 0.15})
    self.posts = {}
    self.spots = {}
    for row = 1, kGrid do
        for column = 1, kGrid do
            local x, z = (column - 5.5) * kSpacing, (row - 5.5) * kSpacing
            local hue = (row + column) % 3
            local color = {r = hue == 0 and 1 or 0.7, g = hue == 1 and 1 or 0.75, b = hue == 2 and 1 or 0.6, a = 1}
            self.posts[#self.posts + 1] = self.world:add({mesh = box, materials = {post}, transform = m.compose({x + 0.2, 0.5, z})})
            self.spots[#self.spots + 1] = self.world:addLight({type = 'spot', color = color, intensity = 12, range = 3, position = m.vec3(x, 2.4, z), innerConeAngle = 0.3, outerConeAngle = 0.6, castsShadows = true})
        end
    end
    self.eye = graphics3d.newCamera({position = m.vec3(0, 11, 10), clearColor = Test.stageColor})
    self.eye:lookAt(m.vec3(0, 0, 0))
    self:frame({
        hint = 'Each post casts the shadow of the spot above it, the shadows of the near spots hold more detail than the far ones, and while nothing moves the frame keeps every tile and draws none.',
        code = kCode,
        controls = {
            ui.formField{label = 'Motion', ui.stepper{id = 'motion', items = kMotions, selected = 'still', wrap = true, onChange = function(event) self:setMotion(event.value) end}},
        },
        focus = 'motion',
    })
end

-- A change of motion puts the post and the spots back where they stand still.
function ShadowAtlas:setMotion(value)
    self.motion = value
    self.time = 0
    self:place()
end

function ShadowAtlas:place()
    local first = self.posts[1]
    local x, z = (1 - 5.5) * kSpacing, (1 - 5.5) * kSpacing
    local lift = self.motion == 'post' and math.sin(self.time * 3) * 0.3 or 0
    first.transform = m.compose({x + 0.2, 0.5 + lift, z})
    local sway = self.motion == 'spots' and math.sin(self.time * 2) * 0.3 or 0
    for index, spot in ipairs(self.spots) do
        local column, row = (index - 1) % kGrid + 1, (index - 1) // kGrid + 1
        spot.position = m.vec3((column - 5.5) * kSpacing + sway, 2.4, (row - 5.5) * kSpacing)
    end
end

function ShadowAtlas:update(dt)
    ShadowAtlas.super.update(self, dt)
    if self.motion ~= 'still' then
        self.time = self.time + dt
        self:place()
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Spots %d, shadow tiles drawn %d, kept %d', #self.spots, rendering.shadowTiles3D or 0, rendering.shadowTilesCached3D or 0))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function ShadowAtlas:render()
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

return ShadowAtlas
