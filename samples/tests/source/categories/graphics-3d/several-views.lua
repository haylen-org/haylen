-- Several views: a red and a blue car that drive around a ring road among pillars on the plinth of the stage, seen on a split screen with a camera that follows each car, through a picture in picture whose small view looks behind the red car, or with a minimap that a camera above the ring draws into a render target every frame, every half second or every two seconds. The cameras of the test follow the cars in place of the orbit of the stage, since the views are what the test shows, and keep the conventions of the stage.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local SeveralViews = haylen.class('SeveralViews', Stage3D)

SeveralViews.modes = {{id = 'split', text = 'Split screen'}, {id = 'inset', text = 'Picture in picture'}, {id = 'minimap', text = 'Minimap'}}
SeveralViews.intervals = {{id = '0', text = 'Every frame'}, {id = '0.5', text = 'Every half second'}, {id = '2', text = 'Every two seconds'}}

-- The radius of the road that the cars drive, its width, and the radii of the rings of pillars inside and outside it, in meters.
SeveralViews.roadRadius = 6
SeveralViews.roadWidth = 1.8
SeveralViews.innerRadius = 3
SeveralViews.outerRadius = 9

-- The colors of the palette that the pillars take in turn.
SeveralViews.colors = {'accent', 'good', 'soft', 'wood'}

-- The radius of a wheel, and the places of the wheels across and along a car, in meters from its middle.
SeveralViews.wheelRadius = 0.16
SeveralViews.wheelPlaces = {{-0.42, 0.45}, {0.42, 0.45}, {-0.42, -0.45}, {0.42, -0.45}}

-- The side of the image of the map in pixels, and its share of the shorter side of the play area.
SeveralViews.mapPixels = 384
SeveralViews.mapShare = 0.38
SeveralViews.frameColor = '#FFF5EBD6'

SeveralViews.bounds = m.box({-9.5, 0, -9.5}, {9.5, 2.4, 9.5})

SeveralViews.code = [[
first.viewport = {x = 0, y = 0, width = 0.5, height = 1}
second.viewport = {x = 0.5, y = 0, width = 0.5, height = 1}
graphics3d.render(world, rear, {order = 2})
graphics.beginCapture(map)
graphics3d.render(world, above)
graphics.endCapture()]]

function SeveralViews:enter()
    self.time = 0
    self.mode = 'split'
    self.mapUpdates = 0
    self.mapDue = true
    self:look({bounds = SeveralViews.bounds})
    self:ground()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    local road = primitives.ring({innerRadius = SeveralViews.roadRadius - SeveralViews.roadWidth / 2, outerRadius = SeveralViews.roadRadius + SeveralViews.roadWidth / 2, thetaSegments = 128})
    world:add({mesh = graphics3d.newMesh(road), materials = {self:material('scenery')}, transform = m.compose({0, 0.01, 0})})
    -- Pillars of their own colors inside and outside the road, so each view shows where it looks.
    local pillar = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.6, 2.4, 0.6), radius = 0.05, segments = 3}))
    for index = 0, 11 do
        local angle = index / 12 * math.pi * 2
        local radius = index % 2 == 0 and SeveralViews.outerRadius or SeveralViews.innerRadius
        local color = SeveralViews.colors[index % #SeveralViews.colors + 1]
        world:add({mesh = pillar, materials = {self:material(color)}, transform = m.compose({math.cos(angle) * radius, 1.2, math.sin(angle) * radius})})
    end
    self.red = self:newCar(world, 'bad')
    self.blue = self:newCar(world, 'body')
    self:legend({{'bad', 'Red car'}, {'body', 'Blue car'}})
    self.first = OrbitView.newEye()
    self.second = OrbitView.newEye()
    -- The view behind the car clears to the backdrop, since the frame around it lies under it.
    self.rear = OrbitView.newEye({fieldOfView = 0.8, clear = 'color', clearColor = OrbitView.backdropStops[1][2]})
    -- The map looks straight down on the ring through an orthographic projection, with the negative z axis at its top.
    self.map = graphics.newRenderTarget(SeveralViews.mapPixels, SeveralViews.mapPixels, {filter = 'linear'})
    self.above = OrbitView.newEye({projection = 'orthographic', orthographicSize = 21, position = m.vec3(0, 30, 0), clear = 'color', clearColor = OrbitView.backdropStops[2][2]})
    self.above.rotation = m.fromAxisAngle(m.right(), -math.pi / 2)
    self:every(0)
    self:frame({
        hint = 'Every view is one call of "graphics3d.render" into the viewport of its camera. The split screen gives each car a camera of its own in a half of the play area, the picture in picture draws the view behind the red car over the main view with a higher order, and the minimap draws the ring from above into a render target that a sprite shows in a corner. A slower interval keeps the last image of the map between its updates, which costs nothing in the frames between.',
        controls = {
            ui.formField{label = 'Views', ui.stepper{id = 'mode', items = SeveralViews.modes, selected = self.mode, wrap = true, onChange = function(event) self.mode = event.value end}},
            ui.formField{label = 'Map updates', ui.stepper{id = 'interval', items = SeveralViews.intervals, selected = '0', wrap = true, onChange = function(event) self:every(tonumber(event.value)) end}},
        },
    })
end

-- A car of the color of the palette: a body with rounded edges, a dark cabin and four wheels, which `drive` places.
function SeveralViews:newCar(world, color)
    local primitives = graphics3d.primitives
    local radius = SeveralViews.wheelRadius
    local car = {
        body = world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.8, 0.28, 1.4), radius = 0.08, segments = 4})), materials = {self:material(color)}}),
        cabin = world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.66, 0.24, 0.72), radius = 0.08, segments = 4})), materials = {self:material('rubber')}}),
        wheels = {},
    }
    local wheel = graphics3d.newMesh(primitives.cylinder({topRadius = radius, bottomRadius = radius, height = 0.12, radialSegments = 24}))
    for index = 1, 4 do
        car.wheels[index] = world:add({mesh = wheel, materials = {self:material('rubber')}})
    end
    return car
