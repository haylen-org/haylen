-- Panoramas: a terrace with a table and a lamp under the sky of a valley that a 2D canvas paints into a render target in every frame, with clouds that drift and a balloon that floats in front of the hills, shown around the camera by the background of the camera, as a panorama of the whole turn or of the half turn in front, or on the inside of a dome that the world holds. The panorama holds one image or an image for each eye, top and bottom, whose half the eye of the camera reads, so the balloon shifts against the hills between the eyes. The person looks around with the keys, the sticks, the remote, the mouse or a finger.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local Panoramas = haylen.class('Panoramas', Stage3D)

Panoramas.shows = {{id = 'equirect360', text = 'Around the camera'}, {id = 'equirect180', text = 'Half turn in front'}, {id = 'dome', text = 'On a dome'}}
Panoramas.layouts = {{id = 'mono', text = 'One image'}, {id = 'topAndBottom', text = 'Top and bottom'}}
Panoramas.eyes = {{id = 'left', text = 'Left eye'}, {id = 'right', text = 'Right eye'}}

-- The size in pixels of the image of one eye, twice as wide as it is tall as an equirectangular image is, and the radius of the dome in meters.
Panoramas.width = 1024
Panoramas.height = 512
Panoramas.domeRadius = 30

-- The height of the eyes, the turn of a full stick in radians each second, the turn for each point the pointer travels, and the farthest the camera looks up or down, in radians.
Panoramas.eyeHeight = 1.6
Panoramas.stickTurn = 1.4
Panoramas.pointerTurn = 0.005
Panoramas.lookLimit = 1.3

-- How far in pixels the balloon shifts between the two eyes, as a thing a few meters away does against the far hills.
Panoramas.parallax = 10

-- The colors of the valley, from the top of the sky to the ground under the camera.
Panoramas.skyBands = {'#FF3E6FB5', '#FF5A87C6', '#FF7CA3D6', '#FFA4C3E4', '#FFCFE0EF'}
Panoramas.groundBands = {'#FF7EA35A', '#FF6C9150', '#FF5C7F46', '#FF4E6E3C'}

-- The compass letters at their place across the image, north in its middle along negative z and east three quarters across it.
Panoramas.compass = {{text = 'N', at = 0.5}, {text = 'E', at = 0.75}, {text = 'S', at = 0}, {text = 'S', at = 1}, {text = 'W', at = 0.25}}

-- The keys, the directional pad, the remote and the right stick turn the view while the play area has the focus.
Panoramas.lookActions = {
    {name = 'panoramaTurn', type = 'axis', positive = {'key:right', 'key:d', 'button:dpadRight'}, negative = {'key:left', 'key:a', 'button:dpadLeft'}},
    {name = 'panoramaTilt', type = 'axis', positive = {'key:up', 'key:w', 'button:dpadUp'}, negative = {'key:down', 'key:s', 'button:dpadDown'}},
    {name = 'panoramaLook', type = 'vector', bindings = {'stick:right', 'stick:left'}},
}

function Panoramas:enter()
    self.time = 0
    self.lookYaw = 0
    self.lookPitch = 0.05
    self.dragged = nil
    self.show = 'equirect360'
    self.layout = 'mono'
    self.single = graphics.newRenderTarget(Panoramas.width, Panoramas.height)
    self.stacked = graphics.newRenderTarget(Panoramas.width, Panoramas.height * 2)
    self.canvasCamera = graphics2d.newCamera()
    self.canvasCamera.x = Panoramas.width / 2
    self.canvasCamera.y = Panoramas.height / 2
    self.stackedCamera = graphics2d.newCamera()
    self.stackedCamera.x = Panoramas.width / 2
    self.stackedCamera.y = Panoramas.height
    -- The dome shows the valley as light as bright as the background does under the exposure of the stage: 1 over the exposure in linear light, which the base color holds in sRGB.
    local glow = 1 / OrbitView.exposure
    self.screen = graphics3d.newMaterial({model = 'unlit', baseColor = m.colorSpace.encode(m.color(glow, glow, glow), 'srgb')})
    self:buildTerrace(self:renderWorld())
    self.viewer = OrbitView.newEye({position = m.vec3(0, Panoramas.eyeHeight, 0), nearPlane = 0.05, farPlane = Panoramas.domeRadius * 2})
    self.backdrop = self.viewer.background
    self:choose()
    self:frame({
        hint = 'The valley lies around the terrace whichever way the camera looks. A half turn leaves the backdrop of the test behind the camera, and the dome draws the valley as a mesh of the world. With an image for each eye, the balloon shifts against the hills between the left and the right eye.',
        move = false,
        orbit = {stick = false, triggers = false},
        actions = Panoramas.lookActions,
        controls = {
            ui.formField{label = 'Show', ui.stepper{id = 'show', items = Panoramas.shows, selected = self.show, wrap = true, onChange = function(event) self.show = event.value self:choose() end}},
            ui.formField{label = 'Image', ui.stepper{id = 'layout', items = Panoramas.layouts, selected = self.layout, wrap = true, onChange = function(event) self.layout = event.value self:choose() end}},
            ui.formField{label = 'Eye', ui.stepper{id = 'eye', items = Panoramas.eyes, selected = 'left', wrap = true, onChange = function(event) self.viewer.stereoEye = event.value end}},
        },
        focus = 'show',
    })
