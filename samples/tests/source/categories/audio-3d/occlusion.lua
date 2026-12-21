-- Walls and rooms: a speaker plays music in a hall behind a wall while a listener walks along a path in front of it, which the person can stop and drag anywhere instead. A sound occlusion of the 3D physics casts rays from the listener to the speaker after every step and muffles the voice by the share that the wall blocks, and a zone of the hall routes the voice to a bus whose early reflections and reverb make the room. The checks read the occlusion of the voice through `voice.occlusion`, the blocked share through `occlusion:blocked` and the bus through `voice.bus`.
local audio = require('haylen.audio')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local AudioStage3D = require('categories.audio-3d.audio-stage')
local Results = require('harness.results')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')
local sounds = require('categories.audio.sounds')

local Occlusion = haylen.class('Occlusion', AudioStage3D)

Occlusion.yaw = math.rad(-35)
Occlusion.pitch = math.rad(38)

-- The speaker stands in the hall and faces along positive `z`, toward the path of the listener.
Occlusion.speakerAt = m.vec3(0, AudioStage3D.earHeight, -3)
Occlusion.aim = m.vec3(0, 0, 1)

-- The wall between the hall and the path: its center and its size in meters.
Occlusion.wallAt = m.vec3(0, 1.2, -1)
Occlusion.wallSize = m.vec3(2.4, 2.4, 0.2)

-- The hall around the speaker, a box zone with its center and its half extents in meters.
Occlusion.hallAt = m.vec3(0, 1.5, -3.5)
Occlusion.hallHalf = m.vec3(3, 1.5, 2)

-- The path of the listener along `x` at a depth of `z`, from one end to the other, and its speed in meters a second.
Occlusion.pathDepth = 2
Occlusion.pathReach = 4
Occlusion.walkSpeed = 1.2

-- The name of the bus of the hall, which the test adds once and keeps for the next runs.
Occlusion.hallBus = 'hall'

-- The largest gap between the occlusion of the voice and the blocked share times the strength that still passes.
Occlusion.tolerance = 0.001

-- The box of the speaker on its stand, which its label stays off.
Occlusion.speakerBox = m.box3d({-0.25, 0, -3.25}, {0.25, 1.9, -2.75})

function Occlusion:enter()
    self.direct = 0.85
    self.reverb = 0.4
    self.smoothing = 0.15
    self.hallOn = true
    self.walking = true
    self.walkPhase = 0
    self.listenerAt = m.vec3(-Occlusion.pathReach, 0, Occlusion.pathDepth)
    self.worst = 0
    self.results = Results(self.entry.code)

    local reach = Occlusion.pathReach + 0.4
    self:look({bounds = m.box3d({-reach, 0, -5.5}, {reach, 2.6, Occlusion.pathDepth + 0.4})})
    self:ground()
    self:buildRoom()
    self:buildSound()

    self.figure = self:addFigure()
    self.listener = self:placeFigure(self.figure, self.listenerAt, Occlusion.speakerAt - self.listenerAt)
    audio.setListener(self.listener)
    self:label({text = 'Speaker', at = Occlusion.speakerAt + m.vec3(0, 0.3, 0), around = Occlusion.speakerBox, side = 'left'})
    self:label({text = 'Wall', at = Occlusion.wallAt + m.vec3(0, 1.3, 0), side = 'right'})
    self:legend({{'glass', 'Hall zone'}, {'stone', 'Wall'}, {'accent', 'Path'}})

    local path = m.box3d({-reach, 0.05, Occlusion.pathDepth - 1}, {reach, 0.05, Occlusion.pathDepth + 0.4})
    self:addHandle({id = 'listener', text = 'Listener', color = Test.warm, box = path, get = function() return self.listenerAt + m.vec3(0, 0.05, 0) end, set = function(point) self:moveListener(point) end})
    self:frame({
        hint = 'The wall muffles the speaker while it hides it from the listener, by the share of the rays that it blocks, and the hall around the speaker routes the music to a bus with early reflections and reverb. The listener walks along the path, and dragging the listener stops the walk.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Direct occlusion', ui.slider{id = 'direct', min = 0, max = 1, step = 0.05, value = self.direct, showValue = true, decimals = 2, onChange = function(event) self.occlusion.direct = event.value self.direct = event.value end}},
            ui.formField{label = 'Reverb occlusion', ui.slider{id = 'reverb', min = 0, max = 1, step = 0.05, value = self.reverb, showValue = true, decimals = 2, onChange = function(event) self.occlusion.reverb = event.value self.reverb = event.value end}},
            ui.formField{label = 'Smoothing, in seconds', ui.slider{id = 'smoothing', min = 0, max = 1, step = 0.05, value = self.smoothing, showValue = true, decimals = 2, onChange = function(event) self.occlusion.smoothing = event.value self.smoothing = event.value end}},
            ui.toggle{id = 'hall', text = 'The hall zone', checked = self.hallOn, onChange = function(event) self:setHall(event.checked) end},
            ui.toggle{id = 'walk', text = 'Walk along the path', checked = self.walking, onChange = function(event) self:setWalking(event.checked) end},
        },
    })
