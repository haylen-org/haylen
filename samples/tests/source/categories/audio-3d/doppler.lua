-- The Doppler effect: a car hums down a road past a listener at the roadside, and its pitch rises while it comes and falls once it passes. The person sets the speed of the car, drags the listener closer to the road or away from it and hears from the camera instead, while a chart draws the pitch of the last seconds next to the speed of sound of the world. The car gives the mixer its velocity with its place, and the checks read the pitch of the mix through `audio.spatialMix`.
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AudioStage3D = require('categories.audio-3d.audio-stage')
local Results = require('harness.results')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')
local sounds = require('categories.audio.sounds')

local Doppler = haylen.class('Doppler', AudioStage3D)

Doppler.yaw = math.rad(-15)
Doppler.pitch = math.rad(22)

-- The road runs along `x` at this `z` across the plinth, and the car drives from one end of it to the other and around again, with its engine at this height, in meters.
Doppler.roadZ = -6
Doppler.roadEnd = 20
Doppler.engineHeight = 0.6

-- The box of the road and the roadside where the listener stands, which the camera frames and the plinth carries.
Doppler.bounds = m.box3d({-Doppler.roadEnd, 0, Doppler.roadZ - 2.5}, {Doppler.roadEnd, 2, 3})

-- The box of the car around its label, which the label stays off.
Doppler.carBox = m.box3d({-1.1, -1.2, -0.55}, {1.1, 0.2, 0.55})

-- The radius of the wheels and where they sit on the car, in meters.
Doppler.wheelRadius = 0.3
Doppler.wheels = {{0.65, 0.48}, {0.65, -0.48}, {-0.65, 0.48}, {-0.65, -0.48}}

-- The chart keeps the pitch of the last seconds at a steady rate, and spans these pitches.
Doppler.historySeconds = 4
Doppler.historyRate = 30
Doppler.lowestPitch = 0.75
Doppler.highestPitch = 1.35

-- The size of the room of the chart on the screen and the room around its plot for its title and its labels.
Doppler.chartWidth = 340
Doppler.chartHeight = 210
Doppler.chartPadding = {left = 56, right = 20, top = 44, bottom = 36}

-- The largest gap between the pitch of the mix and the pitch that the formula gives that still passes, and how far from 1 a pitch must be to count as a rise or a fall.
Doppler.pitchTolerance = 0.001
Doppler.shift = 0.005

function Doppler:enter()
    self.speed = 30
    self.carX = -Doppler.roadEnd
    self.listenerAt = m.vec3(0, 0, 0)
    self.fromCamera = false
    self.history = {}
    self.historyTime = 0
    self.strokePoints = {}
    self.worst = 0
    self.shiftsHeard = {}
    self.results = Results(self.entry.code)

    self:look({bounds = Doppler.bounds})
    self:ground()
    self:addRoad()
    self.car = self:addCar()
    self.figure = self:addFigure()
    self.listener = self:placeFigure(self.figure, self.listenerAt, m.vec3(0, 0, -1))
    audio.setListener(self.listener)
    self.voice = self:play(sounds.get('audio/generated/hum-loop.wav'), {loop = true, position = self:carPosition(), velocity = m.vec3(self.speed, 0, 0)})
    self:placeCar()
    self.carLabel = self:label({text = 'Car', at = self:carPosition() + m.vec3(0, 0.6, 0), box = Doppler.carBox, side = 'above'})

    self:addHandle({id = 'listener', text = 'Listener', color = Test.warm, box = m.box3d({-Doppler.roadEnd, 0.05, Doppler.roadZ + 2.5}, {Doppler.roadEnd, 0.05, Doppler.bounds.max.z}), get = function() return self.listenerAt + m.vec3(0, 0.05, 0) end, set = function(point) self.listenerAt = m.vec3(point.x, 0, point.z) end})
    self:frame({
        hint = 'The pitch of the car rises while it comes toward the listener and falls once it drives away, more for a faster car and less for a listener far from the road, as the chart shows. Hear from the camera to put the ears where the view is.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Speed of the car, in meters a second', ui.slider{id = 'speed', min = 5, max = 80, step = 5, value = self.speed, showValue = true, decimals = 0, onChange = function(event) self.speed = event.value end}},
            ui.toggle{id = 'camera', text = 'Hear from the camera', checked = self.fromCamera, onChange = function(event) self.fromCamera = event.checked end},
        },
        overlay = {AudioStage3D.chartRoom('pitchChart', Doppler.chartWidth, Doppler.chartHeight)},
    })
end

-- A road of slate across the plinth with a dashed line down its middle.
function Doppler:addRoad()
    local world = self:renderWorld()
    local block = shapes.box(1)
    local length = Doppler.roadEnd * 2 + 1
    world:add({mesh = block, materials = {self:material('scenery')}, transform = m.compose({0, 0.01, Doppler.roadZ}, nil, {length, 0.02, 4})})
    local paint = self:material('stone')
    for x = -Doppler.roadEnd + 2.5, Doppler.roadEnd - 2.5, 5 do
        world:add({mesh = block, materials = {paint}, castsShadows = false, transform = m.compose({x, 0.025, Doppler.roadZ}, nil, {2, 0.01, 0.15})})
    end
