-- Light cookies: three panes, each with a light that shines through a picture, a spot that throws a window with a plant on a wall and a bench, a sun whose repeating picture of clouds or leaves drifts along an avenue that runs far away, and a lantern whose picture of stars turns around it, with the picture of each light small over its pane. 2D canvases draw the pictures into render targets, so the leaves of the plant sway.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local LightCookies = haylen.class('LightCookies', Stage3D)

LightCookies.panes = 3

-- The band over the panes leaves room for the small pictures, which are this high.
LightCookies.caption = 84
LightCookies.thumb = 68

-- The pictures of the sun: clouds with soft edges, and leaves whose sharp edges show whether the light holds still far away.
LightCookies.skies = {{id = 'clouds', text = 'Clouds'}, {id = 'leaves', text = 'Leaves'}}

-- The pictures in pixels: the window and those of the sun are square, and the stars wrap around the lantern twice as wide as high.
LightCookies.windowSize = m.vec2(512, 512)
LightCookies.skySize = m.vec2(512, 512)
LightCookies.starSize = m.vec2(1024, 512)

-- Where the lamp behind the window hangs and the point of the wall it shines at.
LightCookies.windowAt = m.vec3(-1.5, 2.5, 2.6)
LightCookies.windowAim = m.vec3(0.15, 0.85, -0.9)

-- The meters that one repeat of the picture of the sun covers, how fast it drifts in meters per second, the direction of the sun and the length in meters of the avenue that it lights, which runs away from the camera.
LightCookies.skyTile = m.vec2(3.2, 3.2)
LightCookies.skyDrift = m.vec3(0.35, 0, 0.12)
LightCookies.avenue = 22
LightCookies.sunDirection = m.vec3(0.25, -1, -0.35)

-- Where the flame of the lantern stands and how far it turns each second, in radians.
LightCookies.flameAt = m.vec3(0.1, 0.75, 0.2)
LightCookies.lanternTurn = 0.25

-- The clouds of a repeat: the middle and the half width of each puff in shares of the picture.
LightCookies.puffs = {{0.2, 0.25, 0.13}, {0.32, 0.2, 0.17}, {0.45, 0.27, 0.12}, {0.7, 0.62, 0.15}, {0.84, 0.56, 0.18}, {0.98, 0.64, 0.13}, {0.22, 0.8, 0.1}, {0.32, 0.77, 0.13}}

-- How many leaves a repeat holds, and the share of the turn between two of them that spreads them evenly.
LightCookies.leafCount = 90
LightCookies.goldenShare = 0.618034

-- The rows of stars of the lantern: the height of each in the picture, how many stars it holds and the color of their glass.
LightCookies.starRows = {{0.3, 7, '#FFFFE2A8'}, {0.45, 10, '#FFFFC46B'}, {0.6, 10, '#FFFF9E6B'}, {0.75, 7, '#FFFFE2A8'}}

LightCookies.bounds = m.box3d({-1.5, 0, -1.2}, {1.5, 2, 1.3})
LightCookies.yaw = math.rad(18)
LightCookies.pitch = math.rad(24)

LightCookies.code = [[
world:addLight({type = 'spot', intensity = 420, range = 9,
    position = lampAt, direction = toWall, outerConeAngle = 0.42,
    castsShadows = true, cookie = window.texture})
sun.cookie = clouds.texture
sun.size = m.vec2(3.2, 3.2)
sun.position = sun.position + drift * dt
lantern.cookie = stars.texture
lantern.widthAxis = m.vec3(math.cos(turn), 0, math.sin(turn))]]