end

-- The terrace that the camera stands on, a round stone floor with a wooden table and a lamp whose shadows fall on it, and the dome around it, which shows only when the test picks it.
function Panoramas:buildTerrace(world)
    local primitives = graphics3d.primitives
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 3, bottomRadius = 3, height = 0.12, radialSegments = 64})), materials = {self:material('stone')}, transform = m.compose({0, -0.06, 0})})
    local wood = self:material('wood')
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.55, bottomRadius = 0.55, height = 0.05, radialSegments = 48})), materials = {wood}, transform = m.compose({0.4, 0.75, -2})})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.05, bottomRadius = 0.07, height = 0.72, radialSegments = 24})), materials = {wood}, transform = m.compose({0.4, 0.36, -2})})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.22, bottomRadius = 0.25, height = 0.04, radialSegments = 32})), materials = {wood}, transform = m.compose({0.4, 0.02, -2})})
    world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = 0.06, bottomRadius = 0.1, height = 0.3, radialSegments = 32})), materials = {self:material('metal')}, transform = m.compose({0.55, 0.92, -2.1})})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.1, widthSegments = 32, heightSegments = 16})), materials = {self:material('accent', {emissive = 6})}, transform = m.compose({0.55, 1.14, -2.1}), castsShadows = false})
    world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.14, widthSegments = 32, heightSegments = 16})), materials = {self:material('bad')}, transform = m.compose({0.2, 0.92, -1.9})})
    local dome = graphics3d.newMesh(primitives.sphere({radius = Panoramas.domeRadius, widthSegments = 96, heightSegments = 48, inward = true}))
    self.dome = world:add({mesh = dome, materials = {self.screen}, castsShadows = false})
end

-- Shows the panorama as the test picks it: the background of the camera around it, or the dome, whose material gives each eye its half as the background does.
function Panoramas:choose()
    local stereo = self.layout == 'topAndBottom'
    local image = stereo and self.stacked.texture or self.single.texture
    local dome = self.show == 'dome'
    self.dome.visible = dome
    self.screen.baseColorTexture = image
    self.screen.imageLayout = self.layout
    if dome then
        self.viewer.background = self.backdrop
    else
        -- The half turn reads the middle half of the image, the front of the valley, through the transform of the background.
        local transform = self.show == 'equirect180' and m.mat3(0.5, 0, 0, 0, 1, 0, 0.25, 0, 1) or nil
        self.viewer.background = {image = image, projection = self.show, layout = self.layout, transform = transform, intensity = 1 / OrbitView.exposure}
    end
    self:showCode()
end

