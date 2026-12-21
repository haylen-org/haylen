-- A sound cone: a speaker on a stand plays music toward the front, and a listener walks around it, which the person can stop and drag anywhere instead. Inside the inner angle of the cone the listener hears the full gain, outside the outer angle the outer gain, and between them a blend. The person sets the inner angle, the outer angle and the outer gain, and dots on the floor around the speaker draw the gain of every direction. The checks read the gain of the mix through `voice.spatialMix`.
local audio = require('haylen.audio')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AudioStage3D = require('categories.audio-3d.audio-stage')
local Results = require('harness.results')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local sounds = require('categories.audio.sounds')

local Cone = haylen.class('Cone', AudioStage3D)

Cone.yaw = math.rad(-30)
Cone.pitch = math.rad(32)

-- The speaker stands at the middle and faces along positive `z`, toward the camera.
Cone.speakerAt = m.vec3(0, AudioStage3D.earHeight, 0)
Cone.aim = m.vec3(0, 0, 1)

-- The radius and the speed of the walk around the speaker, in meters and in degrees a second.
Cone.walkRadius = 3.6
Cone.walkSpeed = 90

-- The dots of the floor that draw the gain of each direction: how many, how far the dot of no gain and of full gain lie from the speaker, and the names of the palette and of the zones inside the inner angle, between the angles and outside the outer angle.
Cone.dots = 72
Cone.nearest = 0.8
Cone.farthest = 3
Cone.zonePaints = {inside = 'good', between = 'accent', outside = 'bad'}
Cone.zoneNames = {inside = 'inside the inner angle', between = 'between the angles', outside = 'outside the outer angle'}

-- The largest gap between the gain of the mix and the gain that a check expects that still passes.
Cone.gainTolerance = 0.001

-- The box of the speaker on its stand, which its label stays off.
Cone.speakerBox = m.box3d({-0.25, 0, -0.25}, {0.25, 1.9, 0.25})

function Cone:enter()
    self.inner = 60
    self.outer = 180
    self.outerGain = 0.2
    self.outerHighGain = 0.3
    self.walking = true
    self.walkAngle = 0
    self.listenerAt = m.vec3(0, 0, Cone.walkRadius)
    self.worst = 0
    self.zonesHeard = {}
    self.results = Results(self.entry.code)

    local reach = Cone.walkRadius + 0.4
    self:look({bounds = m.box3d({-reach, 0, -reach}, {reach, AudioStage3D.earHeight + 0.3, reach})})
    self:ground()
    local world = self:renderWorld()
    world:add({mesh = parts.cylinder(), materials = {self:material('metal')}, transform = m.compose({0, 0.7, 0}, nil, {0.06, 1.4, 0.06})})
    local speaker = self:addSpeaker(0.5)
    self:placeSpeaker(speaker, Cone.speakerAt, Cone.aim)
    local dot = parts.cylinder()
    self.zoneMaterials = {}
    for zone, paint in pairs(Cone.zonePaints) do
        self.zoneMaterials[zone] = self:material(paint)
    end
    self.marks = {}
    for index = 1, Cone.dots do
        self.marks[index] = {zone = 'inside', instance = world:add({mesh = dot, materials = {self.zoneMaterials.inside}, castsShadows = false})}
    end
    self.figure = self:addFigure()
    self.listener = self:placeFigure(self.figure, self.listenerAt, Cone.speakerAt - self.listenerAt)
    audio.setListener(self.listener)
    self.voice = self:play(sounds.track('audio/music/lively-loop.mp3'), {loop = true, position = Cone.speakerAt, direction = Cone.aim, cone = self:cone()})
    self:placeMarks()
    self:label({text = 'Speaker', at = Cone.speakerAt + m.vec3(0, 0.3, 0), around = Cone.speakerBox, side = 'left'})
    self:legend({{'good', 'Inner angle'}, {'accent', 'Between'}, {'bad', 'Outer angle'}})

    self:addHandle({id = 'listener', text = 'Listener', color = Test.warm, box = m.box3d({-reach, 0.05, -reach}, {reach, 0.05, reach}), get = function() return self.listenerAt + m.vec3(0, 0.05, 0) end, set = function(point) self:moveListener(point) end})
    self:frame({
        hint = 'The speaker sounds at full gain in front, inside the inner angle drawn in green, at the outer gain and muffled by the outer high gain behind, outside the outer angle drawn in red, and blends between them. The listener walks around it, and dragging the listener stops the walk.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Inner angle, in degrees', ui.slider{id = 'inner', min = 0, max = 360, step = 5, value = self.inner, showValue = true, decimals = 0, onChange = function(event) self:setInner(event.value) end}},
            ui.formField{label = 'Outer angle, in degrees', ui.slider{id = 'outer', min = 0, max = 360, step = 5, value = self.outer, showValue = true, decimals = 0, onChange = function(event) self:setOuter(event.value) end}},
            ui.formField{label = 'Outer gain', ui.slider{id = 'outerGain', min = 0, max = 1, step = 0.05, value = self.outerGain, showValue = true, decimals = 2, onChange = function(event) self.outerGain = event.value end}},
            ui.formField{label = 'Outer high gain', ui.slider{id = 'outerHighGain', min = 0, max = 1, step = 0.05, value = self.outerHighGain, showValue = true, decimals = 2, onChange = function(event) self.outerHighGain = event.value end}},
            ui.toggle{id = 'walk', text = 'Walk around the speaker', checked = self.walking, onChange = function(event) self:setWalking(event.checked) end},
        },
    })
