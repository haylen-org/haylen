-- The same crate dropped in two worlds: in the first pane the scene was built in a smaller unit, centimeters at the start, so the crate is a hundred units wide and falls from five hundred units, ten times slower than a real crate, while in the second it is one meter wide and falls from five meters, as a real crate does, because every distance of 3D physics is in meters. The person picks the unit of the first world, scales its gravity and its speed limit to that unit to make it fall as a real crate, sets the height of the drop, drops both crates again, grabs them and throws balls.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Units = haylen.class('Units3D', PhysicsView3D)

Units.panes = 2

-- The units that the first world may be built in, and how many of each make a meter.
Units.units = {{id = 'centimeters', text = 'Centimeters'}, {id = 'decimeters', text = 'Decimeters'}, {id = 'millimeters', text = 'Millimeters'}}
Units.perMeter = {centimeters = 100, decimeters = 10, millimeters = 1000}

-- The highest speed of a body unless it names another, in meters a second.
Units.speedLimit = 500

-- A crate lands once its middle comes down to this height in meters, a tenth of its size above where it rests.
Units.landing = 0.6

-- The most force of the hand that grabs a body, as a multiple of its weight under standard gravity.
Units.grip = 40

-- The measuring pole beside each crate, as each pane draws it in meters: where it stands, its height, a mark at every meter and the bar that marks the height of the drop.
Units.poleX = -1.4
Units.poleHeight = 10
Units.pole = physics3d.newBox({0.16, Units.poleHeight, 0.16})
Units.tick = physics3d.newBox({0.5, 0.06, 0.18})
Units.bar = physics3d.newBox({1, 0.12, 0.24})

function Units:enter()
    self.unit = 'centimeters'
    self.scaled = false
    self.height = 5
    self:build()
    -- The view frames the floor and the pole up to the highest drop of the slider.
    self:look({pitch = math.rad(12), bounds = m.box3d({-4, 0, -2}, {4, Units.poleHeight + 0.5, 2})})
    self.dropLabels = {}
    for pane = 1, Units.panes do
        self.dropLabels[pane] = self:label({text = self:dropText(), at = self:dropPoint(), box = m.box3d({-0.5, -0.1, -0.15}, {0.5, 0.1, 0.15}), side = 'left', pane = pane})
    end
    self:frame{
        code = self:source(),
        hint = 'Both sides draw their crate at the same size on the screen. Each crate drops again a second after it lands, and the status shows how long each one fell and how long a real crate falls. Turn on the gravity and the speed limit in the unit of the left world to make its crate fall as a real one. Press and drag a crate, or hold the action button over it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Left world built in', ui.stepper{id = 'unit', items = Units.units, selected = self.unit, wrap = true, onChange = function(event) self:setUnit(event.selected) end}},
            ui.toggle{id = 'scaled', text = 'Gravity and speed limit in that unit', checked = self.scaled, onChange = function(event) self:setScaled(event.checked) end},
            ui.formField{label = 'Height of the drop in meters', ui.slider{id = 'height', min = 2, max = 10, step = 1, value = self.height, showValue = true, decimals = 0, onChange = function(event) self:setHeight(event.value) end}},
            ui.button{id = 'drop', text = 'Drop again', onClick = function() self:dropAll() end},
        },
    }
end

-- Builds both worlds, the first in the unit that the control picks and the second in meters. A first world whose gravity follows its unit pulls its crate that many times harder, and the hand that grabs it pulls that many times harder too.
function Units:build()
    for _, half in ipairs(self.halves or {}) do
        half.world:destroy()
    end
    self:clear()
    self.halves = {}
    for index, unit in ipairs({Units.perMeter[self.unit], 1}) do
        local world = physics3d.world(self:nodesWorld(index))
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({8 * unit, 0.2 * unit, 4 * unit}), position = {0, -0.1 * unit, 0}})
        local crate = world:addBody({shape = physics3d.newBox({unit, unit, unit}), position = {0, self.height * unit, 0}})
        -- Each half draws its world at a scale that shows its crate at the same size.
        self:show(floor, {pane = index, scale = 1 / unit, color = 'ground'})
        self:show(crate, {pane = index, scale = 1 / unit, color = 'accent'})
        local factor = self.scaled and unit or 1
        world.gravity = {0, -m.standardGravity * factor, 0}
        crate.maxLinearSpeed = Units.speedLimit * factor
        self:showPole(index)
        self:reach(world, {pane = index, scale = 1 / unit, strength = Units.grip * factor})
        self.halves[index] = {world = world, crate = crate, unit = unit, clock = 0, fall = nil, landed = nil}
    end
