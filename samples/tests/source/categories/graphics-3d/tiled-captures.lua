-- Tiled captures: a garden of stones, posts and glowing lanterns under a low sun, captured at twice or four times the size of the view in tiles that the device picks or of 512 or 256 pixels. The person moves the camera and the lone lantern, presses Capture, and taps the view to pick the part of the capture that a loupe shows at the pixels of the capture, beside the frame that marks it on the view, with the count of the tiles and what the capture changed. The code card shows the calls with the values on screen.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local TiledCaptures = haylen.class('TiledCaptures', Stage3D)

TiledCaptures.sizes = {{id = '2', text = 'Twice the view'}, {id = '4', text = 'Four times the view'}}
TiledCaptures.tileSizes = {{id = 'device', text = 'Tiles of the device'}, {id = '512', text = 'Tiles of 512'}, {id = '256', text = 'Tiles of 256'}}

-- The most pixels on a side of a capture, the height of the lone lantern and the part of the garden it stays in.
TiledCaptures.largest = 16384
TiledCaptures.lanternHeight = 1.3
TiledCaptures.lanternBox = m.box3d({-3.5, TiledCaptures.lanternHeight, -2.5}, {3.5, TiledCaptures.lanternHeight, 2.5})

TiledCaptures.code = [[
local shot = graphics3d.captureAsync(world, camera, {width = 3840, height = 2160}):await()
print(shot.tiles .. ' tiles')
for _, change in ipairs(shot.changes) do print(change) end
local loupe = graphics.newTexture(shot.image:crop({x, y, width, height}))]]

function TiledCaptures:enter()
    self:look({bounds = m.box3d({-3.5, 0, -2}, {3.5, 1.5, 1.8})})
    self.scale = 2
    self.tileSize = nil
    self.loupe = {x = 0.5, y = 0.5}
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    local stone = graphics3d.newMaterial({baseColor = {r = 0.62, g = 0.6, b = 0.56, a = 1}, roughness = 0.8})
    local wood = graphics3d.newMaterial({baseColor = {r = 0.5, g = 0.34, b = 0.22, a = 1}, roughness = 0.7})
    local glow = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = {r = 1, g = 0.7, b = 0.35, a = 1}, emissiveStrength = 20})
    self:ground()
    local post = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    local rock = shapes.sphere(0.4)
    for index = 0, 6 do
        local x = -3 + index
        world:add({mesh = post, materials = {wood}, transform = m.compose({x, 0.6, -1.5}, m.fromAxisAngle(m.up(), index * 0.4), {0.12, 1.2, 0.12})})
        world:add({mesh = post, materials = {glow}, transform = m.compose({x, 1.3, -1.5}, nil, {0.16, 0.16, 0.16})})
        world:add({mesh = rock, materials = {stone}, transform = m.compose({x + 0.5, 0.25, 0.2 + (index % 2) * 0.6}, nil, {1, 0.6, 1})})
    end
    self.lanternPoint = m.vec3(-1.2, TiledCaptures.lanternHeight, 1.6)
    self.lanternPost = world:add({mesh = post, materials = {wood}})
    self.lantern = world:add({mesh = post, materials = {glow}})
    self.lanternLight = world:addLight({type = 'point', color = {r = 1, g = 0.7, b = 0.35, a = 1}, intensity = 6, range = 4})
    pane.sun.direction = m.vec3(-0.6, -0.4, -0.5)
    pane.sun.color = {r = 1, g = 0.85, b = 0.65, a = 1}

    local eye = self:eye()
    eye.clear = 'color'
    eye.clearColor = {r = 0.55, g = 0.68, b = 0.9, a = 1}
    eye.effects = {'ambientOcclusion'}
    eye.antialiasing = 'smaa'
    Stage3D.changePost(self:eye(), {effects = {'bloom'}})
    eye.autoExposure = {}

    self:addHandle({id = 'lantern', text = 'Lantern', box = TiledCaptures.lanternBox, color = Test.warm, get = function() return self.lanternPoint end, set = function(point) self.lanternPoint = point end})
    self:frame({
        hint = 'Capture draws the garden again at twice or four times the size of the view in tiles, each with a guard band that its ambient occlusion, its antialiasing and its bloom read, and joins them without a seam. The loupe shows a part of the capture at its own pixels, so the stones and the lanterns come out sharper than the view draws them. The frame on the view marks that part, as the view stood when you captured.',
        act = 'Pick the part that the loupe shows',
        controls = {
            ui.formField{label = 'Size', ui.stepper{id = 'size', items = TiledCaptures.sizes, selected = '2', loop = true, onChange = function(event) self.scale = tonumber(event.selected) end}},
            ui.formField{label = 'Tiles', ui.stepper{id = 'tiles', items = TiledCaptures.tileSizes, selected = 'device', loop = true, onChange = function(event) self.tileSize = tonumber(event.selected) end}},
            ui.button{id = 'capture', text = 'Capture', variant = 'primary', onClick = function() self:capture() end},
        },
    })
