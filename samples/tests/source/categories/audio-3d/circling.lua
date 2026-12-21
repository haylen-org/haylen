-- A circling voice: a small speaker flies around the head of a listener at the height of the ears, and the gains of the left and the right ear swing as it passes each side. The person sets the radius and the speed of the circle and drags the ring in front of the listener to turn the head, and the swing follows the turn. The checks read the mix of the voice through `audio.spatialMix`.
local audio = require('haylen.audio')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AudioStage3D = require('categories.audio-3d.audio-stage')
local Results = require('harness.results')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local sounds = require('categories.audio.sounds')

local Circling = haylen.class('Circling', AudioStage3D)

Circling.yaw = math.rad(-20)
Circling.pitch = math.rad(30)

-- The box of the figure of the listener, which its label stays off.
Circling.figureBox = m.box3d({-0.25, 0, -0.25}, {0.25, 1.8, 0.25})

-- How far in front of the listener the ring that turns the head lies, and the number of dots that mark the circle on the floor.
Circling.facingReach = 1.5
Circling.dots = 48

-- The largest gap between the pan of the mix and the sine of the azimuth that still passes, and the share of the gain by which one ear must lead the other to count as the side of the voice.
Circling.panTolerance = 0.01
Circling.sideShare = 0.5

function Circling:enter()
    self.radius = 2.5
    self.speed = 120
    self.angle = 0
    self.facing = m.vec3(0, 0, -1)
    self.origin = m.vec3(0, 0, 0)
    self.worstPan = 0
    self.heardSides = {}
    self.results = Results(self.entry.code)

    self.figure = self:addFigure()
    self.speaker = self:addSpeaker(0.35)
    local world = self:renderWorld()
    local dot = parts.cylinder()
    local mark = self:material('scenery')
    self.marks = {}
    for index = 1, Circling.dots do
        self.marks[index] = world:add({mesh = dot, materials = {mark}, castsShadows = false})
    end
    self.listener = self:placeFigure(self.figure, self.origin, self.facing)
    audio.setListener(self.listener)
    self.voice = self:play(sounds.get('audio/generated/pluck-loop.wav'), {loop = true, position = self:voicePosition()})
    self:placeScene()
    self:frameCircle()
    self:label({text = 'Listener', at = self.listener.position + m.vec3(0, 0.2, 0), around = Circling.figureBox, side = 'left'})
    self.voiceLabel = self:label({text = 'Voice', at = self:voicePosition(), size = 0.3})

    self:addHandle({id = 'facing', text = 'Facing', color = Test.warm, box = m.box3d({-Circling.facingReach, 0.05, -Circling.facingReach}, {Circling.facingReach, 0.05, Circling.facingReach}), get = function() return self.origin + self.facing * Circling.facingReach + m.vec3(0, 0.05, 0) end, set = function(point) self:turn(point) end})
    self:frame({
        hint = 'The voice circles the head, and each ear hears it louder on its own side: the right ear while it passes on the right, the left ear on the left, both alike in front and behind. Drag the ring Facing to turn the head, and the swing turns with it. The distance stays the same, so the gain and the pitch hold.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Radius, in meters', ui.slider{id = 'radius', min = 1, max = 8, step = 0.5, value = self.radius, showValue = true, decimals = 1, onChange = function(event) self:setRadius(event.value) end}},
            ui.formField{label = 'Speed, in degrees a second', ui.slider{id = 'speed', min = 0, max = 360, step = 10, value = self.speed, showValue = true, decimals = 0, onChange = function(event) self.speed = event.value end}},
        },
    })
end

-- The circle of the voice with the listener in its middle, which the camera frames whole on a plinth with room around it, again whenever the radius changes.
function Circling:frameCircle()
    local reach = self.radius + 0.3
    self:look({bounds = m.box3d({-reach, 0, -reach}, {reach, AudioStage3D.earHeight + 0.3, reach})})
    if self.plinth then
        self:renderWorld():remove(self.plinth)
    end
    self.plinth = self:ground()
end

function Circling:setRadius(value)
    self.radius = value
    self:frameCircle()
end

-- Where the voice flies now, around the head at the height of the ears.
function Circling:voicePosition()
    local head = self.listener.position
    return head + m.vec3(math.cos(self.angle), 0, math.sin(self.angle)) * self.radius
end

-- Turns the head toward the point of the ring on the floor.
function Circling:turn(point)
    local toward = m.vec3(point.x - self.origin.x, 0, point.z - self.origin.z)
    if toward:length() > 0.1 then
        self.facing = toward:normalized()
    end