function LightCookies:enter()
    self.time = 0
    self.moving = true
    self.shining = true
    self.sky = 'clouds'
    self:look({bounds = LightCookies.bounds, yaw = LightCookies.yaw, pitch = LightCookies.pitch})
    self:ground({pane = 1, size = m.vec2(3.8, 3.4), center = m.vec2(0, 0)})
    self:ground({pane = 2, size = m.vec2(3.8, LightCookies.avenue), center = m.vec2(0, 1.7 - LightCookies.avenue / 2)})
    self:ground({pane = 3, size = m.vec2(3.8, 3.4), center = m.vec2(0, 0)})
    self.window = LightCookies.newPicture(LightCookies.windowSize)
    self.skyPicture = LightCookies.newPicture(LightCookies.skySize)
    self.stars = LightCookies.newPicture(LightCookies.starSize)
    self:buildWindow()
    self:buildAvenue()
    self:buildLantern()
    self:setShining(true)
    self:frame({
        hint = 'Each light shines through a picture, as through a slide. The spot fits the whole window into its cone, so its panes and the swaying plant fall on the wall and bend over the bench. The sun repeats its picture in tiles of 3.2 meters, which drift as the position of the light moves, without a seam near the camera and without a shimmer at the far end of the avenue. The lantern wraps its stars all around, so they cover both walls and the ground and turn with it. Turn the pictures off to see the plain lights.',
        controls = {
            ui.formField{label = 'Picture of the sun', ui.stepper{id = 'sky', items = LightCookies.skies, selected = self.sky, loop = true, onChange = function(event) self.sky = event.selected end}},
            ui.toggle{id = 'cookies', text = 'Pictures in the lights', checked = true, onChange = function(event) self:setShining(event.checked) end},
            ui.toggle{id = 'moving', text = 'Moving', checked = true, onChange = function(event) self.moving = event.checked end},
        },
    })
end

-- A render target of the size with the camera that shows it whole.
function LightCookies.newPicture(size)
    local camera = graphics2d.newCamera()
    camera.x = size.x / 2
    camera.y = size.y / 2
    return {target = graphics.newRenderTarget(size.x, size.y, {filter = 'linear'}), camera = camera, size = size}
end

-- Dims the rig of a pane, so its own light shows alone.
function LightCookies:dim(pane, sky)
    local rig = self:rig(pane)
    rig.sun.visible = false
    rig.sky.intensity = sky
    return rig
end

-- A wall and a bench with a ball on it, under the lamp that shines through the window.
function LightCookies:buildWindow()
    local world = self:renderWorld(1)
    local primitives = graphics3d.primitives
    self:dim(1, 0.7)
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(3, 2, 0.14), radius = 0.03, segments = 3})), materials = {self:material('stone')}, transform = m.compose({0, 1, -1.1})})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1.5, 0.09, 0.5), radius = 0.03, segments = 3})), materials = {self:material('wood')}, transform = m.compose({0.1, 0.45, -0.55})})
    local leg = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.09, 0.42, 0.42), radius = 0.02, segments = 3}))
    for _, x in ipairs({-0.5, 0.7}) do
        world:add({mesh = leg, materials = {self:material('wood')}, transform = m.compose({x, 0.21, -0.55})})
    end
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.2, widthSegments = 40, heightSegments = 20})), materials = {self:material('body')}, transform = m.compose({0.45, 0.69, -0.55})})
    local direction = (LightCookies.windowAim - LightCookies.windowAt):normalized()
    self.lamp = world:addLight({type = 'spot', color = {r = 1, g = 0.93, b = 0.8, a = 1}, intensity = 420, range = 9, position = LightCookies.windowAt, direction = direction, innerConeAngle = 0.4, outerConeAngle = 0.42, castsShadows = true})
    self:title(1, 'Spot')
end

