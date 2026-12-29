-- Binaural: a crackling fire circles the head of the listener, rises above it and below it or passes close to an ear, played through the responses of the ears or panned to the speakers, with the direction and the distance it plays from drawn from above and from the side.
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AudioTest = require('categories.audio.audio-test')
local sounds = require('categories.audio.sounds')
local Test = require('harness.test')

local Binaural = haylen.class('Binaural', AudioTest)

local kModels = {{id = 'auto', text = 'Auto'}, {id = 'hrtf', text = 'Around the head'}, {id = 'speakers', text = 'Speakers'}}
local kPaths = {{id = 'circle', text = 'Circle'}, {id = 'rise', text = 'Above and below'}, {id = 'near', text = 'Near the ears'}}
-- The meters from the head of each path, and the turns that each path takes in a second at a speed of 1.
local kDistances = {circle = 1.5, rise = 1.5, near = 0.25}
local kTurns = 0.1
-- The ring of the top view and of the side view stands for 2 meters around the head.
local kViewMeters = 2
local kCode = [[
local voice = audio.play(fire, {loop = true, position = {0, 0, -1.5}, panningModel = 'hrtf'})
voice.position = m.vec3(x, y, z)  -- Meters around the listener, who faces -z.
voice.panningModel = 'auto'       -- Around the head while headphones play the mix.
print(audio.headphones(), voice.spatialMix.elevation)]]

function Binaural:enter()
    self.model = 'hrtf'
    self.path = 'circle'
    self.speed = 1
    self.angle = 0
    self.voice = audio.play(sounds.get('audio/ambient/fire-loop.ogg'), {loop = true, volume = 0.9, position = {0, 0, -kDistances.circle}, panningModel = self.model})
    self:frame({
        code = kCode,
        hint = 'Listen on headphones, and change how the fire plays, the path it takes and its speed.',
        focus = 'model',
        controls = {
            ui.formField{label = 'Plays', ui.segmentedControl{id = 'model', items = kModels, selected = self.model, onChange = function(event)
                self.model = event.selected
                self.voice.panningModel = event.selected
            end}},
            ui.formField{label = 'Path', ui.segmentedControl{id = 'path', items = kPaths, selected = self.path, onChange = function(event) self.path = event.selected end}},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = 0, max = 3, step = 0.25, value = self.speed, showValue = true, onChange = function(event) self.speed = event.value end}},
        },
    })
end

function Binaural:exit()
    Binaural.super.exit(self)
    self.voice:stop({fadeOut = 0.2})
end

-- The direction of the fire on its path, with the azimuth growing to the right and the elevation growing upward, in radians.
function Binaural:direction()
    if self.path == 'rise' then
        return self.angle * 0.5, math.sin(self.angle) * math.pi / 3
    end
    return self.angle, 0
end

function Binaural:update(dt)
    Binaural.super.update(self, dt)
    self.angle = self.angle + dt * self.speed * kTurns * math.pi * 2
    local azimuth, elevation = self:direction()
    local distance = kDistances[self.path]
    local level = distance * math.cos(elevation)
    self.voice.position = m.vec3(level * math.sin(azimuth), distance * math.sin(elevation), -level * math.cos(azimuth))

    local mix = self.voice.spatialMix
    if AudioTest.locked() then
        self:status('The output waits for the first click, tap or key on the page, and the fire stays silent until then.')
    else
        local headphones = audio.headphones()
        self:status(string.format('Headphones %s. The fire plays %s from %d° around, %d° up and %.2f m away.', headphones, self:playsAround(headphones) and 'around the head' or 'on the speakers', math.floor(math.deg(mix.azimuth) + 0.5), math.floor(math.deg(mix.elevation) + 0.5), mix.distance))
    end
end

-- Tells whether the fire plays through the responses of the ears, which the model `auto` does only while the platform reports headphones.
function Binaural:playsAround(headphones)
    if self.model == 'auto' then
        return headphones == 'connected' and audio.channels() == 2
    end
    return self.model == 'hrtf' and audio.channels() == 2
end

-- Draws a head seen from above or from the side, facing up on the screen, with its ears or its nose.
function Binaural.head(x, y, radius, side)
    graphics2d.drawCircle(x, y, radius, Test.ink, {layer = 2})
    if side then
        graphics2d.drawShape({x + radius * 0.8, y - radius * 0.2, radius * 0.5, radius * 0.4}, {radius = radius * 0.2, color = Test.ink, layer = 2})
        return
    end
    graphics2d.drawShape({x - radius * 0.2, y - radius * 1.3, radius * 0.4, radius * 0.5}, {radius = radius * 0.2, color = Test.ink, layer = 2})
    graphics2d.drawCircle(x - radius, y, radius * 0.3, Test.accent, {layer = 3})
    graphics2d.drawCircle(x + radius, y, radius * 0.3, Test.warm, {layer = 3})
end

-- Draws one view: a ring of 2 meters around the head, the fire where it sounds from and the line from the head to it.
function Binaural:drawView(title, x, y, radius, across, up, side)
    Test.caption(title, x, y - radius - 56, {size = 24, color = Test.ink, anchor = {0.5, 0}})
    graphics2d.drawCircle(x, y, radius, Test.surface, {layer = 0})
    graphics2d.drawRing(x, y, radius, 2, Test.line, {layer = 1})
    graphics2d.drawRing(x, y, radius * 0.5, 1, Test.line, {layer = 1})
    Binaural.head(x, y, radius * 0.09, side)
    local scale = radius / kViewMeters
    local fireX, fireY = x + across * scale, y - up * scale
    graphics2d.drawLine(x, y, fireX, fireY, 2, Test.muted, {layer = 1})
    graphics2d.drawCircle(fireX, fireY, 14, Test.warm, {layer = 4})
end

function Binaural:draw(area)
    local azimuth, elevation = self:direction()
    local distance = kDistances[self.path]
    local level = distance * math.cos(elevation)
    local radius = math.min(area.width / 4 - 40, area.height / 2 - 80)
    local top = area.height / 2 + 24

    -- From above the listener faces up the screen with the right ear on the right, and from the side the listener faces right.
    self:drawView('From above', area.width * 0.27, top, radius, level * math.sin(azimuth), level * math.cos(azimuth), false)
    self:drawView('From the side', area.width * 0.73, top, radius, level * math.cos(azimuth), distance * math.sin(elevation), true)
    AudioTest.lockNote(area.width - 48, 12)
end

return Binaural
