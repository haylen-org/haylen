-- Panoramas: a stone terrace with a table and a lamp high over a painted valley, which a 2D canvas paints into a render target in every frame from the scenery of the project, with clouds that drift and a balloon that floats in front of the mountains, shown around the camera by the background of the camera, as a panorama of the whole turn or of the half turn in front, or on the inside of a dome that the world holds. The panorama holds one image or an image for each eye, top and bottom, whose half the eye of the camera reads, so the balloon shifts against the mountains between the eyes. The person looks around with the keys, the sticks, the remote, the mouse or a finger.
local assets = require('haylen.assets')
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
Panoramas.width = 2048
Panoramas.height = 1024
Panoramas.domeRadius = 30

-- The height of the eyes, the turn of a full stick in radians each second, the turn for each point the pointer travels, and the farthest the camera looks up or down, in radians.
Panoramas.eyeHeight = 1.6
Panoramas.stickTurn = 1.4
Panoramas.pointerTurn = 0.005
Panoramas.lookLimit = 1.3

-- How far in pixels the balloon shifts between the two eyes, as a thing a few meters away does against the far mountains.
Panoramas.parallax = 22

-- The light of the sky from straight up to the horizon, and the grass from the feet of the hills to straight down.
Panoramas.sky = {{0, '#FF2F74C8'}, {0.55, '#FF6BB4EA'}, {1, '#FFD8F1FB'}}
Panoramas.grass = {{0, '#FF40813A'}, {1, '#FF2C5F2E'}}

-- The painted strips along the horizon from the farthest: how many times each one goes around the whole turn, which keeps its ends together, how far in pixels its top lies over the horizon and how much of its height shows, since the hills cover the feet of the mountains.
Panoramas.strips = {
    {path = 'camera-2d/mountains.png', turns = 4, top = 104, share = 0.6},
    {path = 'camera-2d/hills.png', turns = 5, top = 118, share = 1},
}
Panoramas.hillsFoot = 80

-- The clouds by the area of each in its strip, with the place across the image, the height over the horizon and the scale of each, which drift this many pixels a second.
Panoramas.clouds = {
    {source = {92, 95, 214, 139}, at = 0.04, height = 210, scale = 0.8},
    {source = {467, 71, 263, 172}, at = 0.21, height = 160, scale = 0.62},
    {source = {742, 124, 153, 103}, at = 0.36, height = 250, scale = 0.9},
    {source = {467, 71, 263, 172}, at = 0.47, height = 190, scale = 0.7},
    {source = {320, 119, 135, 98}, at = 0.6, height = 150, scale = 0.8},
    {source = {92, 95, 214, 139}, at = 0.72, height = 230, scale = 0.7},
    {source = {742, 124, 153, 103}, at = 0.87, height = 170, scale = 0.8},
}
Panoramas.drift = 7

-- The rail of the terrace: its radius and its height in meters and the count of its posts.
Panoramas.rail = {radius = 2.8, height = 0.86, posts = 20}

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
    self.lookPitch = -0.03
    self.dragged = nil
    self.show = 'equirect360'
    self.layout = 'mono'
    self:loadValley()
    -- The images repeat across, so the two ends of the whole turn join behind the camera.
    local smooth = {filter = 'linear', wrapU = 'repeat'}
    self.single = graphics.newRenderTarget(Panoramas.width, Panoramas.height, smooth)
    self.stacked = graphics.newRenderTarget(Panoramas.width, Panoramas.height * 2, smooth)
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
        hint = 'The valley lies around the terrace whichever way the camera looks. A half turn leaves the backdrop of the test behind the camera, and the dome draws the valley as a mesh of the world. With an image for each eye, the balloon shifts against the mountains between the left and the right eye.',
        move = false,
        orbit = {stick = false, triggers = false},
        actions = Panoramas.lookActions,
        controls = {
            ui.formField{label = 'Show', ui.stepper{id = 'show', items = Panoramas.shows, selected = self.show, loop = true, onChange = function(event) self.show = event.selected self:choose() end}},
            ui.formField{label = 'Image', ui.stepper{id = 'layout', items = Panoramas.layouts, selected = self.layout, loop = true, onChange = function(event) self.layout = event.selected self:choose() end}},
            ui.formField{label = 'Eye', ui.stepper{id = 'eye', items = Panoramas.eyes, selected = 'left', loop = true, onChange = function(event) self.viewer.stereoEye = event.selected end}},
        },
        focus = 'show',
    })
