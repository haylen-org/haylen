-- Analyzer: an analyzer effect on the music bus or on the master bus, whose spectrum draws as bars on a scale of frequencies and whose newest samples draw as the waveform of the sound that plays, with the size of the spectrum and its smoothing.
local audio = require('haylen.audio')
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local AudioTest = require('categories.audio.audio-test')
local sounds = require('categories.audio.sounds')
local Test = require('harness.test')

local Analyzer = haylen.class('Analyzer', AudioTest)

local kSizes = {{id = '512', text = '512'}, {id = '2048', text = '2048'}, {id = '8192', text = '8192'}}
local kBuses = {{id = 'music', text = 'Music bus'}, {id = 'master', text = 'Master bus'}}
-- The bars cover the frequencies from the lowest to the highest on a scale of octaves.
local kBars = 48
local kLowest = 40
local kHighest = 16000
local kCode = [[
local analyzer = audio.newEffect('analyzer', {size = 2048, smoothing = 0.8})
audio.addBusEffect('music', analyzer)
local levels = collections.newFloatBuffer(analyzer.bins)
analyzer:frequencies(levels)  -- Levels from 0 to 1, one for each bin.
analyzer:waveform(samples)    -- The newest samples, mixed down to one channel.]]

function Analyzer:enter()
    self.size = 2048
    self.smoothing = 0.8
    self.bus = 'music'
    self.track = sounds.tracks[1]
    self:build()
    audio.playMusic(sounds.track(self.track.path), {fade = 0.5, volume = 0.8})
    self:frame({
        code = kCode,
        hint = 'Play a track or an explosion, and change the size, the smoothing and the bus that the analyzer measures.',
        focus = 'track',
        controls = {
            ui.formField{label = 'Track', ui.segmentedControl{id = 'track', items = sounds.items(sounds.tracks), selected = self.track.id, onChange = function(event) self:play(event.selected) end}},
            ui.button{id = 'boom', text = 'An explosion', onClick = function() audio.play(sounds.get('audio/effects/explosion.ogg')) end},
            ui.formField{label = 'Measures', ui.segmentedControl{id = 'bus', items = kBuses, selected = self.bus, onChange = function(event) self:move(event.selected) end}},
            ui.formField{label = 'Size', ui.segmentedControl{id = 'size', items = kSizes, selected = tostring(self.size), onChange = function(event) self:changeSize(tonumber(event.selected)) end}},
            ui.formField{label = 'Smoothing', ui.slider{id = 'smoothing', min = 0, max = 0.95, step = 0.05, value = self.smoothing, showValue = true, onChange = function(event)
                self.smoothing = event.value
                self.analyzer.smoothing = event.value
            end}},
        },
    })
end

function Analyzer:exit()
    Analyzer.super.exit(self)
    audio.removeBusEffect(self.bus, self.analyzer)
    audio.stopMusic({fadeOut = 0.3})
end

function Analyzer:play(id)
    self.track = sounds.find(sounds.tracks, id)
    audio.playMusic(sounds.track(self.track.path), {fade = 0.5, volume = 0.8})
end

-- A new analyzer of the chosen size takes the place of the current one, with buffers that hold every bin and every sample.
function Analyzer:build()
    self.analyzer = audio.newEffect('analyzer', {size = self.size, smoothing = self.smoothing})
    audio.addBusEffect(self.bus, self.analyzer)
    self.levels = collections.newFloatBuffer(self.analyzer.bins)
    self.samples = collections.newFloatBuffer(self.analyzer.size)
end

function Analyzer:changeSize(size)
    audio.removeBusEffect(self.bus, self.analyzer)
    self.size = size
    self:build()
end

-- An effect processes one bus at a time, so the analyzer leaves its bus before it joins the other.
function Analyzer:move(bus)
    audio.removeBusEffect(self.bus, self.analyzer)
    self.bus = bus
    audio.addBusEffect(bus, self.analyzer)
end

function Analyzer:update(dt)
    Analyzer.super.update(self, dt)
    self.analyzer:frequencies(self.levels)
    self.analyzer:waveform(self.samples)
    if AudioTest.locked() then
        self:status('The output waits for the first click, tap or key on the page, and the analyzer hears silence until then.')
    else
        self:status(string.format('The analyzer on the %s bus measures %d bins of %.1f Hz at %d Hz.', self.bus, self.analyzer.bins, self.analyzer.binWidth, self.analyzer.sampleRate))
    end
end

-- The loudest level among the bins between two frequencies, so a bar of the high octaves, which hold many bins, shows its loudest one.
function Analyzer:levelBetween(low, high)
    local width = self.analyzer.binWidth
    if width <= 0 then
        return 0
    end
    local first = math.max(2, math.floor(low / width) + 1)
    local last = math.min(self.analyzer.bins, math.max(first, math.floor(high / width) + 1))
    local loudest = 0
    for index = first, last do
        loudest = math.max(loudest, self.levels[index])
    end
    return loudest
end

function Analyzer:draw(area)
    local left, top = 96, 64
    local width = area.width - left - 48
    local barsHeight = (area.height - top - 160) * 0.6
    local waveTop = top + barsHeight + 72
    local waveHeight = area.height - waveTop - 40

    -- The bars of the spectrum on a scale of octaves, with the frequencies that name them under the bars.
    Test.caption('Spectrum', left, 20, {size = 24, color = Test.ink})
    graphics2d.drawShape({left, top, width, barsHeight}, {radius = 12, color = Test.surface, borderWidth = 1, borderColor = Test.line})
    local ratio = kHighest / kLowest
    local step = width / kBars
    for bar = 1, kBars do
        local low = kLowest * ratio ^ ((bar - 1) / kBars)
        local high = kLowest * ratio ^ (bar / kBars)
        local level = self:levelBetween(low, high)
        local height = math.max(4, (barsHeight - 24) * level)
        graphics2d.drawShape({left + (bar - 1) * step + 3, top + barsHeight - 12 - height, step - 6, height}, {radius = 3, color = level > 0.8 and Test.warm or Test.accent, layer = 1})
    end
    for _, frequency in ipairs({100, 1000, 10000}) do
        local x = left + width * math.log(frequency / kLowest) / math.log(ratio)
        Test.caption(frequency >= 1000 and string.format('%d kHz', frequency // 1000) or string.format('%d Hz', frequency), x, top + barsHeight + 8, {size = 18, anchor = {0.5, 0}})
    end

    -- The newest samples as one line around the middle of their panel.
    Test.caption('Waveform', left, waveTop - 40, {size = 24, color = Test.ink})
    graphics2d.drawShape({left, waveTop, width, waveHeight}, {radius = 12, color = Test.surface, borderWidth = 1, borderColor = Test.line})
    local middle = waveTop + waveHeight / 2
    graphics2d.drawLine(left, middle, left + width, middle, 1, Test.line, {layer = 1})
    local count = self.analyzer.size
    local stride = math.max(1, count // 512)
    local points = {}
    for index = 1, count, stride do
        points[#points + 1] = left + width * (index - 1) / (count - 1)
        points[#points + 1] = middle - (waveHeight / 2 - 8) * math.max(-1, math.min(1, self.samples[index]))
    end
    graphics2d.drawStroke(points, {width = 2, color = Test.green, join = 'round', layer = 2})
    AudioTest.lockNote(area.width - 48, 12)
end

return Analyzer