end

-- A small car that faces along positive `x`: a body, a cabin, four wheels and two headlights.
function Doppler:addCar()
    local world = self:renderWorld()
    local block, rod, sphere = shapes.box(1), parts.cylinder(), shapes.sphere(1)
    local car = {
        body = world:add({mesh = block, materials = {self:material('bad')}}),
        cabin = world:add({mesh = block, materials = {self:material('resting')}}),
        lights = {},
        wheels = {},
    }
    local tire = self:material('rubber')
    for index = 1, #Doppler.wheels do
        car.wheels[index] = world:add({mesh = rod, materials = {tire}})
    end
    local glow = self:material('accent', {emissive = 4})
    for index = 1, 2 do
        car.lights[index] = world:add({mesh = sphere, materials = {glow}, castsShadows = false})
    end
    return car
end

function Doppler:carPosition()
    return m.vec3(self.carX, Doppler.engineHeight, Doppler.roadZ)
end

-- Places the parts of the car where it drives, with its wheels turned by how far it went.
function Doppler:placeCar()
    local car = self.car
    local base = m.compose({self.carX, 0, Doppler.roadZ})
    car.body.transform = base * m.compose({0, 0.55, 0}, nil, {2, 0.5, 0.95})
    car.cabin.transform = base * m.compose({-0.15, 0.98, 0}, nil, {1, 0.42, 0.85})
    local roll = m.fromAxisAngle({0, 0, 1}, -self.carX / Doppler.wheelRadius) * m.fromAxisAngle({1, 0, 0}, math.pi / 2)
    for index, wheel in ipairs(car.wheels) do
        local place = Doppler.wheels[index]
        wheel.transform = base * m.compose({place[1], Doppler.wheelRadius, place[2]}, roll, {Doppler.wheelRadius * 2, 0.2, Doppler.wheelRadius * 2})
    end
    for index, light in ipairs(car.lights) do
        light.transform = base * m.compose({1.0, 0.6, index == 1 and 0.3 or -0.3}, nil, {0.08, 0.08, 0.08})
    end
end

-- The pitch that the Doppler effect gives, written out in Lua from the formula of the guide: the speeds of the listener and the car toward each other along the line between them.
function Doppler.expectedPitch(listener, at, velocity)
    local settings = audio.spatialization('world')
    local offset = at - listener.position
    local distance = offset:length()
    if settings.doppler <= 0 or distance <= 0 then
        return 1
    end
    local direction = offset / distance
    local listenerApproach = (listener.velocity or m.vec3(0, 0, 0)):dot(direction) * settings.doppler
    local carApproach = -velocity:dot(direction) * settings.doppler
    local remaining = settings.speedOfSound - carApproach
    local pitch = remaining > 0 and (settings.speedOfSound + listenerApproach) / remaining or 4
    return m.clamp(pitch, 0.25, 4)
end

function Doppler:heardMix()
    return audio.spatialMix(self.voice)
end

function Doppler:source()
    local listening = self.fromCamera and 'audio.setListener(camera:audioListener())' or string.format('audio.setListener({position = m.vec3(%.1f, 1.6, %.1f), forward = m.vec3(0, 0, -1)})', self.listenerAt.x, self.listenerAt.z)
    local mix = audio.spatialMix(self.voice)
    local lines = {
        'local car = audio.play(hum, {loop = true, position = m.vec3(-30, 0.6, -6)})',
        string.format('audio.setEmitter(car, {position = m.vec3(%.1f, 0.6, -6), velocity = m.vec3(%d, 0, 0)})', self.carX, self.speed),
        listening,
        string.format("print(audio.spatialization('world').speedOfSound) -- %d", math.floor(audio.spatialization('world').speedOfSound + 0.5)),
        string.format('print(audio.spatialMix(car).pitch) -- %.3f', mix and mix.pitch or 1),
    }
    return table.concat(lines, '\n')
end

-- The mix of the last frame came from the car and the listener of that frame, which `expected` keeps with whether the car came closer.
function Doppler:check(mix)
    local expected = self.expected
    if not mix or not expected then
        return
    end
    local gap = math.abs(mix.pitch - expected.pitch)
    if gap > self.worst or not self.pitchChecked then
        self.pitchChecked = true
        self.worst = math.max(self.worst, gap)
        self.results:set('pitch', self.worst <= Doppler.pitchTolerance and 'pass' or 'fail', 'The pitch follows the formula of the Doppler effect', string.format('The largest gap between the pitch of the mix and the formula with the speed of sound of the world is %.5f.', self.worst))
    end
    if expected.approaching and mix.pitch > 1 + Doppler.shift and not self.shiftsHeard.rise then
        self.shiftsHeard.rise = true
        self.results:set('rise', 'pass', 'The pitch rises while the car comes closer', string.format('The car comes %.1f m/s closer and the pitch is %.3f.', expected.closing, mix.pitch))
    end
    if not expected.approaching and mix.pitch < 1 - Doppler.shift and not self.shiftsHeard.fall then
        self.shiftsHeard.fall = true
        self.results:set('fall', 'pass', 'The pitch falls once the car drives away', string.format('The car goes %.1f m/s farther and the pitch is %.3f.', -expected.closing, mix.pitch))
    end