end

-- The floor of the hall, the wall on its open side, the stand of the speaker and the path, with the static body of the wall in the physics world of the pane.
function Occlusion:buildRoom()
    local world = self:renderWorld()
    local box = shapes.box(1)
    world:add({mesh = box, materials = {self:material('glass', {alphaMode = 'blend', opacity = 0.35})}, castsShadows = false, transform = m.compose({Occlusion.hallAt.x, 0.01, Occlusion.hallAt.z}, nil, {Occlusion.hallHalf.x * 2, 0.02, Occlusion.hallHalf.z * 2})})
    world:add({mesh = box, materials = {self:material('stone')}, transform = m.compose(Occlusion.wallAt, nil, Occlusion.wallSize)})
    world:add({mesh = box, materials = {self:material('accent')}, castsShadows = false, transform = m.compose({0, 0.01, Occlusion.pathDepth}, nil, {Occlusion.pathReach * 2 + 0.6, 0.02, 0.5})})
    world:add({mesh = parts.cylinder(), materials = {self:material('metal')}, transform = m.compose({Occlusion.speakerAt.x, 0.7, Occlusion.speakerAt.z}, nil, {0.06, 1.4, 0.06})})
    local speaker = self:addSpeaker(0.5)
    self:placeSpeaker(speaker, Occlusion.speakerAt, Occlusion.aim)

    self.physics = physics3d.world(self:nodesWorld(), {gravity = {0, 0, 0}})
    self.physics:addBody({type = 'static', shape = physics3d.newBox({Occlusion.wallSize.x, Occlusion.wallSize.y, Occlusion.wallSize.z}), position = Occlusion.wallAt})
end

-- The bus of the hall with its effects, the music of the speaker, the occlusion that follows it and the zone of the hall.
function Occlusion:buildSound()
    local known = false
    for _, name in ipairs(audio.buses()) do
        known = known or name == Occlusion.hallBus
    end
    if not known then
        audio.addBus(Occlusion.hallBus)
    end
    self.reflections = audio.newEffect('earlyReflections', {roomSize = 8, damping = 0.4, wet = 0.6})
    self.room = audio.newEffect('reverb', {roomSize = 0.7, damping = 0.4, wet = 0.35})
    audio.addBusEffect(Occlusion.hallBus, self.reflections)
    audio.addBusEffect(Occlusion.hallBus, self.room)

    self.voice = self:play(sounds.track('audio/music/lively-loop.mp3'), {loop = true, position = Occlusion.speakerAt, direction = Occlusion.aim})
    self.occlusion = self.physics:addSoundOcclusion({direct = self.direct, reverb = self.reverb, smoothing = self.smoothing})
    self.occlusion:add(self.voice)
    self:setHall(self.hallOn)
end

-- The zone of the hall routes the voices inside it to the bus of the hall, and goes when the toggle turns it off.
function Occlusion:setHall(value)
    self.hallOn = value
    if value and not self.hall then
        self.hall = audio.addZone({center = Occlusion.hallAt, halfExtents = Occlusion.hallHalf, bus = Occlusion.hallBus, owner = self})
    elseif not value and self.hall then
        self.hall:remove()
        self.hall = nil
    end
end

-- The walk goes on from where the listener stands.
function Occlusion:setWalking(value)
    self.walking = value
    if value then
        self.walkPhase = math.asin(m.clamp(self.listenerAt.x / Occlusion.pathReach, -1, 1))
    end
end

