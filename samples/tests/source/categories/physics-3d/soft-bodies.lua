-- Soft bodies in 3D: two long curtains that face the camera and hang from their rails, solved in one pass each step at the start, the first without tethers, which stretches under its own weight past the line of its length, and the second with tethers, which keeps its length, and below them a jelly box and a balloon that land on the floor and a rope tied to a crane that swings it. The person sets the passes of the curtains, blows wind through them, fills and empties the balloon, drags the crane and sets its swing, throws balls into the soft bodies and builds the scene again.
local collections = require('haylen.collections')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local SoftBodies = haylen.class('SoftBodies3D', PhysicsView3D)

SoftBodies.panes = 2

-- The time after which a run that the person left alone checks that the curtain without tethers stretches, the one with tethers keeps its length, the jelly and the balloon rest on the floor, and the pressure holds the balloon round.
SoftBodies.checkTime = 1.5

-- The rail of each curtain, which hangs four meters down to the line of its length.
SoftBodies.rail = 10
SoftBodies.length = 4

-- The frame that holds the rail: a bar along the top edge of the curtain on two posts that stand on the floor beside it, in meters.
SoftBodies.bar = physics3d.newBox({2.8, 0.12, 0.12})
SoftBodies.post = physics3d.newBox({0.12, SoftBodies.rail + 0.12, 0.12})
SoftBodies.postXs = {-4.34, -1.66}

-- The pressure that fills the balloon at the start, and where the crane hangs the rope at the start.
SoftBodies.pressure = 267
SoftBodies.craneHome = m.vec3(4, 6, 0)

-- The box of air around each curtain that the wind blows through, toward the camera.
SoftBodies.windCenter = {-3, 8, 0}
SoftBodies.windSize = {4, 8, 6}

function SoftBodies:enter()
    self.passes = 1
    self.wind = 0
    self.pressure = SoftBodies.pressure
    self.swing = 0.8
    self:build()
    self:look({pitch = math.rad(20), bounds = m.box3d({-4.4, 0, -1}, {5, 10.1, 1})})
    self:label({text = 'Jelly box', at = m.vec3(0, 0.4, 0), around = m.box3d({-0.5, 0, -0.5}, {0.5, 0.9, 0.5})})
    self:label({text = 'Balloon', at = m.vec3(2, 0.5, 0), around = m.box3d({1.4, 0, -0.6}, {2.6, 1.1, 0.6})})
    self:addHandle({id = 'crane', text = 'Crane', pane = 2, box = m.box3d({-5, 6, -1.6}, {5.5, 6, 1.6}), get = function() return self.craneBase end, set = function(point) self.craneBase = point end})
    self:frame{
        code = self:source(),
        hint = 'The curtains face the camera, and the green line under each one marks its length at rest. Give the curtains more passes to see the one without tethers hold its length better, blow wind through them, let the air out of the balloon and swing the rope from the crane. Balls push every soft body they meet.',
        controls = {
            ui.formField{label = 'Passes of the curtains', ui.slider{id = 'passes', min = 1, max = 20, step = 1, value = self.passes, showValue = true, decimals = 0, onChange = function(event) self:setPasses(event.value) end}},
            ui.formField{label = 'Wind in meters a second', ui.slider{id = 'wind', min = 0, max = 12, step = 1, value = self.wind, showValue = true, decimals = 0, onChange = function(event) self:setWind(event.value) end}},
            ui.formField{label = 'Pressure of the balloon', ui.slider{id = 'pressure', min = 0, max = 600, step = 10, value = self.pressure, showValue = true, decimals = 0, onChange = function(event) self:setPressure(event.value) end}},
            ui.formField{label = 'Swing of the crane in meters', ui.slider{id = 'swing', min = 0, max = 2, step = 0.1, value = self.swing, showValue = true, decimals = 1, onChange = function(event) self:setSwing(event.value) end}},
            ui.button{id = 'build', text = 'Build again', onClick = function() self:build() end},
        },
    }