end

-- The painted pictures of the valley and the gradients of its sky and its grass.
function Panoramas:loadValley()
    local linear = {filter = 'linear', mipmaps = true}
    self.stripTextures = {}
    for index, strip in ipairs(Panoramas.strips) do
        self.stripTextures[index] = assets.texture(strip.path, linear)
    end
    self.cloudStrip = assets.texture('camera-2d/clouds.png', linear)
    self.sunDisc = assets.texture('effects/sun.png', linear)
    self.balloon = assets.texture('graphics-3d/balloon.png', linear)
    self.sky, self.grass = Panoramas.gradient(Panoramas.sky), Panoramas.gradient(Panoramas.grass)
end

function Panoramas.gradient(stops)
    local image = graphics.newImage(4, 256)
    image:fillGradient({angle = math.pi / 2, stops = stops})
    return graphics.newTexture(image, {filter = 'linear'})
end

-- The terrace that the camera stands on, a round floor of cobbles inside a wooden rail, with a table that holds a lamp and an apple, whose shadows fall on it, and the dome around it, which shows only when the test picks it.
function Panoramas:buildTerrace(world)
    local primitives = graphics3d.primitives
    local wood, rail = self:material('wood'), Panoramas.rail
    local function add(shape, material, x, y, z, options)
        local instance = {mesh = graphics3d.newMesh(shape), materials = {material}, transform = m.compose({x, y, z})}
        for key, value in pairs(options or {}) do
            instance[key] = value
        end
        world:add(instance)
    end

    local cobbles = assets.texture('materials-3d/cobbles.png', {filter = 'linear', wrap = 'repeat', mipmaps = true})
    add(primitives.cylinder({topRadius = 3, bottomRadius = 3, height = 0.2, radialSegments = 96}), graphics3d.newMaterial({baseColorTexture = cobbles, roughness = 0.85}), 0, -0.1, 0)

    local post = graphics3d.newMesh(primitives.cylinder({topRadius = 0.045, bottomRadius = 0.055, height = rail.height, radialSegments = 24}))
    for index = 1, rail.posts do
        local angle = index / rail.posts * m.tau
        world:add({mesh = post, materials = {wood}, transform = m.compose({math.sin(angle) * rail.radius, rail.height / 2, math.cos(angle) * rail.radius})})
    end
    for _, bar in ipairs({{height = rail.height, tube = 0.06}, {height = rail.height * 0.45, tube = 0.03}}) do
        world:add({mesh = graphics3d.newMesh(primitives.torus({radius = rail.radius, tube = bar.tube, radialSegments = 24, tubularSegments = 128})), materials = {wood}, transform = m.compose({0, bar.height, 0})})
    end

    add(primitives.cylinder({topRadius = 0.55, bottomRadius = 0.52, height = 0.06, radialSegments = 48}), wood, 0.4, 0.95, -2)
    add(primitives.cylinder({topRadius = 0.06, bottomRadius = 0.09, height = 0.92, radialSegments = 24}), wood, 0.4, 0.46, -2)
    add(primitives.cylinder({topRadius = 0.24, bottomRadius = 0.3, height = 0.06, radialSegments = 32}), wood, 0.4, 0.03, -2)
    local metal = self:material('metal')
    add(primitives.cylinder({topRadius = 0.09, bottomRadius = 0.12, height = 0.05, radialSegments = 32}), metal, 0.6, 1.005, -2.1)
    add(primitives.sphere({radius = 0.085, widthSegments = 32, heightSegments = 16}), self:material('accent', {emissive = 6}), 0.6, 1.11, -2.1, {castsShadows = false})
    add(primitives.cylinder({topRadius = 0.02, bottomRadius = 0.11, height = 0.07, radialSegments = 32}), metal, 0.6, 1.225, -2.1)
    add(primitives.torus({radius = 0.045, tube = 0.01, radialSegments = 16, tubularSegments = 32}), metal, 0.6, 1.3, -2.1, {transform = m.compose({0.6, 1.29, -2.1}, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2))})
    add(primitives.sphere({radius = 0.085, widthSegments = 32, heightSegments = 16}), self:material('bad'), 0.2, 1.06, -1.9)
    add(primitives.cylinder({topRadius = 0.008, bottomRadius = 0.006, height = 0.06, radialSegments = 12}), wood, 0.2, 1.16, -1.9)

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
    local size = self.layout == 'topAndBottom' and '2048, 2048' or '2048, 1024'
    local lines = {string.format("local valley = graphics.newRenderTarget(%s, {filter = 'linear', wrapU = 'repeat'})", size), "graphics2d.beginTarget(valley, canvasCamera)  -- Every frame, in render."}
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