-- The card shows the calls of the panorama as the test picks it.
function Panoramas:showCode()
    local size = self.layout == 'topAndBottom' and '1024, 1024' or '1024, 512'
    local lines = {string.format('local valley = graphics.newRenderTarget(%s)', size), "graphics2d.beginTarget(valley, canvasCamera)  -- Every frame, in render."}
    if self.show == 'dome' then
        lines[#lines + 1] = 'local dome = graphics3d.primitives.sphere({radius = 30, inward = true})'
        lines[#lines + 1] = string.format("world:add({mesh = graphics3d.newMesh(dome), materials = {graphics3d.newMaterial({model = 'unlit', baseColorTexture = valley.texture, imageLayout = '%s'})}})", self.layout)
    else
        lines[#lines + 1] = string.format("camera.background = {image = valley.texture, projection = '%s', layout = '%s'}", self.show, self.layout)
    end
    lines[#lines + 1] = "camera.stereoEye = 'right'"
    self:setCode(table.concat(lines, '\n'))
end

-- The hint of the test alone, since the look around takes the place of the turn of the orbit view.
function Panoramas:hint(options)
    return options.hint .. ' Drag, or use the arrows, the sticks, the directional pad or the remote, to look around.'
end

-- Every press of the mouse or a finger looks around.
function Panoramas:press(_, _, phase, x, y)
    if phase == 'began' then
        self.dragged = {x = x, y = y}
        return true
    end
    local dragged = self.dragged
    if not dragged then
        return false
    end
    if phase == 'ended' then
        self.dragged = nil
        return true
    end
    self:turnHead((x - dragged.x) * Panoramas.pointerTurn, (y - dragged.y) * Panoramas.pointerTurn)
    dragged.x, dragged.y = x, y
    return true
end

-- Turns the view by the amounts in radians, to the left and up, as dragging the valley along with the pointer does.
function Panoramas:turnHead(left, up)
    self.lookYaw = self.lookYaw + left
    self.lookPitch = m.clamp(self.lookPitch + up, -Panoramas.lookLimit, Panoramas.lookLimit)
end

function Panoramas:update(dt)
    Panoramas.super.update(self, dt)
    self.time = self.time + dt
    local lookX, lookY = input.vector('panoramaLook')
    local turn = input.value('panoramaTurn') + lookX
    local tilt = input.value('panoramaTilt') - lookY
    self:turnHead(-turn * Panoramas.stickTurn * dt, tilt * Panoramas.stickTurn * dt)
    self.viewer.rotation = m.fromEuler(m.vec3(self.lookPitch, self.lookYaw, 0))
    local heading = math.floor(math.deg(-self.lookYaw) + 0.5) % 360
    self:status(string.format('Heading %d degrees, %s eye', heading, self.viewer.stereoEye))
end

-- Paints the valley of one eye into the canvas that is open, with its top at `top`: the sky and the ground in bands, the hills along the horizon, the sun, the clouds that drift with the time, the compass letters and the balloon, shifted by the eye.
function Panoramas:paint(top, shift)
    local width, height = Panoramas.width, Panoramas.height
    local horizon = top + height / 2
    local bands = Panoramas.skyBands
    for index, color in ipairs(bands) do
        local start = top + (index - 1) * height / 2 / #bands
        graphics2d.drawRect(m.rect2d(0, start, width, height / 2 / #bands + 1), color)
    end
    for index, color in ipairs(Panoramas.groundBands) do
        local start = horizon + (index - 1) * height / 2 / #Panoramas.groundBands
        graphics2d.drawRect(m.rect2d(0, start, width, height / 2 / #Panoramas.groundBands + 1), color)
    end
    local hills = {m.vec2(0, horizon + 2)}
    for step = 0, 64 do
        local x = step * width / 64
        local rise = 22 + 14 * math.sin(x / width * math.pi * 6) + 9 * math.sin(x / width * math.pi * 14 + 1)
        hills[#hills + 1] = m.vec2(x, horizon - rise)
    end
    hills[#hills + 1] = m.vec2(width, horizon + 2)
    graphics2d.drawPolygon(hills, '#FF557A48')
    graphics2d.drawCircle(width * 0.62, top + height * 0.2, 22, '#FFFFF1C4')
    for index = 0, 5 do
        local x = (index * width / 6 + self.time * 12) % width
        local y = top + height * (0.12 + 0.05 * (index % 3))
        graphics2d.drawCircle(x, y, 16, '#E6FFFFFF')
        graphics2d.drawCircle(x + 18, y + 4, 12, '#E6FFFFFF')
        graphics2d.drawCircle(x - 16, y + 5, 11, '#E6FFFFFF')
    end
    for _, letter in ipairs(Panoramas.compass) do
        graphics2d.drawText(nil, letter.text, letter.at * width, horizon - 70, {size = 28, color = '#FF1E1B33', anchor = m.vec2(0.5, 0.5)})
    end
    local balloon = width * 0.5 + 60 + shift
    local float = top + height * 0.36 + math.sin(self.time * 0.8) * 6
    graphics2d.drawCircle(balloon, float, 20, '#FFF0473E')
    graphics2d.drawRect(m.rect2d(balloon - 6, float + 26, 12, 9), '#FF8A5A32')
end

-- Paints both images of the valley in every frame, so the panorama is a live texture, then draws the terrace through the camera over the play area.
function Panoramas:drawViews()
    graphics2d.beginTarget(self.single, self.canvasCamera, {clear = '#FF3E6FB5'})
    self:paint(0, 0)
    graphics2d.beginTarget(self.stacked, self.stackedCamera, {clear = '#FF3E6FB5'})
    self:paint(0, Panoramas.parallax / 2)
    self:paint(Panoramas.height, -Panoramas.parallax / 2)

    local stage = self.stage
    self.orbit:drawBackdrop(stage)
    if not stage then
        return
    end
    OrbitView.place(self.viewer, self.orbit.panes[1].view or stage)
    graphics3d.render(self:renderWorld(), self.viewer)
end

return Panoramas