end

-- The hint of the test alone, since the cameras of the test take the place of the orbit of the stage.
function SeveralViews:hint(options)
    return options.hint
end

-- Every press of the mouse or a finger stays with the views, which follow the cars, so the orbit of the stage never turns.
function SeveralViews:press()
    return true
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
    local radius = SeveralViews.roadRadius
    local position = m.vec3(math.cos(angle) * radius, 0, math.sin(angle) * radius)
    local heading = m.vec3(-math.sin(angle), 0, math.cos(angle))
    local placement = m.compose(position, m.fromAxisAngle(m.up(), -angle))
    local wheel = SeveralViews.wheelRadius
    car.body.transform = placement * m.compose({0, wheel + 0.12, 0})
    car.cabin.transform = placement * m.compose({0, wheel + 0.36, -0.1})
    local axle = m.fromAxisAngle(m.forward(), math.pi / 2)
    for index, place in ipairs(SeveralViews.wheelPlaces) do
        car.wheels[index].transform = placement * m.compose({place[1], wheel, place[2]}, axle)
    end
    return position, heading
end

-- A camera behind the car and above it that looks a little ahead of it.
function SeveralViews.follow(camera, position, heading)
    camera.position = position - heading * 4 + m.vec3(0, 2, 0)
    camera:lookAt(position + heading * 2)
end

function SeveralViews:update(dt)
    SeveralViews.super.update(self, dt)
    self.time = self.time + dt
    local redPosition, redHeading = self:drive(self.red, self.time * 0.5)
    local bluePosition, blueHeading = self:drive(self.blue, self.time * 0.5 + math.pi)
    SeveralViews.follow(self.first, redPosition, redHeading)
    SeveralViews.follow(self.second, bluePosition, blueHeading)
    self.rear.position = redPosition + m.vec3(0, 0.9, 0)
    self.rear:lookAt(redPosition - redHeading * 10 + m.vec3(0, 0.6, 0))
    local rendering = debugging.stats().rendering
    self:status(string.format('Views %d, draw calls %d, map updates %d', rendering.views3D or 0, rendering.drawCalls or 0, self.mapUpdates))
end

-- The views share the view of the play area under the band of the legend, over the backdrop of the stage.
function SeveralViews:drawViews()
    local world = self:renderWorld()
    if self.mode == 'minimap' and self.mapDue then
        self.mapDue = self.interval <= 0
        self.mapUpdates = self.mapUpdates + 1
        graphics.beginCapture(self.map)
        graphics3d.render(world, self.above)
        graphics.endCapture()
    end
    local stage = self.stage
    self.orbit:drawBackdrop(stage)
    if not stage then
        return
    end
    local view = self.orbit.panes[1].view or stage

    if self.mode == 'split' then
        local width = (view.width - OrbitView.gap) / 2
        OrbitView.place(self.first, m.rect(view.x, view.y, width, view.height))
        OrbitView.place(self.second, m.rect(view.x + width + OrbitView.gap, view.y, width, view.height))
        graphics3d.render(world, self.first)
        graphics3d.render(world, self.second)
        return
    end

    OrbitView.place(self.first, view)
    graphics3d.render(world, self.first)
    if self.mode == 'inset' then
        -- The view behind the red car shows at the top of the play area in a light frame, as a mirror of the car.
        local inset = m.rect(view.x + view.width * 0.35, view.y + view.height * 0.04, view.width * 0.3, view.height * 0.22)
        graphics2d.beginScreen({order = 1})
        graphics2d.drawRect({x = inset.x - 3, y = inset.y - 3, width = inset.width + 6, height = inset.height + 6}, SeveralViews.frameColor)
        OrbitView.place(self.rear, inset)
        graphics3d.render(world, self.rear, {order = 2})
        return
    end

    -- The map shows in the upper right corner of the view, in a light frame.
    local side = math.min(view.width, view.height) * SeveralViews.mapShare
    local x = view.x + view.width - side - 12
    local y = view.y + 12
    graphics2d.beginScreen({order = 1})
    graphics2d.drawRect({x = x - 3, y = y - 3, width = side + 6, height = side + 6}, SeveralViews.frameColor)
    graphics2d.draw(self.map.texture, x, y, {width = side, height = side, pivotX = 0, pivotY = 0})
end

return SeveralViews
