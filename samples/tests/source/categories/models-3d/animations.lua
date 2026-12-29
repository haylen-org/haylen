-- Animations: a windmill of one glTF file with four animations on its nodes, the sails that spin with linear keys, the cap that sways from side to side, the sheep that hops on a cubic spline and squashes as it lands, and the flag that snaps between its places with step keys. Each animation plays through an animator on the node it moves. The person picks an animation, pauses and plays it, sets its speed, forward or backward, picks how it loops and starts it again.
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Animations = haylen.class('Animations', Stage3D)

Animations.file = 'models-3d/windmill.glb'
-- The grass of the windmill reaches 10 cm under the origin of the file, so the windmill stands that much higher to lie on the plinth instead of sinking into it.
Animations.lift = 0.1

Animations.loops = {{id = 'loop', text = 'Loop'}, {id = 'pingPong', text = 'Ping pong'}, {id = 'once', text = 'Once'}}

-- The words of the labels for the interpolations of the file.
Animations.interpolations = {linear = 'linear', cubicSpline = 'cubic spline', step = 'step'}

-- The room around each animated node that its label stays off, in meters from its origin, so no label covers the sails while they turn.
Animations.rooms = {
    Sails = m.box3d({-1, -1, -1}, {1, 1, 1}),
    Cap = m.box3d({-0.6, -0.4, -0.6}, {0.6, 0.6, 0.6}),
}
Animations.room = m.box3d({-0.25, -0.25, -0.25}, {0.25, 0.25, 0.25})

Animations.code = [[
local clips = animation3d.clipsFromGltf(document)
local component = sails:addComponent('animator3d', {clip = 'Spin'})
local animator = animation3d.animator(component)
animator:addClip(clips[1])
animator.speed = 1.00
animator.loop = 'loop']]

function Animations:enter()
    self.document = gltf.read(Animations.file)
    self.model = Model(self.document, {owner = self, world = self:renderWorld(), position = m.vec3(0, Animations.lift, 0)})
    self.results = Results(self.entry.code)

    -- Each animation of the file moves one node, which plays it through an animator of its own, so every animation plays at once.
    self.clips = {}
    local items = {}
    for index, clip in ipairs(animation3d.clipsFromGltf(self.document)) do
        local source = self.document.animations[index]
        local node = self.model:node(source.channels[1].node)
        local animator = animation3d.animator(node:addComponent('animator3d', {clip = clip.name}))
        animator:addClip(clip)
        local interpolation = source.samplers[1].interpolation
        local room = Animations.rooms[node.name] or Animations.room
        self.clips[index] = {clip = clip, animator = animator, node = node, interpolation = interpolation, index = index, label = self:label({node = node, text = '', box = room})}
        items[index] = {id = clip.name, text = clip.name}
    end
    self.picked = self.clips[1]
    self.start = self.model:find('Sails').worldRotation
    self:look({bounds = m.box3d({-1.6, 0, -1.6}, {2.2, 3.4, 1.6})})
    self:ground()

    self:frame({
        hint = 'Linear keys turn the sails at an even speed, cubic spline keys give the hop of the sheep its ease in and out, and step keys make the flag jump from place to place. A negative speed plays an animation backward, and ping pong turns it around at each end.',
        controls = {
            ui.formField{label = 'Animation', ui.stepper{id = 'clip', items = items, selected = self.picked.clip.name, loop = true, onChange = function(event) self:pick(event.selected) end}},
            ui.toggle{id = 'playing', text = 'Playing', checked = true, onChange = function(event) self.picked.animator.paused = not event.checked end},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = -2, max = 2, step = 0.25, value = 1, showValue = true, onChange = function(event) self.picked.animator.speed = event.value end}},
            ui.formField{label = 'Loop', ui.stepper{id = 'loop', items = Animations.loops, selected = 'loop', loop = true, onChange = function(event) self.picked.animator.loop = event.selected end}},
            ui.button{id = 'restart', text = 'Start again', onClick = function() self:restart() end},
        },
    })
end

-- Shows the controls of the picked animation with its own values.
function Animations:pick(name)
    for _, entry in ipairs(self.clips) do
        if entry.clip.name == name then
            self.picked = entry
        end
    end
    local animator = self.picked.animator
    self:set('playing', {checked = not animator.paused})
    self:set('speed', {value = animator.speed})
    self:set('loop', {selected = animator.loop})
end

-- Plays the picked animation again from its start, or from its end while it plays backward.
function Animations:restart()
    local animator = self.picked.animator
    animator.time = animator.speed < 0 and self.picked.clip.duration or 0
end

-- The card follows the picked animation.
function Animations:showCode()
    local entry = self.picked
    local animator = entry.animator
    local text = table.concat({
        'local clips = animation3d.clipsFromGltf(document)',
        string.format("local component = %s:addComponent('animator3d', {clip = '%s'})", entry.node.name:lower(), entry.clip.name),
        'local animator = animation3d.animator(component)',
        string.format('animator:addClip(clips[%d]) -- %.2f seconds, %s keys', entry.index, entry.clip.duration, entry.interpolation),
        string.format('animator.speed, animator.paused = %.2f, %s', animator.speed, tostring(animator.paused)),
        string.format("animator.loop = '%s'", animator.loop),
    }, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

-- Each animated node names its animation and the kind of its keys in a label, the picked one in the warm color.
function Animations:update(dt)
    Animations.super.update(self, dt)
    self:showCode()
    for _, entry in ipairs(self.clips) do
        Stage3D.setLabel(entry.label, string.format('[color=%s]%s, %s[/color]', entry == self.picked and Test.warm or Test.ink, entry.clip.name, Animations.interpolations[entry.interpolation]))
    end
    local animator = self.picked.animator
    self:status(string.format('%s: %.2f of %.2f seconds, speed %.2f, %s', self.picked.clip.name, animator.time, self.picked.clip.duration, animator.speed, animator.playing and (animator.paused and 'paused' or 'playing') or 'stopped'))

    -- The animators move their nodes in the update phase of the trees, so the sails have turned once a second passed.
    if not self.checked and self.clips[1].animator.time > 0.5 then
        self.checked = true
        local turned = self.model:find('Sails').worldRotation:angleTo(self.start)
        self.results:set('spin', turned > 0.1 and 'pass' or 'fail', 'The animator turns the sails of the file', string.format('The sails turned %.2f radians in %.2f seconds.', turned, self.clips[1].animator.time))
    end
end

-- The nodes moved in the update phase, so the instances take their places as the frame draws.
function Animations:render()
    self.model:sync()
    Animations.super.render(self)
end

return Animations
