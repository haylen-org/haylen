-- Filters that smooth a noisy signal, side by side: five boats measure the same waves with a sensor full of noise and spikes, and each one rides the line of its own filter, so a good filter keeps its boat on the water.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Props = require('categories.algorithms.props')

local Smoothing = haylen.class('Smoothing', AlgorithmTest)

Smoothing.code = [[
local lowPass = m.newLowPassFilter({cutoff = 1.5})
local hampel = m.newHampelFilter({window = 9, threshold = 3})
local kalman = m.newKalmanFilter({processNoise = 0.002, measurementNoise = 0.05})
local smooth = lowPass:update(dt, measured)  -- The low-pass filter takes the time step.
local clean = hampel:update(measured)  -- Replaces a spike with the median around it.
local tracked = kalman:update(measured)]]

Smoothing.samples = 260
Smoothing.rate = 60
-- Every filter has a row of its own in this box of the world, with the plot after its name.
Smoothing.box = {left = -790, top = -415, width = 1580, height = 830}
Smoothing.plotLeft, Smoothing.plotWidth = -492, 1160
-- The sea goes on for this many samples past the newest one, where the boat rides.
Smoothing.ahead = 30
Smoothing.filters = {
    {id = 'lowPass', text = 'Low-pass', color = '#FF1F6FE0'},
    {id = 'average', text = 'Moving average', color = '#FFFFB300'},
    {id = 'median', text = 'Median', color = '#FF9B4DE0'},
    {id = 'hampel', text = 'Hampel', color = '#FF2E9E4F'},
    {id = 'kalman', text = 'Kalman', color = '#FFF0473E'},
}