end

-- Builds both worlds again with the values of the controls, with the crane back at its place.
function SoftBodies:build()
    for _, half in ipairs(self.halves or {}) do
        half.world:destroy()
    end
    self:clear()
    self.halves = {}
    self.craneBase = SoftBodies.craneHome
    for index, tether in ipairs({'none', 'geodesic'}) do
        local world = physics3d.world(self:nodesWorld(index))
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({12, 1, 4}), position = {0, -0.5, 0}})
        -- The curtains never sleep, so the wind, which never wakes what it blows on, always reaches them.
        local curtain = world:addSoftBody({shape = physics3d.newCloth({width = 2, height = SoftBodies.length, columns = 9, rows = 33, pin = 'topEdge', tether = tether, stretchCompliance = 0.001}), position = {-3, SoftBodies.rail - SoftBodies.length / 2, 0}, iterations = self.passes, linearDamping = 0.5, sleepEnabled = false})
        local wind = world:addForceField({kind = 'wind', position = SoftBodies.windCenter, size = SoftBodies.windSize, direction = {0, 0, 1}, strength = self.wind, enabled = self.wind > 0})
        local half = {world = world, curtain = curtain, wind = wind, positions = collections.newFloatBuffer(curtain.vertexCount * 3)}
        self:show(floor, {pane = index, color = 'ground'})
        self:showSoft(curtain, {pane = index})
        -- The bar on its posts holds the curtain, and the line under it marks the length of the curtain at rest.
        self:showPart(function() return m.vec3(-3, SoftBodies.rail + 0.06, 0), m.quat() end, {shape = SoftBodies.bar, pane = index, color = 'wood'})
        for _, x in ipairs(SoftBodies.postXs) do
            self:showPart(function() return m.vec3(x, (SoftBodies.rail + 0.12) / 2, 0), m.quat() end, {shape = SoftBodies.post, pane = index, color = 'wood'})
        end
        self:showLine(m.vec3(-4.3, SoftBodies.rail - SoftBodies.length, 0), m.vec3(-1.7, SoftBodies.rail - SoftBodies.length, 0), 'good', index)
        -- Both worlds hold the same jelly, balloon and rope, so the panes differ only in the tethers of their curtains.
        half.jelly = world:addSoftBody({shape = physics3d.newSoftBox({size = {0.8, 0.8, 0.8}, resolution = 4, volumeCompliance = 0.0001}), position = {0, 3, 0}})
        half.balloon = world:addSoftBody({shape = physics3d.newSoftSphere({radius = 0.5, rings = 8, segments = 16, mass = 20}), position = {2, 1.5, 0}, pressure = self.pressure})
        half.crane = world:addBody({type = 'kinematic', shape = physics3d.newBox({0.4, 0.2, 0.4}), position = self.craneBase})
        half.rope = world:addSoftBody({shape = physics3d.newRope({start = {4, 5.9, 0}, ['end'] = {4, 3.9, 0}, segments = 12, pinStart = false}), vertexRadius = 0.05})
        half.rope:attach(1, half.crane)
        self:show(half.crane, {pane = index, color = 'accent'})
        for _, body in ipairs({half.jelly, half.balloon, half.rope}) do
            self:showSoft(body, {pane = index})
        end
        self:reach(world, {pane = index})
        self.halves[index] = half
    end
    self.time = 0
    self.checked = false
end

function SoftBodies:setPasses(value)
    self.passes = value
    for _, half in ipairs(self.halves) do
        half.curtain.iterations = value
    end
    self:changed()
end

-- Wind of no speed would still drag the curtains toward still air, so the field stops instead.
function SoftBodies:setWind(value)
    self.wind = value
    for _, half in ipairs(self.halves) do
        half.wind.strength = value
        half.wind.enabled = value > 0
    end
    self:changed()