end

-- Shows the measuring pole of a pane with a mark at every meter and the bar at the height of the drop, which follows the slider.
function Units:showPole(pane)
    self:showPart(function() return m.vec3(Units.poleX, Units.poleHeight / 2, 0), m.quat() end, {shape = Units.pole, pane = pane, color = 'wood'})
    for meter = 1, Units.poleHeight do
        self:showPart(function() return m.vec3(Units.poleX, meter, 0), m.quat() end, {shape = Units.tick, pane = pane, color = 'wood'})
    end
    self:showPart(function() return self:dropPoint(), m.quat() end, {shape = Units.bar, pane = pane, color = 'good'})
end

-- The point of the pole at the height of the drop.
function Units:dropPoint()
    return m.vec3(Units.poleX, self.height, 0)
end

-- The label of the bar at the height of the drop.
function Units:dropText()
    return string.format('Drop of %d m', self.height)
end

function Units:setUnit(id)
    self.unit = id
    self:build()
    self:setCode(self:source())
end

function Units:setScaled(value)
    self.scaled = value
    self:build()
    self:setCode(self:source())
end

function Units:setHeight(value)
    self.height = value
    for _, label in ipairs(self.dropLabels) do
        Units.moveLabel(label, self:dropPoint())
        Units.setLabel(label, self:dropText())
    end
    self:dropAll()
    self:setCode(self:source())
end

-- Drops both crates again from the height of the control.
function Units:dropAll()
    for _, half in ipairs(self.halves) do
        self:drop(half)
    end
end

function Units:drop(half)
    local unit = half.unit
    half.crate.position = {0, self.height * unit, 0}
    half.crate.rotation = m.quat()
    half.crate.linearVelocity = {0, 0, 0}
    half.crate.angularVelocity = {0, 0, 0}
    half.clock, half.landed, half.fall = 0, nil, nil
end

-- The calls of both crates with the values of the controls.
function Units:source()
    local unit, height = Units.perMeter[self.unit], self.height
    local lines = {
        '-- Distances are in meters, so this crate is one meter wide.',
        string.format('local crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, %d, 0}})', height),
        string.format('-- The same crate built in %s.', self.unit),
        string.format('local crate = world:addBody({shape = physics3d.newBox({%d, %d, %d}), position = {0, %d, 0}})', unit, unit, unit, height * unit),
    }
    if self.scaled then
        lines[#lines + 1] = string.format('world.gravity = {0, -%.0f, 0}', m.standardGravity * unit)
        lines[#lines + 1] = string.format('crate.maxLinearSpeed = %d', Units.speedLimit * unit)
    end
    return table.concat(lines, '\n')
end

-- A crate lands once its middle comes down near where it rests, and drops again a second later.
function Units:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        half.world:step(step)
        half.clock = half.clock + step
        if not half.landed and half.crate.y < Units.landing * half.unit then
            half.landed = half.clock
            half.fall = half.clock
        end
        if half.landed and half.clock > half.landed + 1 then
            self:drop(half)
        end
    end
end

-- How long a real crate falls from the height of the control until it lands.
function Units:realFall()
    return math.sqrt(2 * (self.height - Units.landing) / m.standardGravity)
end

function Units:update(dt)
    Units.super.update(self, dt)
    local left, right = self.halves[1], self.halves[2]
    self:status(string.format('The crate in %s fell for %s, the crate in meters for %s, and a real crate falls for %.2f s.', self.unit, Units.seconds(left.fall), Units.seconds(right.fall), self:realFall()))
end

-- A time of fall, or a note that the crate still falls.
function Units.seconds(fall)
    if fall then
        return string.format('%.2f s', fall)
    end
    return 'a while yet'
end

function Units:draw()
    self:compare(string.format('Built in %s', self.unit), 'Built in meters')
end

return Units