end

-- The inner angle never passes the outer one, so moving either slider past the other pushes it along.
function Cone:setInner(value)
    self.inner = value
    if self.outer < value then
        self.outer = value
        self:set('outer', {value = value})
    end
end

function Cone:setOuter(value)
    self.outer = value
    if self.inner > value then
        self.inner = value
        self:set('inner', {value = value})
    end
end

-- The walk goes on from where the listener stands.
function Cone:setWalking(value)
    self.walking = value
    if value then
        local flat = m.vec3(self.listenerAt.x, 0, self.listenerAt.z)
        self.walkAngle = math.atan(flat.x, flat.z)
    end
end

-- Dragging the listener stops the walk, and the listener keeps out of the stand.
function Cone:moveListener(point)
    if self.walking then
        self.walking = false
        self:set('walk', {checked = false})
    end
    local flat = m.vec3(point.x, 0, point.z)
    if flat:length() < 0.6 then
        flat = flat:length() > 1.0e-3 and flat:normalized() * 0.6 or m.vec3(0, 0, 0.6)
    end
    self.listenerAt = flat
end

-- The cone of the voice from the angles of the sliders in degrees.
function Cone:cone()
    return {innerAngle = math.rad(self.inner), outerAngle = math.rad(self.outer), outerGain = self.outerGain, outerHighGain = self.outerHighGain}
end

-- The gain of the cone at an angle from its axis, written out in Lua from the rule of the reference.
function Cone:coneGain(angle)
    local inner, outer = math.rad(self.inner) / 2, math.rad(self.outer) / 2
    if angle <= inner then
        return 1
    elseif angle >= outer then
        return self.outerGain
    end
    return m.lerp(1, self.outerGain, (angle - inner) / (outer - inner))
end

-- The angle between the axis of the speaker and the line from the speaker to the listener, in radians.
function Cone:angleOff()
    local toward = (self.listener.position - Cone.speakerAt):normalized()
    return math.acos(m.clamp(toward:dot(Cone.aim), -1, 1))
end

-- Lays the dots around the speaker, each as far from it as the gain of its direction and in the color of its zone, again only when the cone changes.
function Cone:placeMarks()
    local key = string.format('%g %g %g', self.inner, self.outer, self.outerGain)
    if key == self.marksKey then
        return
    end
    self.marksKey = key
    local inner, outer = math.rad(self.inner) / 2, math.rad(self.outer) / 2
    for index, mark in ipairs(self.marks) do
        local turn = (index - 1) / Cone.dots * math.pi * 2
        local direction = m.vec3(math.sin(turn), 0, math.cos(turn))
        local angle = math.acos(m.clamp(direction:dot(Cone.aim), -1, 1))
        local reach = Cone.nearest + (Cone.farthest - Cone.nearest) * self:coneGain(angle)
        local zone = angle <= inner and 'inside' or (angle >= outer and 'outside' or 'between')
        if zone ~= mark.zone then
            mark.zone = zone
            mark.instance.materials = {self.zoneMaterials[zone]}
        end
        mark.instance.transform = m.compose(direction * reach + m.vec3(0, 0.005, 0), nil, {0.12, 0.01, 0.12})
    end
