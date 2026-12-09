-- Several views: two cars that drive around a ring of pillars, seen on a split screen with a camera that follows each car, through a picture in picture whose small view looks behind the red car, or with a minimap that a camera above the ring draws into a render target every frame, every half second or every two seconds.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local timer = require('haylen.timer')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local SeveralViews = haylen.class('SeveralViews', Test)

local kModes = {{id = 'split', text = 'Split screen'}, {id = 'inset', text = 'Picture in picture'}, {id = 'minimap', text = 'Minimap'}}
local kIntervals = {{id = '0', text = 'Every frame'}, {id = '0.5', text = 'Every half second'}, {id = '2', text = 'Every two seconds'}}

local kCode = [[
first.viewport = {x = 0, y = 0, width = 0.5, height = 1}
second.viewport = {x = 0.5, y = 0, width = 0.5, height = 1}
graphics3d.render(world, rear, {order = 1})
graphics.beginCapture(map)
graphics3d.render(world, above)
graphics.endCapture()]]

function SeveralViews:enter()
    self.time = 0
    self.mode = 'split'
    self.mapUpdates = 0
    self.mapDue = true
    self.world = graphics3d.newRenderWorld()
    local ground = graphics3d.newMaterial({baseColor = {r = 0.5, g = 0.56, b = 0.44, a = 1}, roughness = 0.95})
    local road = graphics3d.newMaterial({baseColor = {r = 0.32, g = 0.32, b = 0.34, a = 1}, roughness = 0.8})
    local box = shapes.box(1)
    self.world:add({mesh = shapes.floor(40), materials = {ground}})
    -- The road is a ring of flat slabs under the path of the cars.
    for index = 0, 23 do
        local angle = index / 24 * math.pi * 2
        self.world:add({mesh = box, materials = {road}, transform = m.compose({math.cos(angle) * 6, 0.01, math.sin(angle) * 6}, m.fromAxisAngle(m.up(), -angle), {2.2, 0.02, 1.8})})
    end
    -- Pillars of their own colors inside and outside the road, so each view shows where it looks.
    for index = 0, 11 do
        local angle = index / 12 * math.pi * 2
        local hue = index / 12
        local paint = graphics3d.newMaterial({baseColor = {r = 0.55 + 0.4 * math.cos(hue * math.pi * 2), g = 0.55 + 0.4 * math.cos((hue - 1 / 3) * math.pi * 2), b = 0.55 + 0.4 * math.cos((hue - 2 / 3) * math.pi * 2), a = 1}, roughness = 0.6})
        local radius = index % 2 == 0 and 9 or 3
        self.world:add({mesh = box, materials = {paint}, transform = m.compose({math.cos(angle) * radius, 1.2, math.sin(angle) * radius}, nil, {0.6, 2.4, 0.6})})
    end
    self.red = self.world:add({mesh = box, materials = {graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.2, b = 0.15, a = 1}, roughness = 0.4})}})
    self.blue = self.world:add({mesh = box, materials = {graphics3d.newMaterial({baseColor = {r = 0.15, g = 0.4, b = 0.95, a = 1}, roughness = 0.4})}})
    self.world:addLight({type = 'hemisphere', color = {r = 0.55, g = 0.7, b = 1, a = 1}, groundColor = {r = 0.35, g = 0.3, b = 0.22, a = 1}, intensity = 0.8})
    self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 3, direction = m.vec3(-1, -2, -0.8)})
    local sky = {r = 0.55, g = 0.68, b = 0.9, a = 1}
    self.first = graphics3d.newCamera({clearColor = sky})
    self.second = graphics3d.newCamera({clearColor = sky})
    self.rear = graphics3d.newCamera({clearColor = sky, fieldOfView = 0.8})
    -- The map looks straight down on the ring through an orthographic projection, with the negative z axis at its top.
    self.map = graphics.newRenderTarget(256, 256, {filter = 'linear'})
    self.above = graphics3d.newCamera({projection = 'orthographic', orthographicSize = 22, position = m.vec3(0, 30, 0), clearColor = {r = 0.2, g = 0.24, b = 0.3, a = 1}})
    self.above.rotation = m.fromAxisAngle(m.right(), -math.pi / 2)
    self:every(0)
    self:frame({
        hint = 'Every view is one call of "graphics3d.render" into the viewport of its camera. The split screen gives each car a camera of its own in a half of the play area, the picture in picture draws the view behind the red car over the main view with a higher order, and the minimap draws the ring from above into a render target that a sprite shows in a corner. A slower interval keeps the last image of the map between its updates, which costs nothing in the frames between.',
        code = kCode,
        controls = {
            ui.formField{label = 'Views', ui.stepper{id = 'mode', items = kModes, selected = self.mode, onChange = function(event) self.mode = event.value end}},
            ui.formField{label = 'Map updates', ui.stepper{id = 'interval', items = kIntervals, selected = '0', onChange = function(event) self:every(tonumber(event.value)) end}},
        },
        focus = 'mode',
    })
