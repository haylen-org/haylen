-- Input age: the time from the moment the platform read the input of a frame until the display showed that frame, which the GPU device measures where its graphics API reports when the display shows a frame. The test draws the age of the recent frames against the bound of three frames of the display, the frame that reads the input, the frame that waits to show and the frame of the compositor, and checks that the median age of the last second stays within it.
local debug = require('haylen.debug')
local display = require('haylen.display')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local window = require('haylen.window')

local Pointer = require('harness.pointer')
local Results = require('harness.results')
local Test = require('harness.test')

local InputAge = haylen.class('InputAge', Test)

InputAge.margin = 48
InputAge.span = 2
InputAge.boundFrames = 3
InputAge.settleSeconds = 1
-- The age at the top of the graph where the display does not tell its refresh.
InputAge.scaleMilliseconds = 100

InputAge.code = [[
local stats = debug.stats()
if stats.frame.inputAge then
    print(string.format('Input reaches the screen after %.1f ms.', stats.frame.inputAge))
end]]

function InputAge:enter()
    self.time = 0
    self.samples = {}
    self.results = Results(self.entry.code)
    self.pointer = Pointer({shown = true})
    self:frame{hint = 'Move the pointer, a finger or the right stick over the play area. The ring follows the input that each frame read, and the graph shows how long that input took to reach the screen.', controls = {self.results:view('Checks', {whole = true})}}
    self:loadActions({actions = Pointer.actions})
    self.results:show(self.gui)
    self.results:set('age', 'waiting', 'Input age within three frames', 'Waiting for a second of frames.')
end

-- The milliseconds of one frame that the app plays, the refresh of the display or the slower rate that the app aims for, or `nil` where the platform does not tell the refresh of the display.
function InputAge.framePeriod()
    local rate = display.current().refreshRate
    if rate <= 0 then
        return nil
    end
    local aim = window.frameRate()
    if aim > 0 and aim < rate then
        rate = aim
    end
    return 1000 / rate
end

-- The median of the ages of the last second, or `nil` before any frame reported one.
function InputAge.median(samples, since)
    local ages = {}
    for _, sample in ipairs(samples) do
        if sample.time >= since then
            ages[#ages + 1] = sample.age
        end
    end
    if #ages == 0 then
        return nil
    end
    table.sort(ages)
    return ages[(#ages + 1) // 2]
end

-- Keeps the age of every frame of the last span and settles the check once a second of frames played.
function InputAge:update(dt)
    InputAge.super.update(self, dt)
    self.pointer:update(dt, self)
    self.time = self.time + dt
    local age = debug.stats().frame.inputAge
    local samples = self.samples
    if age then
        samples[#samples + 1] = {time = self.time, age = age}
    end
    while samples[1] and samples[1].time < self.time - InputAge.span do
        table.remove(samples, 1)
    end
    if self.time < InputAge.settleSeconds then
        return
    end

    local median = InputAge.median(samples, self.time - 1)
    if median == nil then
        self.results:set('age', 'skip', 'Input age within three frames', 'The graphics API of the window does not report when the display shows a frame.')
        self:status('The window does not report when its frames reach the display.')
        return
    end
    self:status(string.format('Input reaches the screen after %.1f ms.', samples[#samples].age))
    local period = InputAge.framePeriod()
    if period == nil then
        self.results:set('age', 'info', 'Input age within three frames', string.format('The median age of the last second is %.1f ms, and the display does not tell its refresh, so no bound of frames applies.', median))
        return
    end
    local bound = InputAge.boundFrames * period
    local within = median <= bound
    self.results:set('age', within and 'pass' or 'fail', 'Input age within three frames', string.format('The median age of the last second is %.1f ms, and three frames of %.1f ms make %.1f ms.', median, period, bound))
end

function InputAge:ui()
    self.pointer:draw()
end

function InputAge:draw(area)
    local margin = InputAge.margin
    local width = area.width - margin * 2

    -- The graph runs over the last span, with the bound of three frames as a line where the display tells its refresh, so an age above it stands out.
    local bottom = area.height - margin
    local height = area.height * 0.4
    local period = InputAge.framePeriod()
    local bound = period and InputAge.boundFrames * period or math.huge
    local top = InputAge.scaleMilliseconds
    if period then
        top = bound * 2
        graphics2d.drawRect({margin, bottom - bound / top * height - 1, width, 2}, Test.warm)
        Test.caption('Three frames of the display', margin, bottom - bound / top * height - 32, {color = Test.warm})
    end
    for _, sample in ipairs(self.samples) do
        local x = margin + width - (self.time - sample.time) / InputAge.span * width
        local tall = math.min(sample.age, top) / top * height
        graphics2d.drawRect({x - 1.5, bottom - tall, 3, tall}, sample.age <= bound and Test.green or Test.red)
    end
    graphics2d.drawRect({margin, bottom, width, 2}, Test.line)
end

return InputAge
