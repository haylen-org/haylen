-- The base of the tests of 3D audio: the 3D stage with the sounds of the tests, which preload while the transition covers the screen, the figure of a person whose head carries a left ear, a right ear and a nose that points where it faces, speakers that face a direction, and a band over the view with what each ear hears. The test puts the listener of audio on the head of the figure, and the base stops the voices of the test and puts the listener back when the test ends.
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local text = require('haylen.text')
local ui = require('haylen.ui')

local AudioTest = require('categories.audio.audio-test')
local SoundCheck = require('harness.sound-check')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local AudioStage3D = haylen.class('AudioStage3D', Stage3D)

-- The height of the ears of a person who stands and the radius of the head, in meters.
AudioStage3D.earHeight = 1.6
AudioStage3D.headRadius = 0.14

-- The names of the palette of the stage that paint the left ear and the right ear, which their meters in the band take too.
AudioStage3D.leftEar = 'body'
AudioStage3D.rightEar = 'accent'

-- The width of the pill of each meter in the band, in the units of the screen.
AudioStage3D.meterWidth = 110

function AudioStage3D:init(entry)
    AudioStage3D.super.init(self, entry)
    self.voices = {}
    self:needBand()
end

-- The sounds of the audio tests preload while the transition covers the screen.
function AudioStage3D:load(context)
    context:preloadAsync('audio'):await()
end

-- Every test of 3D audio plays a sound by itself as it opens, which the automatic run listens for.
function AudioStage3D:frame(options)
    AudioStage3D.super.frame(self, options)
    SoundCheck.expect(self)
end

