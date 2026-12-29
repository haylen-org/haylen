-- Synthesizer: a script makes its sound while it plays, in an audio stream that it fills once a frame with plucked notes of a chosen wave, which a voice plays through a low-pass filter. The notes come from the keys of the panel or from a melody that plays by itself, and the newest samples of the stream draw as a waveform. The checks read what each push took, what the stream hands back through `stream:read` and the underruns of its voice.
local audio = require('haylen.audio')
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local AudioTest = require('categories.audio.audio-test')
local Results = require('harness.results')
local Test = require('harness.test')

local Synthesizer = haylen.class('Synthesizer', AudioTest)

Synthesizer.sampleRate = 48000
-- The ring holds a tenth of a second, and the script keeps a twentieth of a second ahead of the voice, which is the latency of a key.
Synthesizer.capacity = 4800
Synthesizer.ahead = 2400
-- A note rises in 5 milliseconds and falls by a factor of 1000 in its decay, and at most four notes sound at once.
Synthesizer.attack = 0.005
Synthesizer.maxNotes = 4
Synthesizer.waves = {{id = 'sine', text = 'Sine'}, {id = 'triangle', text = 'Triangle'}, {id = 'square', text = 'Square'}, {id = 'saw', text = 'Saw'}}
-- The keys of one octave from middle C, with the semitones above it, and the melody as indexes of the keys, one every quarter of a second.
Synthesizer.keys = {{'C', 0}, {'D', 2}, {'E', 4}, {'F', 5}, {'G', 7}, {'A', 9}, {'B', 11}, {'C', 12}}
Synthesizer.melody = {1, 3, 5, 8, 5, 3, 1, 5, 6, 4, 2, 7, 5, 3, 1, 1}
Synthesizer.beat = 0.25
-- The seconds of steady play after which the checks of the stream settle.
Synthesizer.settle = 1

Synthesizer.code = [[
local stream = audio.newStream({sampleRate = 48000, capacity = 4800})
local voice = stream:play({bus = 'sfx', effects = {lowpass}})
-- Once a frame: fill what the voice used, then push it in one call.
local frames = 2400 - stream.buffered
for index = 1, frames do block[index] = synth:next() end
stream:push(block, frames)]]

function Synthesizer:enter()
    self.wave = 'triangle'
    self.decay = 0.6
    self.cutoff = 4000
    self.playing = true
    self.notes = {}
    self.beatClock = 0
    self.step = 1
    self.elapsed = 0
    self.dropped = 0
    self.pushed = 0
    self.results = Results(self.entry.code)

    self.stream = audio.newStream({sampleRate = Synthesizer.sampleRate, channels = 1, capacity = Synthesizer.capacity})
    self.block = collections.newFloatBuffer(Synthesizer.capacity)
    self.latest = collections.newFloatBuffer(Synthesizer.capacity)
    self.lowpass = audio.newEffect('lowpass', {cutoff = self.cutoff, q = 1.2})
    self.voice = self.stream:play({bus = 'sfx', volume = 0.8, effects = {self.lowpass}})

    local keys = {}
    for index, key in ipairs(Synthesizer.keys) do
        keys[index] = ui.button{id = 'key' .. index, text = key[1], onClick = function() self:pluck(index) end}
    end
    self:frame({
        code = Synthesizer.code,
        hint = 'Play the keys or let the melody play, and change the wave, the decay of the notes and the cutoff of the filter.',
        focus = 'key1',
        controls = {
            ui.formField{label = 'Keys', ui.row{gap = 8, wrap = true, children = keys}},
            ui.toggle{id = 'melody', text = 'Play the melody', checked = self.playing, onChange = function(event) self.playing = event.checked end},
            ui.formField{label = 'Wave', ui.segmentedControl{id = 'wave', items = Synthesizer.waves, selected = self.wave, onChange = function(event) self.wave = event.selected end}},
            ui.formField{label = 'Decay, in seconds', ui.slider{id = 'decay', min = 0.1, max = 2, step = 0.1, value = self.decay, showValue = true, decimals = 1, onChange = function(event) self.decay = event.value end}},
            ui.formField{label = 'Cutoff, in hertz', ui.slider{id = 'cutoff', min = 200, max = 12000, step = 100, value = self.cutoff, showValue = true, onChange = function(event)
                self.cutoff = event.value
                self.lowpass.cutoff = event.value
            end}},
            self.results:view('Checks', {whole = true}),
        },
    })
    self.results:show(self.gui)
end

function Synthesizer:exit()
    Synthesizer.super.exit(self)
    self.voice:stop({fadeOut = 0.1})
end

