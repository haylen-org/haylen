-- Sounds: two copies of a music chest whose file brings its song in KHR_audio_emitter and an audio graph of KHR_audio_graph, a lowpass and a gain that the animation of the lid moves, so the song sounds muffled under the lid and clear once the chest is open. The song of each copy comes from the place of its chest and starts by itself. The test places the listener between the chests, moves the time of each lid, plays and pauses the source of each copy through `graphics3d.modelSounds` and turns its drum while it plays.
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local SoundCheck = require('harness.sound-check')
local Stage3D = require('harness.stage3d')

local Sounds = haylen.class('Sounds', Stage3D)

Sounds.file = 'models-3d/chest.glb'
Sounds.source = 'Song'
Sounds.sides = {{id = 'left', text = 'Left chest', x = -1.05}, {id = 'right', text = 'Right chest', x = 1.05}}
Sounds.yaw = math.rad(16)
Sounds.pitch = math.rad(24)

-- The listener stands in front of the gap between the chests and looks at it, so each chest sounds from its own side.
Sounds.listener = {position = m.vec3(0, 0.8, 1.6), forward = m.vec3(0, 0, -1)}

-- The seconds that a lid takes to open and to close again while the test moves it, and the turn of a drum that plays, in radians each second.
Sounds.lidPeriod = 8
Sounds.drumSpeed = 1.2

Sounds.claim = 'Each copy plays the song of its file by itself'

Sounds.code = [[
local chest = assets.load('models-3d/chest.glb'):instantiate(tree)
local sounds = graphics3d.modelSounds(chest)
sounds:play('Song')
local lid = animation3d.animator(chest:component('animator3d'))
lid.clip, lid.paused = 'Lid', true
lid.time = 0.5 -- It moves the lowpass and the gain of the song.]]

function Sounds:enter()
    self.results = Results(self.entry.code)
    self.clock, self.byHand = 0, false
    audio.setListener(Sounds.listener)

    local model = assets.load(Sounds.file)
    local tree = nodes3d.tree(self:nodesWorld())
    self.chests = {}
    local controls = {ui.toggle{id = 'moving', text = 'Lids move by themselves', checked = true, onChange = function(event) self.byHand = not event.checked end}}
    local playing = 0
    for index, side in ipairs(Sounds.sides) do
        local root = model:instantiate(tree, {position = m.vec3(side.x, 0, 0)})
        local lid = animation3d.animator(root:component('animator3d'))
        lid.clip, lid.paused = 'Lid', true
        local chest = {side = side, sounds = graphics3d.modelSounds(root), lid = lid, drum = root:find('Chest/Drum'), turn = 0}
        chest.label = self:label({node = root:find('Chest'), text = side.text, box = m.box3d({-0.65, 0, -0.95}, {0.65, 1.5, 0.45}), side = 'above'})
        self.chests[index] = chest
        playing = playing + (chest.sounds:state(Sounds.source) == 'playing' and 1 or 0)
        controls[#controls + 1] = ui.toggle{id = side.id .. 'Plays', text = side.text .. ' plays', checked = true, onChange = function(event) self:play(chest, event.checked) end}
        controls[#controls + 1] = ui.formField{label = 'Lid of the ' .. side.text:lower(), ui.slider{id = side.id .. 'Lid', min = 0, max = 1, step = 0.05, value = 0, onChange = function(event) self:open(chest, event.value) end}}
    end
    self.results:set('playing', playing == #self.chests and 'pass' or 'fail', Sounds.claim, string.format('%d of %d songs play.', playing, #self.chests))

    self:look({bounds = m.box3d({-1.7, 0, -0.9}, {1.7, 1.4, 0.45})})
    self:ground()
    self:frame({
        hint = 'The model file brings the song and the way the lid muffles it. You hear from the middle in front of the chests, so each song comes from its side. Open and close the lids by hand, and pause one chest while the other plays on.',
        controls = controls,
    })
    SoundCheck.expect(self)
end

function Sounds:play(chest, on)
    if on then
        chest.sounds:play(Sounds.source)
    else
        chest.sounds:pause(Sounds.source)
    end
    self:showCode(chest)
end

-- A hand on one lid stops both from moving by themselves.
function Sounds:open(chest, time)
    self.byHand = true
    self:set('moving', {checked = false})
    chest.lid.time = time
    self:showCode(chest)
end

-- The card shows the calls behind the chest that the person changed last.
function Sounds:showCode(chest)
    self:setCode(table.concat({
        string.format("local chest = assets.load('%s'):instantiate(tree, {position = m.vec3(%.2f, 0, 0)})", Sounds.file, chest.side.x),
        'local sounds = graphics3d.modelSounds(chest)',
        string.format("sounds:%s('%s')", chest.sounds:state(Sounds.source) == 'playing' and 'play' or 'pause', Sounds.source),
        "local lid = animation3d.animator(chest:component('animator3d'))",
        "lid.clip, lid.paused = 'Lid', true",
        string.format('lid.time = %.2f -- It moves the lowpass and the gain of the song.', chest.lid.time),
    }, '\n'))
end

function Sounds:update(dt)
    Sounds.super.update(self, dt)
    if not self.stage then
        return
    end
    self.clock = self.byHand and self.clock or self.clock + dt
    local lines = {}
    for index, chest in ipairs(self.chests) do
        if not self.byHand then
            chest.lid.time = 0.5 - 0.5 * math.cos((self.clock / Sounds.lidPeriod + (index - 1) / 2) * 2 * math.pi)
            self:set(chest.side.id .. 'Lid', {value = chest.lid.time})
        end
        local plays = chest.sounds:state(Sounds.source) == 'playing'
        if plays then
            chest.turn = chest.turn + Sounds.drumSpeed * dt
            chest.drum.rotation = m.fromAxisAngle(m.vec3(1, 0, 0), chest.turn)
        end
        local open = math.floor(chest.lid.time * 100 + 0.5)
        Stage3D.setLabel(chest.label, string.format('%s\n%s, %d%% open', chest.side.text, plays and 'Playing' or 'Paused', open))
        lines[index] = string.format('%s %s, lid %d%% open', chest.side.text, plays and 'plays' or 'is paused', open)
    end
    self:status(table.concat(lines, '   '))
end

function Sounds:exit()
    Sounds.super.exit(self)
    audio.setListener({})
end

return Sounds