-- An avenue of trees that runs far away from the camera, under a sun that shines through its picture.
function LightCookies:buildAvenue()
    local world = self:renderWorld(2)
    local primitives = graphics3d.primitives
    local trunk = graphics3d.newMesh(primitives.cylinder({topRadius = 0.05, bottomRadius = 0.07, height = 0.3, radialSegments = 16}))
    local crown = graphics3d.newMesh(primitives.cylinder({topRadius = 0.02, bottomRadius = 0.34, height = 0.95, radialSegments = 32}))
    for row = 0, 7 do
        for _, side in ipairs({-1, 1}) do
            local x, z, scale = side * 1.45, 0.7 - row * 2.6, 1.15 + (row % 3) * 0.15
            world:add({mesh = trunk, materials = {self:material('wood')}, transform = m.compose({x, 0.15 * scale, z}, nil, {scale, scale, scale})})
            world:add({mesh = crown, materials = {self:material('good')}, transform = m.compose({x, 0.74 * scale, z}, nil, {scale, scale, scale})})
        end
    end
    local rig = self:rig(2)
    rig.sky.intensity = 1.2
    rig.sun.direction = LightCookies.sunDirection:normalized()
    rig.sun.shadowCascades = 4
    rig.sun.size = LightCookies.skyTile
    self.sun = rig.sun
    self:title(2, 'Sun')
end

-- A lantern on the plinth in the corner of two walls, whose flame shines through its stars.
function LightCookies:buildLantern()
    local world = self:renderWorld(3)
    local primitives = graphics3d.primitives
    self:dim(3, 0.5)
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(3, 2, 0.14), radius = 0.03, segments = 3})), materials = {self:material('stone')}, transform = m.compose({0, 1, -1.1})})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.14, 2, 2.1), radius = 0.03, segments = 3})), materials = {self:material('stone')}, transform = m.compose({-1.43, 1, 0.02})})
    local flame = LightCookies.flameAt
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.2, bottomRadius = 0.24, height = 0.5, radialSegments = 32})), materials = {self:material('metal')}, transform = m.compose({flame.x, 0.25, flame.z})})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.24, widthSegments = 40, heightSegments = 20})), materials = {self:material('accent', {emissive = 6})}, transform = m.compose({flame.x, 0.72, flame.z})})
    self.lantern = world:addLight({type = 'point', color = {r = 1, g = 0.9, b = 0.75, a = 1}, intensity = 60, range = 8, position = flame, direction = m.vec3(0, -1, 0)})
    self:title(3, 'Lantern')
end

-- Puts the pictures into the lights or takes them out.
function LightCookies:setShining(shining)
    self.shining = shining
    self.lamp.cookie = shining and self.window.target.texture or nil
    self.sun.cookie = shining and self.skyPicture.target.texture or nil
    self.lantern.cookie = shining and self.stars.target.texture or nil
end

function LightCookies:update(dt)
    LightCookies.super.update(self, dt)
    if self.moving then
        self.time = self.time + dt
        self.sun.position = LightCookies.skyDrift * self.time
        local turn = self.time * LightCookies.lanternTurn
        self.lantern.widthAxis = m.vec3(math.cos(turn), 0, math.sin(turn))
    end
    local rendering = debugging.stats().rendering
    self:status(string.format('Pictures %s, %s over the avenue, %s, %d draws', self.shining and 'on' or 'off', self.sky, self.moving and 'moving' or 'still', rendering.drawCalls))
end

function LightCookies:drawViews()
    self:drawWindow()
    self:drawSky()
    self:drawStars()
    LightCookies.super.drawViews(self)
end

-- Six panes of warm glass in a dark frame, with a plant on the sill whose leaves sway.
function LightCookies:drawWindow()
    local size = self.window.size
    graphics2d.beginTarget(self.window.target, self.window.camera, {clear = '#FF000000'})
    for row = 0, 2 do
        for column = 0, 1 do
            graphics2d.drawShape({116 + column * 146, 76 + row * 124, 134, 112}, {radius = 6, color = row == 0 and '#FFFFE9C4' or '#FFFFFFFF'})
        end
    end
    local sill = 436
    local pot = m.vec2(size.x * 0.36, sill)
    for index = 1, 7 do
        local lean = (index - 4) * 0.24 + math.sin(self.time * 1.3 + index) * 0.05
        local length = 150 - math.abs(index - 4) * 16
        local tip = m.vec2(pot.x + math.sin(lean) * length, pot.y - 40 - math.cos(lean) * length)
        local across = m.vec2(math.cos(lean), math.sin(lean)) * 13
        local middle = m.vec2((pot.x + tip.x) / 2, (pot.y - 40 + tip.y) / 2)
        graphics2d.drawPolygon({m.vec2(pot.x, pot.y - 40), middle - across, tip, middle + across}, '#FF0A1F0C')
    end
    graphics2d.drawPolygon({pot + m.vec2(-30, -46), pot + m.vec2(30, -46), pot + m.vec2(22, 0), pot + m.vec2(-22, 0)}, '#FF000000')