-- Starts the note of a key at full level, and lets the oldest note go once four sound.
function Synthesizer:pluck(index)
    local semitones = Synthesizer.keys[index][2]
    if #self.notes == Synthesizer.maxNotes then
        table.remove(self.notes, 1)
    end
    self.notes[#self.notes + 1] = {key = index, frequency = 261.63 * 2 ^ (semitones / 12), phase = 0, level = 0, age = 0}
end

-- The value of the wave at a phase from 0 to 1.
function Synthesizer.sample(wave, phase)
    if wave == 'sine' then
        return math.sin(phase * 2 * math.pi)
    elseif wave == 'square' then
        return phase < 0.5 and 0.6 or -0.6
    elseif wave == 'saw' then
        return (phase * 2 - 1) * 0.7
    end
    return (phase < 0.5 and phase * 4 - 1 or 3 - phase * 4)
end

-- Writes `frames` samples of every note into the block, which rise through the attack and fall by the decay, and drops the notes that fell silent.
function Synthesizer:synthesize(frames)
    local block = self.block
    local sample = Synthesizer.sample
    local wave = self.wave
    local rate = Synthesizer.sampleRate
    local rise = 1 / (Synthesizer.attack * rate)
    local fall = 0.001 ^ (1 / (self.decay * rate))
    for index = 1, frames do
        block[index] = 0
    end
    for _, note in ipairs(self.notes) do
        local step = note.frequency / rate
        local phase, level, age = note.phase, note.level, note.age
        for index = 1, frames do
            level = age < Synthesizer.attack * rate and math.min(1, level + rise) or level * fall
            block[index] = block[index] + sample(wave, phase) * level * 0.25
            phase = (phase + step) % 1
            age = age + 1
        end
        note.phase, note.level, note.age = phase, level, age
    end
    for index = #self.notes, 1, -1 do
        if self.notes[index].level < 0.001 and self.notes[index].age > Synthesizer.attack * rate then
            table.remove(self.notes, index)
        end
    end
end

function Synthesizer:update(dt)
    Synthesizer.super.update(self, dt)
    self.elapsed = self.elapsed + dt
    if self.playing then
        self.beatClock = self.beatClock + dt
        while self.beatClock >= Synthesizer.beat do
            self.beatClock = self.beatClock - Synthesizer.beat
            self:pluck(Synthesizer.melody[self.step])
            self.step = self.step % #Synthesizer.melody + 1
        end
    end

    -- The script fills what the voice used since the last frame, so the ring stays a twentieth of a second ahead of it.
    local frames = math.max(0, Synthesizer.ahead - self.stream.buffered)
    if frames > 0 then
        self:synthesize(frames)
        local taken = self.stream:push(self.block, frames)
        self.pushed = self.pushed + taken
        self.dropped = self.dropped + frames - taken
        self:checkLatest(self.block[frames])
    end
    self:check()

    if AudioTest.locked() then
        self:status('The output waits for the first click, tap or key on the page, and the stream fills up until then.')
    else
        self:status(string.format('%s sounding, %d frames ahead of the voice, %s.', AudioTest.count(#self.notes, 'note', 'notes'), self.stream.buffered, AudioTest.count(self.stream.underruns, 'underrun', 'underruns')))
    end
end

-- The newest value that the stream hands back is the last sample that the script pushed.
function Synthesizer:checkLatest(last)
    local count = self.stream:read(self.latest)
    if count == 0 then
        return
    end
    local newest = self.latest[count]
    self.results:set('latest', newest == last and 'pass' or 'fail', 'The stream hands back what the script pushed', string.format('The newest of the %d samples that the stream holds is %.5f, and the last sample that the script pushed is %.5f.', count, newest, last))
end

function Synthesizer:check()
    if self.elapsed < Synthesizer.settle then
        return
    end
    self.results:set('fed', self.dropped == 0 and 'pass' or 'fail', 'Every push fits the ring', string.format('The script pushed %d frames once a frame and the ring dropped %d of them.', self.pushed, self.dropped))
    self.results:set('underruns', 'info', 'Underruns of the voice', string.format('The voice found the ring short %s.', AudioTest.count(self.stream.underruns, 'time', 'times')))
end

function Synthesizer:draw(area)
    local left, top = 48, 64
    local width = area.width - left * 2
    local keysHeight = math.min(180, area.height * 0.3)
    local waveTop = top + keysHeight + 72
    local waveHeight = area.height - waveTop - 40

    -- The keys of the octave, lit by the level of the notes that sound on them.
    Test.caption('Keys', left, 20, {size = 24, color = Test.ink})
    local keyWidth = width / #Synthesizer.keys
    for index, key in ipairs(Synthesizer.keys) do
        local level = 0
        for _, note in ipairs(self.notes) do
            if note.key == index then
                level = math.max(level, note.level)
            end
        end
        local x = left + (index - 1) * keyWidth
        graphics2d.drawShape({x + 4, top, keyWidth - 8, keysHeight}, {radius = 10, color = Test.surface, borderWidth = 1, borderColor = Test.line, layer = 1})
        if level > 0.01 then
            graphics2d.drawShape({x + 4, top + keysHeight * (1 - level), keyWidth - 8, keysHeight * level}, {radius = 10, color = Test.accent, layer = 2})
        end
        Test.caption(key[1], x + keyWidth / 2, top + keysHeight - 32, {size = 22, color = Test.ink, anchor = {0.5, 0}, layer = 3})
    end

    -- The newest samples of the stream as one line around the middle of their panel.
    Test.caption('Waveform', left, waveTop - 40, {size = 24, color = Test.ink})
    graphics2d.drawShape({left, waveTop, width, waveHeight}, {radius = 12, color = Test.surface, borderWidth = 1, borderColor = Test.line})
    local middle = waveTop + waveHeight / 2
    graphics2d.drawLine(left, middle, left + width, middle, 1, Test.line, {layer = 1})
    local count = self.stream:read(self.latest)
    if count > 1 then
        local shown = math.min(count, 1200)
        local first = count - shown + 1
        local points = {}
        for index = first, count, 3 do
            points[#points + 1] = left + width * (index - first) / (shown - 1)
            points[#points + 1] = middle - (waveHeight / 2 - 8) * math.max(-1, math.min(1, self.latest[index] * 2))
        end
        graphics2d.drawStroke(points, {width = 2, color = Test.green, join = 'round', layer = 2})
    end
    AudioTest.lockNote(area.width - 48, 12)
end

return Synthesizer