-- Dragging the listener stops the walk, and the listener keeps out of the wall and the hall.
function Occlusion:moveListener(point)
    if self.walking then
        self.walking = false
        self:set('walk', {checked = false})
    end
    local reach = Occlusion.pathReach
    self.listenerAt = m.vec3(m.clamp(point.x, -reach, reach), 0, m.clamp(point.z, Occlusion.pathDepth - 1, Occlusion.pathDepth + 0.4))
end

function Occlusion:heardMix()
    return self.voice.spatialMix
end

function Occlusion:source()
    local lines = {
        string.format('occlusion = world:addSoundOcclusion({direct = %.2f, reverb = %.2f, smoothing = %.2f})', self.direct, self.reverb, self.smoothing),
        'occlusion:add(speaker)',
        self.hallOn and "hall = audio.addZone({center = {0, 1.5, -3.5}, halfExtents = {3, 1.5, 2}, bus = 'hall'})" or '-- The hall zone is off, so the speaker plays on its own bus.',
    }
    return table.concat(lines, '\n')
end

-- The occlusion of the voice is the blocked share of the rays times each strength, so a check compares them every frame, and passes once the wall hid the speaker whole and once the listener heard it in the open.
function Occlusion:check(blocked, heard)
    local strengths = self.stepStrengths or {direct = 0, reverb = 0}
    local gap = math.max(math.abs(heard.direct - blocked * strengths.direct), math.abs(heard.reverb - blocked * strengths.reverb))
    if gap > self.worst or not self.strengthChecked then
        self.strengthChecked = true
        self.worst = math.max(self.worst, gap)
        self.results:set('strength', self.worst <= Occlusion.tolerance and 'pass' or 'fail', 'The occlusion follows the blocked share', string.format('The largest gap between the occlusion of the voice and the blocked share times the strengths is %.5f.', self.worst))
    end
    if blocked > 0.99 and not self.hiddenHeard then
        self.hiddenHeard = true
        self.results:set('hidden', 'pass', 'The wall hides the speaker', string.format('Every ray from the listener at %.1f meters along the path meets the wall, and the direct occlusion is %.2f.', self.listenerAt.x, heard.direct))
    end
    if blocked < 0.01 and not self.openHeard then
        self.openHeard = true
        self.results:set('open', 'pass', 'The speaker sounds in the open', string.format('No ray from the listener at %.1f meters along the path meets the wall, and the direct occlusion is %.2f.', self.listenerAt.x, heard.direct))
    end
    local routed = self.voice.bus == Occlusion.hallBus
    if self.hallOn and routed and not self.hallHeard then
        self.hallHeard = true
        self.results:set('hall', 'pass', 'The hall routes the speaker to its bus', 'The voice of the speaker plays on the bus "hall" while the zone holds it.')
    end
end

-- The strengths of the last step set the occlusion that the next update reads, even when a slider changed them since.
function Occlusion:fixedUpdate(step)
    self.physics:step(step)
    self.stepStrengths = {direct = self.occlusion.direct, reverb = self.occlusion.reverb}
end

function Occlusion:update(dt)
    Occlusion.super.update(self, dt)
    if self.walking then
        self.walkPhase = self.walkPhase + Occlusion.walkSpeed / Occlusion.pathReach * dt
        self.listenerAt = m.vec3(math.sin(self.walkPhase) * Occlusion.pathReach, 0, Occlusion.pathDepth)
    end
    self.listener = self:placeFigure(self.figure, self.listenerAt, Occlusion.speakerAt - self.listenerAt)
    audio.setListener(self.listener)

    local blocked = self.occlusion:blocked(self.voice)
    local heard = self.voice.occlusion
    self:check(blocked, heard)

    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
    self:status(string.format('The wall blocks %d percent of the rays. Direct occlusion %.2f, reverb occlusion %.2f, bus "%s".', math.floor(blocked * 100 + 0.5), heard.direct, heard.reverb, self.voice.bus or 'none'))
end

-- The effects of the hall leave its bus, which stays for the next run of the test.
function Occlusion:exit()
    Occlusion.super.exit(self)
    audio.removeBusEffect(Occlusion.hallBus, self.reflections)
    audio.removeBusEffect(Occlusion.hallBus, self.room)
    self.occlusion:destroy()
end

return Occlusion