end

-- The size in pixels of a capture of the view at the scale that the person picked.
function TiledCaptures:captureSize()
    local stage = self.stage
    local width = math.min(TiledCaptures.largest, math.floor(stage.width * viewport.pixelsPerUnit() * self.scale))
    local height = math.min(TiledCaptures.largest, math.floor(stage.height * viewport.pixelsPerUnit() * self.scale))
    return width, height
end

-- The capture draws over the next frames while the view keeps drawing, and the loupe then shows a part of it.
function TiledCaptures:capture()
    if not self.stage or self.capturing then
        return
    end
    self.capturing = true
    local width, height = self:captureSize()
    self:status(string.format('Capturing %d by %d pixels', width, height))
    haylen.spawn(function()
        local shot, failure = graphics3d.captureAsync(self:renderWorld(), self:eye(), {width = width, height = height, tileSize = self.tileSize, owner = self}):await()
        self.capturing = false
        if not shot then
            self:status('The capture failed: ' .. failure)
            return
        end
        self.shot = shot
        self.shotScale = self.scale
        self:showLoupe()
        self:checkLoupe()
        for _, change in ipairs(shot.changes) do
            self:log('Change: %s', change)
        end
        self:status(string.format('Captured %d by %d pixels in %d %s, %d changes', shot.image.width, shot.image.height, shot.tiles, shot.tiles == 1 and 'tile' or 'tiles', #shot.changes))
    end, {owner = self})
end

-- The loupe takes the part of the capture around the point of the view it shows that fills a quarter of the play area at the pixels of the capture, kept inside the capture, and takes it again when the play area changes its size, so it never stretches.
function TiledCaptures:showLoupe()
    local image = self.shot.image
    local stage = self.stage
    local ppu = viewport.pixelsPerUnit()
    local width = math.min(image.width, math.floor(stage.width / 2 * ppu))
    local height = math.min(image.height, math.floor(stage.height / 2 * ppu))
    local middleX, middleY = self:toCapture(stage.x + self.loupe.x * stage.width, stage.y + self.loupe.y * stage.height)
    local x = math.floor(m.clamp(middleX - width / 2, 0, image.width - width))
    local y = math.floor(m.clamp(middleY - height / 2, 0, image.height - height))
    self.loupeArea = {x = x, y = y, width = width, height = height}
    self.loupeTexture = graphics.newTexture(image:crop({x, y, width, height}), {filter = 'linear'})
    self.loupeStage = {width = self.stage.width, height = self.stage.height}
end

-- The destination whose part under the viewport of the eye is the capture, which draws the whole view of the camera without its viewport.
function TiledCaptures:captureArea()
    local image = self.shot.image
    local part = self:eye().viewport
    local width, height = image.width / part.width, image.height / part.height
    return {x = -part.x * width, y = -part.y * height, width = width, height = height}
end

-- The point of the screen that shows a pixel of the capture, through the eye as it stands, so the frame marks the part of the view that the loupe shows whatever the shapes of the capture and the view.
function TiledCaptures:toScreen(x, y)
    local eye = self:eye()
    local screenX, screenY = eye:project(eye:unproject(x, y, 10, self:captureArea()))
    return screenX, screenY
end

-- The pixel of the capture that shows a point of the screen, the way back of `toScreen`.
function TiledCaptures:toCapture(x, y)
    local eye = self:eye()
    local captureX, captureY = eye:project(eye:unproject(x, y, 10), self:captureArea())
    return captureX, captureY
end

-- The lantern, placed in the capture as its projection of the whole view draws it, lands through the mapping of the loupe where the view draws it, within a pixel, or the frame would mark another part than the loupe shows.
function TiledCaptures:checkLoupe()
    local image = self.shot.image
    local eye = self:eye()
    local device = (eye:projectionMatrix(image.width, image.height) * eye.viewMatrix):apply(self.lanternPoint)
    local mappedX, mappedY = self:toScreen((device.x + 1) / 2 * image.width, (1 - device.y) / 2 * image.height)
    local viewX, viewY = eye:project(self.lanternPoint)
    local apart = math.sqrt((mappedX - viewX) ^ 2 + (mappedY - viewY) ^ 2) * viewport.pixelsPerUnit()
    if apart > 1 then
        error(string.format('The loupe of G3D-019 maps the capture to the view %.1f pixels away from where the view draws the lantern.', apart))
    end
end

-- A tap or the action button picks the part of the capture that the loupe shows, where the ray points in the view.
function TiledCaptures:act(ray)
    local stage = self.stage
    local x, y, depth = self:eye():project(ray:at(10))
    if not stage or depth <= 0 then
        return
    end
    self.loupe = {x = m.clamp((x - stage.x) / stage.width, 0, 1), y = m.clamp((y - stage.y) / stage.height, 0, 1)}
    if self.shot then
        self:showLoupe()
    end
end

-- The card follows the size, the tiles and the part of the loupe, written again only when a value it shows changes.
function TiledCaptures:showCode()
    if not self.stage then
        return
    end
    local width, height = self:captureSize()
    local area = self.loupeArea or {x = 0, y = 0, width = 0, height = 0}
    local lines = {
        string.format('local shot = graphics3d.captureAsync(world, camera, {width = %d, height = %d%s}):await()', width, height, self.tileSize and string.format(', tileSize = %d', self.tileSize) or ''),
        "print(shot.tiles .. ' tiles')",
        'for _, change in ipairs(shot.changes) do print(change) end',
        string.format('local loupe = graphics.newTexture(shot.image:crop({%d, %d, %d, %d}))', area.x, area.y, area.width, area.height),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

-- The test captures the garden once as soon as the play area has its place, and again at every press of Capture.
function TiledCaptures:update(dt)
    TiledCaptures.super.update(self, dt)
    local point = self.lanternPoint
    self.lanternPost.transform = m.compose({point.x, point.y / 2, point.z}, nil, {0.12, point.y, 0.12})
    self.lantern.transform = m.compose({point.x, point.y + 0.08, point.z}, nil, {0.16, 0.16, 0.16})
    self.lanternLight.position = m.vec3(point.x, point.y + 0.08, point.z)
    if self.stage and not self.started then
        self.started = true
        self:capture()
    end
    local shown = self.loupeStage
    if self.shot and self.stage and (shown.width ~= self.stage.width or shown.height ~= self.stage.height) then
        self:showLoupe()
        self:checkLoupe()
    end
    self:showCode()
end

-- The loupe fills a quarter of the play area at the pixels of the capture, in the corner away from the part it shows, which a frame marks on the view.
function TiledCaptures:draw(area)
    local stage = self.stage
    if not self.loupeTexture or not stage then
        return
    end
    local shown = self.loupeArea
    local left, top = self:toScreen(shown.x, shown.y)
    local right, bottom = self:toScreen(shown.x + shown.width, shown.y + shown.height)
    local frame = m.rect2d(left, top, right - left, bottom - top)
    local loupeX = frame.x + frame.width / 2 > stage.x + stage.width / 2 and stage.x or stage.x + stage.width / 2
    local loupeY = frame.y + frame.height / 2 > stage.y + stage.height / 2 and stage.y or stage.y + stage.height / 2
    local loupe = m.rect2d(loupeX, loupeY, stage.width / 2, stage.height / 2)
    graphics2d.draw(self.loupeTexture, loupe.x, loupe.y, {width = loupe.width, height = loupe.height, pivotX = 0, pivotY = 0, layer = 30})
    graphics2d.drawShape({loupe.x, loupe.y, loupe.width, loupe.height}, {kind = 'rectangle', color = '#00000000', borderColor = Test.warm, borderWidth = 3, layer = 31})
    graphics2d.drawShape({frame.x, frame.y, frame.width, frame.height}, {kind = 'rectangle', color = '#00000000', borderColor = Test.warm, borderWidth = 3, layer = 31})
    Test.caption(string.format('Loupe at the pixels of the capture, %d times the view', self.shotScale), loupe.x + 12, loupe.y + 10, {size = 16, color = Test.ink, wrap = false, maxWidth = loupe.width - 24, minScale = 0.5, layer = 32})
end

return TiledCaptures
