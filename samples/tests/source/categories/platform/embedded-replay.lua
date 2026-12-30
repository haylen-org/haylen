-- Record and replay: a small app inside the project moves a ball by the seconds of its frames and leaves a dot at every press. The test records the input of the app for two seconds, starts the app again, plays the recording on it and compares the last frame of both runs, which show the same picture.
local embedded = require('haylen.embedded')
local haylen = require('haylen')
local storage = require('haylen.storage')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local EmbeddedReplay = haylen.class('EmbeddedReplay', Test)

EmbeddedReplay.folder = 'embedded-replay'
EmbeddedReplay.seconds = 2
EmbeddedReplay.width = 480
EmbeddedReplay.height = 320
EmbeddedReplay.manifest = {name = 'Replayed App', identifier = 'com.haylen.app.replayed', design = {width = 480, height = 320, scaling = 'fit'}, clearColor = '#FF14324A'}
EmbeddedReplay.main = [[
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')

-- The ball goes around by the seconds of the frames alone, so the same seconds take it to the same place.
local App = {seconds = 0, dots = {}}

function App.mark(event)
    App.dots[#App.dots + 1] = {x = event.x, y = event.y}
end

input.on('mouseDown', App.mark)
input.on('touchBegan', App.mark)

function update(dt)
    App.seconds = App.seconds + dt
end

function render()
    graphics2d.beginScreen()
    for _, dot in ipairs(App.dots) do
        graphics2d.drawCircle(dot.x, dot.y, 14, '#FF7BC67B')
    end
    graphics2d.drawCircle(240 + math.cos(App.seconds * 2) * 150, 160 + math.sin(App.seconds * 2) * 90, 24, '#FFE8A33D')
end
]]

EmbeddedReplay.code = [[
app:startRecording()
local recording = app:stopRecording()
local reference = app:captureAsync():await()
app:restart()
local image = app:playAsync(recording, {capture = true, owner = self}):await()
local result = image:compare(reference, {tolerance = 2, share = 0.001})
print(result.matches, result.differing)]]

function EmbeddedReplay:enter()
    self.results = Results(self.entry.code)
    storage.writeJson(EmbeddedReplay.folder .. '/haylen.json', EmbeddedReplay.manifest)
    storage.writeText(EmbeddedReplay.folder .. '/source/main.lua', EmbeddedReplay.main)
    self.app = embedded.newRuntime(storage.root() .. '/' .. EmbeddedReplay.folder, {width = EmbeddedReplay.width, height = EmbeddedReplay.height, pixelDensity = 2, owner = self})
    self.app:on('error', function(report) self.results:set('record', 'fail', 'The input of the app records', report.message) end, {owner = self})

    -- The app keeps its size inside the view, since the positions of a recording count in the pixels of one size.
    self:frame{
        hint = 'Press the app while it records to leave dots, which the replay leaves again. "Record again" starts over.',
        fixed = true,
        content = {ui.row{grow = 1, gap = 24, align = 'stretch',
            ui.runtimeView{id = 'app', runtime = self.app.id, fit = 'contain', grow = 1, align = 'stretch', keys = {'escape'}, actions = {'uiCancel'},
                onKey = function(event) self:leave(event.down) end,
                onAction = function(event) self:leave(event.down) end,
            },
            ui.column{width = 520, gap = 16, align = 'stretch',
                self.results:view('What the replay showed'),
                ui.button{id = 'again', text = 'Record again', enabled = false, onClick = function() self:record() end},
            },
        }},
    }
    -- The app beside the button keeps the directions that reach it, so the way down from Back goes to the button.
    self:set('back', {focusDown = 'again'})
    self.results:show(self.gui)
    self:record()
end

function EmbeddedReplay:leave(down)
    if down then
        self:cancel()
    end
end

-- Records a run of the app from its start, whose last frame is the reference of the replay.
function EmbeddedReplay:record()
    self.gui:set('again', {enabled = false})
    self.results:set('record', 'waiting', 'The input of the app records', string.format('The app records for %d seconds. Press it to leave dots.', EmbeddedReplay.seconds))
    self.results:set('play', 'waiting', 'The recording plays to its end', 'The replay starts after the recording.')
    self.results:set('compare', 'waiting', 'Both runs end in the same picture', 'The comparison follows the replay.')
    if self.app.state ~= 'stopped' then
        self.app:stop()
    end
    self.app:start()
    self.app:startRecording()
    timer.after(EmbeddedReplay.seconds, function() self:replay(self.app:stopRecording()) end, {owner = self})
end

function EmbeddedReplay:replay(recording)
    self.results:set('record', 'pass', 'The input of the app records', string.format('The recording holds %d frames of %.2f seconds in %d bytes.', recording.frames, recording.duration, #recording:encode()))
    haylen.spawn(function()
        self:compare(recording)
        self.gui:set('again', {enabled = true})
    end, {owner = self})
end

-- Plays the recording on the app started again and compares its last picture with the one of the recorded run.
function EmbeddedReplay:compare(recording)
    local reference, failure = self.app:captureAsync({owner = self}):await()
    if not reference then
        self.results:set('compare', 'fail', 'Both runs end in the same picture', failure)
        return
    end
    self.app:restart()
    local image, problem = self.app:playAsync(embedded.decodeRecording(recording:encode()), {capture = true, owner = self}):await()
    if not image then
        self.results:set('play', 'fail', 'The recording plays to its end', problem)
        return
    end
    self.results:set('play', 'pass', 'The recording plays to its end', 'Every recorded frame played on the app that started again.')
    local result = image:compare(reference, {tolerance = 2, share = 0.001})
    self.results:set('compare', result.matches and 'pass' or 'fail', 'Both runs end in the same picture', string.format('%d pixels differ, by at most %d of 255.', result.differing, result.largest))
end

return EmbeddedReplay