end

-- Moves the speaker onto the circle facing the head, and the dots of the floor around the circle of the radius.
function Circling:placeScene()
    local at = self:voicePosition()
    self:placeSpeaker(self.speaker, at, self.listener.position - at)
    for index, dot in ipairs(self.marks) do
        local angle = (index - 1) / Circling.dots * math.pi * 2
        dot.transform = m.compose({math.cos(angle) * self.radius, 0.005, math.sin(angle) * self.radius}, nil, {0.09, 0.01, 0.09})
    end
    if self.voiceLabel then
        self.moveLabel(self.voiceLabel, at)
    end
end

-- The pan that the azimuth of the voice gives: the sine of its angle from the front of the listener, which moves toward the middle within the pan distance of the world.
function Circling:expectedPan(at)
    local offset = at - self.listener.position
    local right = self.listener.forward:cross(self.listener.up)
    local span = math.max(offset:length(), audio.spatialization('world').panDistance)
    return m.clamp(offset:dot(right) / span, -1, 1)
end

-- The azimuth of the voice in degrees, positive to the right of the listener.
function Circling:azimuth(at)
    local offset = at - self.listener.position
    local right = self.listener.forward:cross(self.listener.up)
    return math.deg(math.atan(offset:dot(right), offset:dot(self.listener.forward)))
end

function Circling:heardMix()
    return audio.spatialMix(self.voice)
end

function Circling:source()
    local at = self:voicePosition()
    local mix = audio.spatialMix(self.voice)
    local lines = {
        string.format('local voice = audio.play(pluck, {loop = true, position = m.vec3(%.1f, 1.6, 0)})', self.radius),
        string.format('audio.setListener({position = m.vec3(0, 1.6, 0), forward = m.vec3(%.2f, 0, %.2f)})', self.facing.x, self.facing.z),
        string.format('audio.setPosition(voice, %.1f, 1.6, %.1f) -- %d degrees a second on %.1f meters.', at.x, at.z, self.speed, self.radius),
        string.format('local mix = audio.spatialMix(voice) -- Left %.2f, right %.2f.', mix and mix.left or 0, mix and mix.right or 0),
    }
    return table.concat(lines, '\n')
end

-- The mix of the last frame came from the place of the voice and the listener of that frame, which `expected` keeps.
function Circling:check(mix)
    if not mix or not self.expected then
        return
    end
    local gap = math.abs(mix.pan - self.expected)
    if gap > self.worstPan or not self.panChecked then
        self.panChecked = true
        self.worstPan = math.max(self.worstPan, gap)
        self.results:set('pan', self.worstPan <= Circling.panTolerance and 'pass' or 'fail', 'The pan follows the side of the voice', string.format('The largest gap between the pan of the mix and the sine of the azimuth is %.4f.', self.worstPan))
    end
    local lead = Circling.sideShare * mix.gain
    if mix.right - mix.left > lead and not self.heardSides.right then
        self.heardSides.right = true
        self.results:set('right', 'pass', 'The right ear takes a voice on the right', string.format('At %d degrees to the right, the right ear hears %.2f and the left ear %.2f.', math.floor(self.expectedAzimuth + 0.5), mix.right, mix.left))
    end
    if mix.left - mix.right > lead and not self.heardSides.left then
        self.heardSides.left = true
        self.results:set('left', 'pass', 'The left ear takes a voice on the left', string.format('At %d degrees to the left, the left ear hears %.2f and the right ear %.2f.', math.floor(-self.expectedAzimuth + 0.5), mix.left, mix.right))
    end
end

function Circling:update(dt)
    Circling.super.update(self, dt)
    local mix = audio.spatialMix(self.voice)
    self:check(mix)

    self.angle = (self.angle + math.rad(self.speed) * dt) % (math.pi * 2)
    self.listener = self:placeFigure(self.figure, self.origin, self.facing)
    audio.setListener(self.listener)
    local at = self:voicePosition()
    audio.setPosition(self.voice, at.x, at.y, at.z)
    self:placeScene()
    self.expected = self:expectedPan(at)
    self.expectedAzimuth = self:azimuth(at)

    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
    if mix then
        self:status(string.format('Azimuth %+d degrees, pan %+.2f, left ear %.2f, right ear %.2f, gain of the distance %.2f.', math.floor(self.expectedAzimuth + 0.5), mix.pan, mix.left, mix.right, mix.gain))
    end
end

return Circling
