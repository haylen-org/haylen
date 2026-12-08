-- The base of the tests of 3D audio: a stage of 3D whose sounds preload while the transition covers the screen, with a floor, the figure of a person whose head carries a left ear, a right ear and a nose that points where it faces, and speakers that face a direction. The test puts the listener of audio on the head of the figure, and the base stops the voices of the test and puts the listener back when the test ends.
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local AudioTest = require('categories.audio.audio-test')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local AudioStage3D = haylen.class('AudioStage3D', Stage3D)

-- The height of the ears of a person who stands and the radius of the head, in meters.
AudioStage3D.earHeight = 1.6
AudioStage3D.headRadius = 0.14

-- The colors of the left ear and of the right ear, in sRGB for the meshes and as the colors of 2D for their meters.
AudioStage3D.leftEar = {r = 0.56, g = 0.69, b = 1, a = 1}
AudioStage3D.rightEar = {r = 0.95, g = 0.7, b = 0.23, a = 1}
AudioStage3D.leftInk = Test.accent
AudioStage3D.rightInk = Test.warm

function AudioStage3D:init(entry)
    AudioStage3D.super.init(self, entry)
    self.voices = {}
end

-- The sounds of the audio tests preload while the transition covers the screen.
function AudioStage3D:load(context)
    context:preload('audio'):await()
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
        audio.stop(voice, 0.2)
    end
    audio.setListener({})
end

-- Adds a square floor of the size around the point `center` of the ground, the origin by default, to the world of the first pane.
function AudioStage3D:addGround(size, center)
    self:renderWorld():add({mesh = shapes.floor(size), materials = {parts.material('grass', {roughness = 0.9})}, transform = m.compose(center or m.vec3(0, 0, 0))})
end

-- Adds the figure of a person who listens: a body, a head, a left and a right ear in the colors of their meters, and a nose that shows where the person faces.
function AudioStage3D:addFigure()
    local world = self:renderWorld()
    local sphere, rod, cone = shapes.sphere(1), parts.cylinder(), parts.cone()
    return {
        body = world:add({mesh = rod, materials = {parts.material('lilac')}}),
        neck = world:add({mesh = rod, materials = {parts.material('cream')}}),
        head = world:add({mesh = sphere, materials = {parts.material('cream')}}),
        left = world:add({mesh = sphere, materials = {parts.material(AudioStage3D.leftEar)}}),
        right = world:add({mesh = sphere, materials = {parts.material(AudioStage3D.rightEar)}}),
        nose = world:add({mesh = cone, materials = {parts.material('coral')}}),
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
        cabinet = world:add({mesh = shapes.box(1), materials = {parts.material('wood')}}),
        woofer = world:add({mesh = rod, materials = {parts.material('ink', {roughness = 0.4})}}),
        tweeter = world:add({mesh = rod, materials = {parts.material('stone', {metallic = 1, roughness = 0.3})}}),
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

-- Draws a plate at `x`, `y` of the screen with what each ear hears of a voice, from its mix of the last frame.
function AudioStage3D.drawEars(mix, x, y)
    local width = 300
    graphics2d.drawShape({x, y, width, 112}, {radius = 16, color = '#E0141824', borderWidth = 2, borderColor = Test.line, layer = 40})
    local rows = {{'Left ear', mix and mix.left or 0, AudioStage3D.leftInk}, {'Right ear', mix and mix.right or 0, AudioStage3D.rightInk}}
    for index, row in ipairs(rows) do
        local top = y + 14 + (index - 1) * 48
        Test.caption(string.format('%s %.2f', row[1], row[2]), x + 18, top, {size = 18, color = Test.ink, wrap = false, layer = 41})
        AudioStage3D.meter(x + 18, top + 24, width - 36, row[2], row[3])
    end
end

-- Draws a pill 12 units tall filled to `value` from 0 to 1 over the plate, whose fill starts as a dot, so both keep round ends.
function AudioStage3D.meter(x, y, width, value, color)
    graphics2d.drawShape({x, y, width, 12}, {radius = 6, color = AudioTest.idle, layer = 41})
    if value > 0 then
        graphics2d.drawShape({x, y, math.max(12, width * math.min(1, value)), 12}, {radius = 6, color = color, layer = 42})
    end
end

-- The plate and the note that a browser keeps the sound locked, in the top corners of the play area.
function AudioStage3D:draw()
    local stage = self.stage
    AudioStage3D.drawEars(self:heardMix(), stage.x + 16, stage.y + 16)
    AudioTest.lockNote(stage.x + stage.width - 16, stage.y + 16)
end

-- The mix of the voice whose ears the plate shows. Tests name the voice.
function AudioStage3D:heardMix()
    return nil
end

return AudioStage3D