end

-- The picture of the sun, whose parts each draw again past the edges that they cross, so its repeats meet without a seam.
function LightCookies:drawSky()
    local clouds = self.sky == 'clouds'
    graphics2d.beginTarget(self.skyPicture.target, self.skyPicture.camera, {clear = '#FFFFFFFF'})
    for column = -1, 1 do
        for row = -1, 1 do
            local corner = LightCookies.skySize * m.vec2(column, row)
            if clouds then
                LightCookies.drawClouds(corner)
            else
                LightCookies.drawLeaves(corner)
            end
        end
    end
end

-- Soft gray puffs of a repeat of the clouds from its corner.
function LightCookies.drawClouds(corner)
    local side = LightCookies.skySize.x
    for _, puff in ipairs(LightCookies.puffs) do
        local x, y, radius = corner.x + puff[1] * side, corner.y + puff[2] * side, puff[3] * side
        graphics2d.drawShape({x - radius, y - radius * 0.8, radius * 2, radius * 1.6}, {radius = radius * 0.8, color = '#C0303A4C', softness = radius * 0.9})
    end
end

-- Dark green leaves of a repeat from its corner, spread evenly and turned every way, with gaps of light between them.
function LightCookies.drawLeaves(corner)
    local side = LightCookies.skySize.x
    for index = 1, LightCookies.leafCount do
        local middle = corner + m.vec2(index * LightCookies.goldenShare % 1, (index - 0.5) / LightCookies.leafCount) * side
        local turn = index * 2.4
        local along = m.vec2(math.cos(turn), math.sin(turn)) * 34
        local across = m.vec2(-along.y, along.x) * 0.42
        graphics2d.drawPolygon({middle - along, middle + across, middle + along, middle - across}, '#FF1E3A1A')
    end
end

-- Rows of five-pointed stars of colored glass in the dark body of the lantern, wider toward the top and the bottom, where the picture narrows as it wraps.
function LightCookies:drawStars()
    local size = self.stars.size
    graphics2d.beginTarget(self.stars.target, self.stars.camera, {clear = '#FF1C1006'})
    for index, row in ipairs(LightCookies.starRows) do
        local height, count, color = row[1], row[2], row[3]
        local stretch = 1 / math.sin(height * math.pi)
        for column = 0, count - 1 do
            local middle = m.vec2((column + 0.25 + (index % 2) * 0.5) / count * size.x, height * size.y)
            graphics2d.drawPolygon(LightCookies.star(middle, 24, stretch), color)
        end
    end
end

-- The outline of a star of the radius around its middle, as much wider as the stretch.
function LightCookies.star(middle, radius, stretch)
    local points = {}
    for corner = 0, 9 do
        local reach = corner % 2 == 0 and radius or radius * 0.42
        local angle = corner / 10 * math.pi * 2
        points[#points + 1] = m.vec2(middle.x + math.sin(angle) * reach * stretch, middle.y - math.cos(angle) * reach)
    end
    return points
end

-- The picture of each light at the right end of the band over its pane, as high as the band allows.
function LightCookies:draw()
    if not self.shining then
        return
    end
    for index, picture in ipairs({self.window, self.skyPicture, self.stars}) do
        local rect = self.orbit.panes[index].rect
        if rect then
            local height = math.min(LightCookies.thumb, rect.width * 0.25)
            local width = height * picture.size.x / picture.size.y
            graphics2d.draw(picture.target.texture, rect.x + rect.width - width - 8, rect.y + (LightCookies.caption - height) / 2, {width = width, height = height, pivotX = 0, pivotY = 0, layer = 41})
        end
    end
end

return LightCookies
