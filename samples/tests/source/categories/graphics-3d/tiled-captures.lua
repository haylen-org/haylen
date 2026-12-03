-- Tiled captures: a garden of stones, posts and glowing lanterns under a low sun, captured at twice or four times the size of the view, in tiles that the device picks or in tiles of 512 or 256 pixels, whose middle shows at the pixels of the capture with the count of its tiles and what the capture changed.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local TiledCaptures = haylen.class('TiledCaptures', Test)

local kSizes = {{id = '2', text = 'Twice the view'}, {id = '4', text = 'Four times the view'}}
local kTiles = {{id = '0', text = 'Tiles of the device'}, {id = '512', text = 'Tiles of 512'}, {id = '256', text = 'Tiles of 256'}}

local kCode = [[
local shot = graphics3d.capture(world, camera, {width = 7680, height = 4320, tileSize = 512}):await()
print(shot.tiles .. ' tiles')
for _, change in ipairs(shot.changes) do print(change) end
local detail = graphics.newTexture(shot.image:crop({x, y, width, height}))]]

function TiledCaptures:enter()
    self.scale = 2
    self.tileSize = 0
    self.world = graphics3d.newRenderWorld()
    local moss = graphics3d.newMaterial({baseColor = {r = 0.36, g = 0.46, b = 0.3, a = 1}, roughness = 0.9})
    local stone = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.8})
    local wood = graphics3d.newMaterial({baseColor = {r = 0.5, g = 0.34, b = 0.22, a = 1}, roughness = 0.7})
    local lantern = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.7, b = 0.35, a = 1}, emissiveStrength = 20})
    self.world:add({mesh = shapes.floor(16), materials = {moss}})
    local post = shapes.box(1)
    local rock = shapes.sphere(0.4)
    for index = 0, 6 do
        local x = -3 + index
        self.world:add({mesh = post, materials = {wood}, transform = m.compose({x, 0.6, -1.5}, m.fromAxisAngle(m.up(), index * 0.4), {0.12, 1.2, 0.12})})
        self.world:add({mesh = post, materials = {lantern}, transform = m.compose({x, 1.3, -1.5}, nil, {0.16, 0.16, 0.16})})
        self.world:add({mesh = rock, materials = {stone}, transform = m.compose({x + 0.5, 0.25, 0.2 + (index % 2) * 0.6}, nil, {1, 0.6, 1})})
    end
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.95, a = 1}, groundColor = {r = 0.3, g = 0.28, b = 0.2, a = 1}, intensity = 0.7})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.85, b = 0.65, a = 1}, intensity = 3, direction = m.vec3(-0.6, -0.4, -0.5), castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 1.8, 4.2), clearColor = {r = 0.55, g = 0.68, b = 0.9, a = 1}, effects = {'ambientOcclusion'}, antialiasing = 'smaa', postEffects = {'bloom'}, autoExposure = {}})
    self.eye:lookAt(m.vec3(0, 0.5, -1))
    self:frame({
        hint = 'The test captures the garden once as it opens, and Capture draws it again at twice or four times the size of the view in tiles, each with a guard band that its ambient occlusion, its antialiasing and its bloom read, and joins them without a seam. The middle of the capture shows over the view at its own pixels, so the stones and the lanterns come out sharper than the view draws them, and the status tells the tiles and what the capture changed, such as the exposure that holds in every tile.',
        code = kCode,
        controls = {
            ui.formField{label = 'Size', ui.stepper{id = 'size', items = kSizes, selected = '2', onChange = function(event) self.scale = tonumber(event.value) end}},
            ui.formField{label = 'Tiles', ui.stepper{id = 'tiles', items = kTiles, selected = '0', onChange = function(event) self.tileSize = tonumber(event.value) end}},
            ui.button{id = 'capture', text = 'Capture', variant = 'primary', onClick = function() self:capture() end},
        },
        focus = 'size',
    })
end

-- The capture draws over the next frames while the view keeps drawing, and its middle comes back as a texture at the pixels of the capture.
function TiledCaptures:capture()
    local stage = self.stage
    if not stage or self.capturing then
        return
    end
    self.capturing = true
    local width = math.min(16384, math.floor(stage.width * viewport.pixelsPerUnit() * self.scale))
    local height = math.min(16384, math.floor(stage.height * viewport.pixelsPerUnit() * self.scale))
    self:status(string.format('Capturing %d by %d pixels', width, height))
    self:spawn(function()
        local shot, failure = graphics3d.capture(self.world, self.eye, {width = width, height = height, tileSize = self.tileSize, owner = self}):await()
        self.capturing = false
        if not shot then
            self:status('The capture failed: ' .. failure)
            return
        end
        local detailWidth = math.floor(width / self.scale)
        local detailHeight = math.floor(height / self.scale)
        local area = {math.floor((width - detailWidth) / 2), math.floor((height - detailHeight) / 2), detailWidth, detailHeight}
        self.detail = graphics.newTexture(shot.image:crop(area), {filter = 'linear'})
        for _, change in ipairs(shot.changes) do
            print('Change: ' .. change)
        end
        self:status(string.format('Captured %d by %d pixels in %d tiles, %d changes', shot.image.width, shot.image.height, shot.tiles, #shot.changes))
    end)
end

-- The test captures the garden once as soon as the play area has its place, and again at every press of Capture.
function TiledCaptures:update(dt)
    TiledCaptures.super.update(self, dt)
    if self.stage and not self.started then
        self.started = true
        self:capture()
    end
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area, and the middle of the last capture covers its right half.
function TiledCaptures:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
    if self.detail then
        graphics2d.beginScreen({order = 1})
        graphics2d.draw(self.detail, stage.x + stage.width / 2, stage.y, {width = stage.width / 2, height = stage.height / 2, pivotX = 0, pivotY = 0})
    end
end

return TiledCaptures