end

function Cone:heardMix()
    return self.voice.spatialMix
end

function Cone:source()
    local lines = {
        'speaker.emitter = {position = m.vec3(0, 1.6, 0), direction = m.vec3(0, 0, 1),',
        string.format('    cone = {innerAngle = math.rad(%d), outerAngle = math.rad(%d), outerGain = %.2f, outerHighGain = %.2f}}', self.inner, self.outer, self.outerGain, self.outerHighGain),
        string.format('audio.setListener({position = m.vec3(%.1f, 1.6, %.1f), forward = m.vec3(%.2f, 0, %.2f)})', self.listener.position.x, self.listener.position.z, self.listener.forward.x, self.listener.forward.z),
    }
    return table.concat(lines, '\n')
end

-- The mix of the last frame came from the cone and the listener of that frame, which `expected` keeps with the zone of the listener.
function Cone:check(mix)
    local expected = self.expected
    if not mix or not expected then
        return
    end
    local gap = math.abs(mix.gain - expected.gain)
    if gap > self.worst or not self.coneChecked then
        self.coneChecked = true
        self.worst = math.max(self.worst, gap)
        self.results:set('cone', self.worst <= Cone.gainTolerance and 'pass' or 'fail', 'The gain follows the cone', string.format('The largest gap between the gain of the mix and the gain of the distance times the gain of the cone is %.5f.', self.worst))
    end
    if expected.zone ~= 'between' and not self.zonesHeard[expected.zone] and gap <= Cone.gainTolerance then
        self.zonesHeard[expected.zone] = true
        if expected.zone == 'inside' then
            self.results:set('inside', 'pass', 'Inside the inner angle the listener hears the full gain', string.format('At %d degrees from the axis the gain is %.3f, the gain of the distance.', math.floor(math.deg(expected.angle) + 0.5), mix.gain))
        else
            self.results:set('outside', 'pass', 'Outside the outer angle the listener hears the outer gain', string.format('At %d degrees from the axis the gain is %.3f, %.2f times the gain of the distance.', math.floor(math.deg(expected.angle) + 0.5), mix.gain, expected.coneGain))
        end
    end
end

function Cone:update(dt)
    Cone.super.update(self, dt)
    local mix = self.voice.spatialMix
    self:check(mix)

    if self.walking then
        self.walkAngle = (self.walkAngle + math.rad(Cone.walkSpeed) * dt) % (math.pi * 2)
        self.listenerAt = m.vec3(math.sin(self.walkAngle), 0, math.cos(self.walkAngle)) * Cone.walkRadius
    end
    self.listener = self:placeFigure(self.figure, self.listenerAt, Cone.speakerAt - self.listenerAt)
    audio.setListener(self.listener)
    self.voice.emitter = {position = Cone.speakerAt, direction = Cone.aim, cone = self:cone()}
    self:placeMarks()

    local angle = self:angleOff()
    local coneGain = self:coneGain(angle)
    local distanceGain = audio.distanceGain((self.listener.position - Cone.speakerAt):length(), 'world')
    local inner, outer = math.rad(self.inner) / 2, math.rad(self.outer) / 2
    local zone = angle <= inner and 'inside' or (angle >= outer and 'outside' or 'between')
    self.expected = {gain = distanceGain * coneGain, coneGain = coneGain, angle = angle, zone = zone}

    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
    self:status(string.format('The listener is %d degrees off the axis, %s. Gain of the cone %.2f, of the distance %.2f, heard %.3f.', math.floor(math.deg(angle) + 0.5), Cone.zoneNames[zone], coneGain, distanceGain, mix and mix.gain or 0))
end

return Cone