end

-- The map draws again at every tick of the timer of the interval, or in every frame for an interval of 0.
function SeveralViews:every(seconds)
    if self.mapTimer then
        self.mapTimer:cancel()
    end
    self.interval = seconds
    self.mapDue = true
    self.mapTimer = timer.every(seconds, function() self.mapDue = true end, {owner = self})
end

-- Each car drives around the ring, the red one ahead of the blue one by half a lap, and turns along its path.
function SeveralViews:drive(car, angle)
    local position = m.vec3(math.cos(angle) * 6, 0.35, math.sin(angle) * 6)
    local heading = m.vec3(-math.sin(angle), 0, math.cos(angle))
    car.transform = m.compose(position, m.fromAxisAngle(m.up(), -angle), {0.8, 0.5, 1.4})
    return position, heading
end

-- A camera behind the car and above it that looks a little ahead of it.
function SeveralViews:follow(camera, position, heading)
    camera.position = position - heading * 4 + m.vec3(0, 2, 0)
    camera:lookAt(position + heading * 2)
end

function SeveralViews:update(dt)
    SeveralViews.super.update(self, dt)
    self.time = self.time + dt
    local redPosition, redHeading = self:drive(self.red, self.time * 0.5)
    local bluePosition, blueHeading = self:drive(self.blue, self.time * 0.5 + math.pi)
    self:follow(self.first, redPosition, redHeading)
    self:follow(self.second, bluePosition, blueHeading)
    self.rear.position = redPosition + m.vec3(0, 0.7, 0)
    self.rear:lookAt(redPosition - redHeading * 10 + m.vec3(0, 0.5, 0))
    local rendering = debugging.stats().rendering
    self:status(string.format('Views %d, draw calls %d, map updates %d', rendering.views3D or 0, rendering.drawCalls or 0, self.mapUpdates))
end

-- The views share the play area, whose place on the screen each camera takes as a share of the visible area.
function SeveralViews:render()
    if self.mode == 'minimap' and self.mapDue then
        self.mapDue = self.interval <= 0
        self.mapUpdates = self.mapUpdates + 1
        graphics.beginCapture(self.map)
        graphics3d.render(self.world, self.above)
        graphics.endCapture()
    end

    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    local area = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}

    if self.mode == 'split' then
        self.first.viewport = {x = area.x, y = area.y, width = area.width / 2, height = area.height}
        self.second.viewport = {x = area.x + area.width / 2, y = area.y, width = area.width / 2, height = area.height}
        graphics3d.render(self.world, self.first)
        graphics3d.render(self.world, self.second)
        return
    end

    self.first.viewport = area
    graphics3d.render(self.world, self.first)
    if self.mode == 'inset' then
        self.rear.viewport = {x = area.x + area.width * 0.35, y = area.y + area.height * 0.04, width = area.width * 0.3, height = area.height * 0.22}
        graphics3d.render(self.world, self.rear, {order = 1})
        return
    end

    -- The map shows in the upper right corner of the play area, in a light frame.
    local side = math.min(stage.width, stage.height) * 0.38
    local x = stage.x + stage.width - side - 12
    local y = stage.y + 12
    graphics2d.beginScreen({order = 1})
    graphics2d.drawRect({x = x - 3, y = y - 3, width = side + 6, height = side + 6}, '#FFF5EBD6')
    graphics2d.draw(self.map.texture, x, y, {width = side, height = side, pivotX = 0, pivotY = 0})
end

return SeveralViews