end

-- A new pressure wakes the balloon, so it fills or empties at once.
function SoftBodies:setPressure(value)
    self.pressure = value
    for _, half in ipairs(self.halves) do
        half.balloon.pressure = value
        half.balloon.awake = true
    end
    self:changed()
end

function SoftBodies:setSwing(value)
    self.swing = value
    self:changed()
end

function SoftBodies:changed()
    self.tuned = true
    self:setCode(self:source())
end

-- The calls of the world on the right with the values of the controls.
function SoftBodies:source()
    local lines = {
        "local curtain = world:addSoftBody({shape = physics3d.newCloth({width = 2, height = 4, columns = 9, rows = 33,",
        string.format("    pin = 'topEdge', tether = 'geodesic'}), position = {-3, 8, 0}, iterations = %d})", self.passes),
        "local wind = world:addForceField({kind = 'wind', position = {-3, 8, 0}, size = {4, 8, 6}, direction = {0, 0, 1}})",
        self.wind > 0 and string.format('wind.strength = %d', self.wind) or 'wind.enabled = false',
        string.format('balloon.pressure = %d', self.pressure),
        'rope:attach(1, crane)',
    }
    return table.concat(lines, '\n')
end

-- The crane swings around the place where the person put it.
function SoftBodies:fixedUpdate(step)
    self.time = self.time + step
    local place = self.craneBase + m.vec3(math.sin(self.time) * self.swing, 0, 0)
    for _, half in ipairs(self.halves) do
        half.crane:moveTo(place, m.quat(), step)
        half.world:step(step)
    end
end

-- How much longer than its height of four meters the curtain hangs, from its rail to its lowest vertex.
function SoftBodies:stretch(half)
    half.curtain:readPositions(half.positions)
    local lowest = math.huge
    for index = 2, #half.positions, 3 do
        lowest = math.min(lowest, half.positions[index])
    end
    return SoftBodies.rail - lowest - SoftBodies.length
end

-- A length in meters as whole centimeters, so a curtain that hangs a hair above its line reads as 0 and never as -0.
function SoftBodies.centimeters(meters)
    return math.floor(meters * 100 + 0.5)
end

function SoftBodies:update(dt)
    SoftBodies.super.update(self, dt)
    local right = self.halves[2]
    self:status(string.format('The curtain without tethers hangs %d cm longer than at rest, the one with tethers %d cm. The balloon holds %.2f cubic meters and %s.', SoftBodies.centimeters(self:stretch(self.halves[1])), SoftBodies.centimeters(self:stretch(right)), right.balloon.volume, right.balloon.awake and 'moves' or 'sleeps'))
    if self.time >= SoftBodies.checkTime and not self.checked and not self.tuned and not self.touched then
        self.checked = true
        local loose, tethered = self:stretch(self.halves[1]), self:stretch(right)
        self:check('tethers', loose > 0.1 and tethered < 0.03, 'Tethers keep the curtain at its length', string.format('The curtain without tethers hangs %d cm longer than at rest, the one with tethers %d cm.', SoftBodies.centimeters(loose), SoftBodies.centimeters(tethered)))
        for _, name in ipairs({'jelly', 'balloon'}) do
            local bounds = right[name].bounds
            local resting = bounds.min.y > -0.05 and bounds.max.y < 3 and math.abs(bounds.min.x) < 6
            self:check(name, resting, string.format('The %s rests on the floor', name), string.format('Its bounds run from %.2f m to %.2f m up.', bounds.min.y, bounds.max.y))
        end
        local ball = right.balloon.bounds
        self:check('round', ball.max.y - ball.min.y > 0.85, 'The pressure holds the balloon round', string.format('It stands %.2f m tall of its 1 m.', ball.max.y - ball.min.y))
    end
end

function SoftBodies:draw()
    self:compare('Curtain without tethers', 'Curtain with tethers')
end

return SoftBodies