-- Plays a sound that the test keeps until it ends.
function AudioStage3D:play(sound, options)
    local voice = audio.play(sound, options)
    self.voices[#self.voices + 1] = voice
    return voice
end

function AudioStage3D:exit()
    AudioStage3D.super.exit(self)
    for _, voice in ipairs(self.voices) do
        voice:stop({fadeOut = 0.2})
    end
    audio.setListener({})
end

-- Adds the figure of a person who listens: a body, a head, a left and a right ear in the colors of their meters, and a nose that shows where the person faces.
function AudioStage3D:addFigure()
    local world = self:renderWorld()
    local sphere, rod, cone = shapes.sphere(1), parts.cylinder(), parts.cone()
    return {
        body = world:add({mesh = rod, materials = {self:material('soft')}}),
        neck = world:add({mesh = rod, materials = {self:material('stone')}}),
        head = world:add({mesh = sphere, materials = {self:material('stone')}}),
        left = world:add({mesh = sphere, materials = {self:material(AudioStage3D.leftEar)}}),
        right = world:add({mesh = sphere, materials = {self:material(AudioStage3D.rightEar)}}),
        nose = world:add({mesh = cone, materials = {self:material('bad')}}),
    }
end

-- Stands the figure on the ground at `position` facing the level direction `facing`, and returns the listener of audio on its head, which faces the same way.
function AudioStage3D:placeFigure(figure, position, facing)
    local up = m.vec3(0, 1, 0)
    local forward = m.vec3(facing.x, 0, facing.z):normalized()
    local right = forward:cross(up)
    local head = m.vec3(position.x, AudioStage3D.earHeight, position.z)
    local radius = AudioStage3D.headRadius
    figure.body.transform = m.compose({position.x, 0.675, position.z}, nil, {0.36, 1.35, 0.36})
    figure.neck.transform = m.compose({position.x, 1.42, position.z}, nil, {0.1, 0.16, 0.1})
    figure.head.transform = m.compose(head, nil, {radius, radius, radius})
    figure.left.transform = m.compose(head - right * radius, nil, {0.035, 0.06, 0.045})
    figure.right.transform = m.compose(head + right * radius, nil, {0.035, 0.06, 0.045})
    figure.nose.transform = m.compose(head + forward * (radius * 0.8), m.rotationBetween(up, forward), {0.07, 0.12, 0.07})
    return {position = head, forward = forward, up = up}
end

-- Adds a speaker: a cabinet with a woofer and a tweeter on its front, `size` meters tall.
function AudioStage3D:addSpeaker(size)
    local world = self:renderWorld()
    local rod = parts.cylinder()
    return {
        size = size,
        cabinet = world:add({mesh = shapes.box(1), materials = {self:material('wood')}}),
        woofer = world:add({mesh = rod, materials = {self:material('rubber')}}),
        tweeter = world:add({mesh = rod, materials = {self:material('metal')}}),
    }
end

-- Places the middle of the speaker at `position` with its front toward `direction`.
function AudioStage3D:placeSpeaker(speaker, position, direction)
    local size = speaker.size
    local placement = m.compose(position, m.lookRotation(direction:normalized()))
    -- The front of the cabinet looks along negative `z`, and each driver is a disc turned from the axis `y` of the cylinder onto that axis.
    local facing = m.rotationBetween(m.vec3(0, 1, 0), m.vec3(0, 0, -1))
    speaker.cabinet.transform = placement * m.compose({0, 0, 0}, nil, {size * 0.7, size, size * 0.6})
    speaker.woofer.transform = placement * m.compose({0, -size * 0.14, -size * 0.3}, facing, {size * 0.5, size * 0.04, size * 0.5})
    speaker.tweeter.transform = placement * m.compose({0, size * 0.3, -size * 0.3}, facing, {size * 0.18, size * 0.04, size * 0.18})
end

-- Draws in the band over the view what each ear hears of a voice, from its mix of the last frame: a word with its gain and a pill filled to the gain in the color of the ear.
function AudioStage3D:drawEars(mix)
    local rect = self.orbit.panes[1].rect
    if not rect then
        return
    end
    local middle = rect.y + self.orbit.caption / 2
    local x = rect.x + 10
    local rows = {{'Left ear', mix and mix.left or 0, AudioStage3D.leftEar}, {'Right ear', mix and mix.right or 0, AudioStage3D.rightEar}}
    for _, row in ipairs(rows) do
        local word = string.format('%s %.2f', row[1], row[2])
        Test.caption(word, x, middle, {size = 15, color = Test.ink, anchor = {0, 0.5}, wrap = false, layer = 41})
        x = x + text.measure(nil, word, {size = 15}) + 10
        AudioStage3D.meter(x, middle - 6, AudioStage3D.meterWidth, row[2], Stage3D.legendColor(row[3]))
        x = x + AudioStage3D.meterWidth + 24
    end
end

-- Draws a pill 12 units tall filled to `value` from 0 to 1, whose fill starts as a dot, so both keep round ends.
function AudioStage3D.meter(x, y, width, value, color)
    graphics2d.drawShape({x, y, width, 12}, {radius = 6, color = AudioTest.idle, layer = 41})
    if value > 0 then
        graphics2d.drawShape({x, y, math.max(12, width * math.min(1, value)), 12}, {radius = 6, color = color, layer = 42})
    end
end

-- Room over the lower right corner of the view for a chart of the test, an empty node of the UI that the overlays of the stage take, so the camera frames the subject clear of it. The test draws the chart over the rectangle that `chartArea` gives.
function AudioStage3D.chartRoom(id, width, height)
    return ui.spacer{id = id, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 16, 16, 0}, width = width, height = height}
end

-- The rectangle of the screen of the room of a chart, or `nil` before it laid out.
function AudioStage3D:chartArea(id)
    return self.gui and self.gui:bounds(id)
end

-- Draws the plate of a chart over its room with its title, and returns the rectangle of the plate.
function AudioStage3D:drawChartPlate(id, title)
    local area = self:chartArea(id)
    if not area then
        return nil
    end
    graphics2d.drawShape({area.x, area.y, area.width, area.height}, {radius = 16, color = '#E0141824', borderWidth = 2, borderColor = Test.line, layer = 40})
    Test.caption(title, area.x + 18, area.y + 12, {size = 20, color = Test.ink, wrap = false, maxWidth = area.width - 36, minScale = 0.6, layer = 41})
    return area
end

-- What each ear hears in the band, and the note that a browser keeps the sound locked at the right of the band.
function AudioStage3D:draw()
    self:drawEars(self:heardMix())
    local rect = self.orbit.panes[1].rect
    if rect then
        AudioTest.lockNote(rect.x + rect.width - 10, rect.y + (self.orbit.caption - 44) / 2)
    end
end

-- The mix of the voice whose ears the plate shows. Tests name the voice.
function AudioStage3D:heardMix()
    return nil
end

return AudioStage3D