-- Paints the valley of one eye into the canvas that is open, with its top at `top`: the sky and the grass, the sun, the clouds that drift with the time, the mountains and the hills along the horizon, the letters of the compass on their signs and the balloon, shifted by the eye.
function Panoramas:paint(top, shift)
    local width, half = Panoramas.width, Panoramas.height / 2
    local horizon = top + half
    local corner = {pivotX = 0, pivotY = 0, width = width, height = half}
    graphics2d.draw(self.sky, 0, top, corner)
    corner.height = half - Panoramas.hillsFoot
    graphics2d.draw(self.grass, 0, horizon + Panoramas.hillsFoot, corner)
    graphics2d.draw(self.sunDisc, width * 0.66, horizon - 230, {width = 110, height = 110})

    -- A cloud that leaves the image at one end comes in at the other.
    for _, cloud in ipairs(Panoramas.clouds) do
        local source = cloud.source
        local options = {source = source, width = source[3] * cloud.scale, height = source[4] * cloud.scale}
        local x = (cloud.at * width + self.time * Panoramas.drift) % width
        for _, copy in ipairs({x, x - width, x + width}) do
            graphics2d.draw(self.cloudStrip, copy, horizon - cloud.height, options)
        end
    end

    for index, strip in ipairs(Panoramas.strips) do
        local texture, across = self.stripTextures[index], width / strip.turns
        local source = {0, 0, texture.width, texture.height * strip.share}
        local tall = across * source[4] / source[3]
        for turn = 0, strip.turns - 1 do
            graphics2d.draw(texture, turn * across, horizon - strip.top, {source = source, pivotX = 0, pivotY = 0, width = across + 0.5, height = tall})
        end
    end

    for _, letter in ipairs(Panoramas.compass) do
        local x, y = letter.at * width, horizon - 84
        graphics2d.drawShape({x - 20, y - 20, 40, 40}, {kind = 'ellipse', color = '#FFFFFFFF', borderWidth = 4, borderColor = '#FF1E1B33'})
        graphics2d.drawText(nil, letter.text, x, y, {size = 26, color = '#FFF0473E', anchor = m.vec2(0.5, 0.5)})
    end
    local tall = 88
    graphics2d.draw(self.balloon, width * 0.5 + 118 + shift, horizon - 66 + math.sin(self.time * 0.8) * 5, {width = tall * self.balloon.width / self.balloon.height, height = tall, rotation = math.sin(self.time * 0.6) * 0.04})
end

-- Paints both images of the valley in every frame, so the panorama is a live texture, then draws the terrace through the camera over the play area.
function Panoramas:drawViews()
    graphics2d.beginTarget(self.single, self.canvasCamera, {clear = '#FF2F74C8'})
    self:paint(0, 0)
    graphics2d.beginTarget(self.stacked, self.stackedCamera, {clear = '#FF2F74C8'})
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