function Smoothing:enter()
    self.noise, self.spikes, self.shown = 0.3, true, {lowPass = true, average = true, median = true, hampel = true, kalman = true}
    local toggles = {}
    for index, filter in ipairs(Smoothing.filters) do
        toggles[index] = ui.toggle{id = filter.id, text = filter.text, checked = true, onChange = function(event) self.shown[filter.id] = event.checked end}
    end
    local controls = {
        ui.formField{label = 'Noise', ui.slider{id = 'noise', min = 0, max = 1, step = 0.05, value = self.noise, showValue = true, decimals = 2, onChange = function(event) self.noise = event.value end}},
        ui.toggle{id = 'spikes', text = 'Spikes now and then', checked = self.spikes, onChange = function(event) self.spikes = event.checked end},
    }
    for _, toggle in ipairs(toggles) do
        controls[#controls + 1] = toggle
    end
    self:frame{
        hint = 'Every boat measures the same waves, whose noisy measurements are the dark dots, and rides the line of its own filter. Turn the noise and the spikes up and down, and pick the filters to compare their delay, their smoothness and how they handle spikes. R or the X button starts again.',
        code = Smoothing.code,
        controls = controls,
        focus = 'noise',
    }
    self.random = m.random(29)
    self.props = Props()
    self.sea = graphics2d.newPath()
    self:reset()
    -- The plot opens full, as if it had been measuring for a while.
    for _ = 1, Smoothing.samples do
        self:sample()
    end
end

function Smoothing:reset()
    self.time, self.carry = 0, 0
    self.filter = {
        lowPass = m.newLowPassFilter({cutoff = 1.5}),
        average = m.newMovingAverage({window = 12}),
        median = m.newMedianFilter({window = 9}),
        hampel = m.newHampelFilter({window = 9, threshold = 3}),
        kalman = m.newKalmanFilter({processNoise = 0.002, measurementNoise = 0.05}),
    }
    self.truth, self.measured, self.lines = {}, {}, {}
    for _, filter in ipairs(Smoothing.filters) do
        self.lines[filter.id] = {}
    end
end

-- The height of the waves at a time, from -0.9 to 0.9.
function Smoothing.wave(time)
    return math.sin(time * 1.7) * 0.6 + math.sin(time * 0.45) * 0.3
end

-- Measures the wave at a fixed rate, so the plot scrolls the same at any frame rate, and feeds every filter the same measurement.
function Smoothing:sample()
    self.time = self.time + 1 / Smoothing.rate
    local truth = Smoothing.wave(self.time)
    local measured = truth + self.random:range(-1, 1) * self.noise * 0.5
    if self.spikes and self.random:chance(0.03) then
        measured = measured + (self.random:chance(0.5) and 1 or -1) * self.random:range(1.2, 2)
    end
    table.insert(self.truth, truth)
    table.insert(self.measured, measured)
    table.insert(self.lines.lowPass, self.filter.lowPass:update(1 / Smoothing.rate, measured))
    table.insert(self.lines.average, self.filter.average:update(measured))
    table.insert(self.lines.median, self.filter.median:update(measured))
    table.insert(self.lines.hampel, self.filter.hampel:update(measured))
    table.insert(self.lines.kalman, self.filter.kalman:update(measured))
    for _, history in pairs({self.truth, self.measured, self.lines.lowPass, self.lines.average, self.lines.median, self.lines.hampel, self.lines.kalman}) do
        if #history > Smoothing.samples then
            table.remove(history, 1)
        end
    end
end

function Smoothing:update(dt)
    Smoothing.super.update(self, dt)
    if input.pressed('reset') then
        self:reset()
    end
    self.carry = self.carry + dt
    while self.carry >= 1 / Smoothing.rate do
        self.carry = self.carry - 1 / Smoothing.rate
        self:sample()
    end
    self:status(string.format('The wave holds %d samples at %d per second, with a noise of %.2f and %s.', #self.measured, Smoothing.rate, self.noise, self.spikes and 'spikes' or 'no spikes'))
end

-- Turns a history into the flat points of a row whose middle is `middle` and which draws `scale` units for a value of 1.
function Smoothing.flat(values, middle, scale)
    local points = {}
    local step = Smoothing.plotWidth / (Smoothing.samples - 1)
    for index, value in ipairs(values) do
        points[#points + 1] = Smoothing.plotLeft + (index - 1) * step
        points[#points + 1] = middle - value * scale
    end
    return points
end

-- Shapes the sea under the wave once for every row, from the oldest sample to past the newest one, around a middle at 0.
function Smoothing:shapeSea(scale, depth)
    local step = Smoothing.plotWidth / (Smoothing.samples - 1)
    local first = Smoothing.plotLeft + (Smoothing.samples - #self.truth) * step
    self.surface = {}
    self.sea:clear():moveTo(first, depth)
    for index = 1, #self.truth + Smoothing.ahead do
        local x = Smoothing.plotLeft + (index - 1) * step
        local y = -Smoothing.wave(self.time + (index - #self.truth) / Smoothing.rate) * scale
        self.sea:lineTo(x, y)
        self.surface[#self.surface + 1] = x
        self.surface[#self.surface + 1] = y
    end
    self.sea:lineTo(self.surface[#self.surface - 1], depth):close()
end

function Smoothing:draw(area)
    local shown = {}
    for _, filter in ipairs(Smoothing.filters) do
        if self.shown[filter.id] then
            shown[#shown + 1] = filter
        end
    end
    local box = Smoothing.box
    if #shown == 0 then
        Smoothing.caption('Turn a filter on to see its boat on the waves.', 0, 0, {anchor = {0.5, 0.5}, size = 26})
        return
    end

    local gap = 14
    local rowHeight = (box.height - gap * (#shown - 1)) / #shown
    self:shapeSea(rowHeight * 0.3, rowHeight / 2 + 4)
    for index, filter in ipairs(shown) do
        self:drawRow(filter, box.top + (index - 1) * (rowHeight + gap), rowHeight)
    end
end

-- Draws the row of a filter: its name on a card, the sky and the sea, the measurements, the line of the filter and its boat at the newest sample.
function Smoothing:drawRow(filter, top, height)
    local box = Smoothing.box
    local middle, scale = top + height * 0.56, height * 0.3
    graphics2d.drawShape({box.left, top, box.width, height}, {radius = 16, color = '#FF1C2230', borderWidth = 2, borderColor = '#FF2C3147'})
    graphics2d.drawShape({box.left + 20, middle - 7, 30, 14}, {radius = 7, color = filter.color, borderWidth = 2, borderColor = '#FFFFFFFF', layer = 1})
    Smoothing.caption(filter.text, box.left + 62, middle, {anchor = {0, 0.5}, color = '#FFFFFFFF', size = 26})

    local left = Smoothing.plotLeft - 12
    local width = box.left + box.width - left
    graphics2d.pushClip({left, top, width, height}, 16)
    graphics2d.drawRect({left, top, width, height}, '#FFC9EEFB', {layer = 1})
    self.sea:fill(0, middle, {color = '#FF2FB3C4', layer = 2})
    self.sea:fill(0, middle + 16, {color = '#FF2499B4', layer = 2})
    graphics2d.pushTransform(m.transform2dFromTranslation({0, middle}))
    graphics2d.drawStroke(self.surface, {width = 6, color = '#FFFFFFFF', join = 'round', layer = 3})
    graphics2d.popTransform()

    local line = Smoothing.flat(self.lines[filter.id], middle, scale)
    if #line >= 4 then
        graphics2d.drawPoints(Smoothing.flat(self.measured, middle, scale), {radius = 3.5, color = '#A01E1B33', layer = 4})
        graphics2d.drawStroke(line, {width = 8, color = '#B01E1B33', join = 'round', layer = 5})
        graphics2d.drawStroke(line, {width = 5, color = filter.color, join = 'round', layer = 6})
        self.props:draw('sailboat', line[#line - 1] + 6, line[#line] + 18, 104, 7)
    end
    graphics2d.popClip()
end

return Smoothing