end

-- Keeps the pitch of the mix at a steady rate in a ring of the last seconds.
function Doppler:remember(pitch, dt)
    self.historyTime = self.historyTime + dt
    local step = 1 / Doppler.historyRate
    local size = Doppler.historySeconds * Doppler.historyRate
    while self.historyTime >= step do
        self.historyTime = self.historyTime - step
        self.historyNext = (self.historyNext or 0) % size + 1
        self.history[self.historyNext] = pitch
    end
end

function Doppler:update(dt)
    Doppler.super.update(self, dt)
    local mix = audio.spatialMix(self.voice)
    self:check(mix)
    if mix then
        self:remember(mix.pitch, dt)
    end

    self.carX = self.carX + self.speed * dt
    if self.carX > Doppler.roadEnd then
        self.carX = -Doppler.roadEnd
    end
    self:placeCar()
    self.moveLabel(self.carLabel, self:carPosition() + m.vec3(0, 0.6, 0))
    local figureListener = self:placeFigure(self.figure, self.listenerAt, m.vec3(0, 0, -1))
    self.listener = self.fromCamera and self:eye():audioListener() or figureListener
    audio.setListener(self.listener)
    local at, velocity = self:carPosition(), m.vec3(self.speed, 0, 0)
    audio.setEmitter(self.voice, {position = at, velocity = velocity})
    local offset = at - self.listener.position
    local closing = -velocity:dot(offset:normalized())
    self.expected = {pitch = Doppler.expectedPitch(self.listener, at, velocity), approaching = closing > 0, closing = closing}

    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
    local speedOfSound = audio.spatialization('world').speedOfSound
    self:status(string.format('The car drives %d m/s, %d km/h, and %s. Speed of sound %d m/s, pitch %.3f.', self.speed, math.floor(self.speed * 3.6 + 0.5), closing > 0 and 'comes closer' or 'drives away', math.floor(speedOfSound + 0.5), mix and mix.pitch or 1))
end

-- The chart of the pitch of the last seconds in its room in the lower right corner of the view, with the speed of sound in its title.
function Doppler:drawChart()
    local area = self:drawChartPlate('pitchChart', string.format('Pitch, sound at %d m/s', math.floor(audio.spatialization('world').speedOfSound + 0.5)))
    if not area then
        return
    end
    local padding = Doppler.chartPadding
    local plot = {x = area.x + padding.left, y = area.y + padding.top, width = area.width - padding.left - padding.right, height = area.height - padding.top - padding.bottom}
    graphics2d.drawLine(plot.x, plot.y, plot.x, plot.y + plot.height, 2, Test.muted, {layer = 41})
    graphics2d.drawLine(plot.x, Doppler.level(plot, 1), plot.x + plot.width, Doppler.level(plot, 1), 2, Test.muted, {layer = 41})
    for _, pitch in ipairs({Doppler.lowestPitch, 1, Doppler.highestPitch}) do
        Test.caption(string.format('%.2f', pitch), plot.x - 8, Doppler.level(plot, pitch), {size = 16, color = Test.muted, anchor = {1, 0.5}, wrap = false, layer = 41})
    end
    Test.caption(string.format('Last %d seconds', Doppler.historySeconds), plot.x + plot.width, plot.y + plot.height + 8, {size = 16, color = Test.muted, anchor = {1, 0}, wrap = false, layer = 41})

    -- The newest sample sits at the right edge, and the ring holds the oldest one right after the newest once it filled.
    local size = Doppler.historySeconds * Doppler.historyRate
    local count = #self.history
    local points = self.strokePoints
    local written = 0
    for order = 1, count do
        local index = count < size and order or (self.historyNext + order - 1) % size + 1
        points[written + 1] = plot.x + plot.width * (order - 1 + size - count) / (size - 1)
        points[written + 2] = Doppler.level(plot, self.history[index])
        written = written + 2
    end
    for extra = #points, written + 1, -1 do
        points[extra] = nil
    end
    if count >= 2 then
        graphics2d.drawStroke(points, {width = 3, color = Test.warm, layer = 42})
    end
end

-- The height of a pitch in the plot, kept within the pitches that the chart spans.
function Doppler.level(plot, pitch)
    local span = Doppler.highestPitch - Doppler.lowestPitch
    local kept = m.clamp(pitch, Doppler.lowestPitch, Doppler.highestPitch)
    return plot.y + plot.height * (1 - (kept - Doppler.lowestPitch) / span)
end

function Doppler:draw()
    Doppler.super.draw(self)
    self:drawChart()
end

return Doppler
