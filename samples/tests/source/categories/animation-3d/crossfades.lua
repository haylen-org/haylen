-- Crossfades and root motion: a wooden walker whose state graph turns its rest into a walk and a run, crossfading along a curve and in step or not, while the root motion of its hips carries it around a band of three puppets that one animator group plays together. The walk slows to a stop and starts again without a jump, and the band changes its clip, its tempo and whether a clip that plays once holds its last pose.
local animation = require('haylen.animation')
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Puppet = require('categories.animation-3d.puppet')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')

local Crossfades = haylen.class('Crossfades3D', Stage3D)

Crossfades.yaw = math.rad(-22)
Crossfades.pitch = math.rad(30)

-- The radius of the circle that the clips of the walker walk around the band, in meters.
Crossfades.radius = 1.7

-- The gaits by the speed parameter of the state graph, and the tour of gaits that plays until the person picks one.
Crossfades.gaits = {rest = 0, walk = 1, run = 2}
Crossfades.tour = {{gait = 'rest', seconds = 1.5}, {gait = 'walk', seconds = 3}, {gait = 'run', seconds = 3.5}, {gait = 'walk', seconds = 3}}
Crossfades.gaitItems = {{id = 'tour', text = 'Tour of gaits'}, {id = 'rest', text = 'Rest'}, {id = 'walk', text = 'Walk'}, {id = 'run', text = 'Run'}}

-- The curves that the share of the new clip follows through a crossfade, and how long one lasts.
Crossfades.curves = {'linear', 'sineInOut', 'quartOut'}
Crossfades.curveItems = {{id = 'linear', text = 'Linear'}, {id = 'sineInOut', text = 'Sine in and out'}, {id = 'quartOut', text = 'Quart out'}}
Crossfades.fade = 0.5

-- How long the walker takes to slow to a stop or to start again, in seconds.
Crossfades.stopSeconds = 1.2

-- The places of the puppets of the band along the axis `x`, and the clips that the band plays.
Crossfades.band = {-0.65, 0, 0.65}
Crossfades.bandItems = {{id = 'march', text = 'March'}, {id = 'wave', text = 'Wave'}, {id = 'bow', text = 'Bow'}}
Crossfades.loopItems = {{id = 'loop', text = 'Loop'}, {id = 'once', text = 'Once'}}
Crossfades.tempoSeconds = 0.8

-- The meters that the walker travels before the check of its root motion, and the largest gaps it allows: the hips from the node, and the walker from the circle of its clips.
Crossfades.checkDistance = 3
Crossfades.mostPin = 0.001
Crossfades.mostDrift = 0.05

-- The clips of the walker: a rest that breathes in place, and a walk and a run whose hips travel one stride along the circle in each pass, the run with longer strides in a shorter pass and leaning forward.
function Crossfades.walkerClips()
    local radius = Crossfades.radius
    local rest = {duration = 2, hips = {0.95, 0.94, 0.95}, turns = {
        {bone = 'Chest', axis = {1, 0, 0}, angles = {0, 0.03, 0}},
        {bone = 'UpperArmL', axis = {0, 0, 1}, angles = {0.08, 0.11, 0.08}},
        {bone = 'UpperArmR', axis = {0, 0, 1}, angles = {-0.08, -0.11, -0.08}},
    }}
    local walk = {duration = 1.2, stride = 1, turn = 1 / radius, hips = {0.95, 0.93, 0.92, 0.94, 0.95, 0.93, 0.92, 0.94, 0.95}, turns = {
        {bone = 'ThighL', axis = {1, 0, 0}, angles = {-0.45, 0, 0.4, 0, -0.45}},
        {bone = 'ShinL', axis = {1, 0, 0}, angles = {0.1, 0.05, 0.15, 0.7, 0.1}},
        {bone = 'ThighR', axis = {1, 0, 0}, angles = {0.4, 0, -0.45, 0, 0.4}},
        {bone = 'ShinR', axis = {1, 0, 0}, angles = {0.15, 0.7, 0.1, 0.05, 0.15}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0.35, 0, -0.35, 0, 0.35}},
        {bone = 'UpperArmR', axis = {1, 0, 0}, angles = {-0.35, 0, 0.35, 0, -0.35}},
        {bone = 'ForearmL', axis = {1, 0, 0}, angles = {-0.3, -0.3}},
        {bone = 'ForearmR', axis = {1, 0, 0}, angles = {-0.3, -0.3}},
    }}
    local run = {duration = 0.7, stride = 1.6, turn = 1.6 / radius, hips = {0.9, 0.86, 0.9, 0.96, 0.9, 0.86, 0.9, 0.96, 0.9}, turns = {
        {bone = 'Spine', axis = {1, 0, 0}, angles = {0.22, 0.22}},
        {bone = 'ThighL', axis = {1, 0, 0}, angles = {-0.8, 0, 0.6, -0.2, -0.8}},
        {bone = 'ShinL', axis = {1, 0, 0}, angles = {0.2, 0.15, 0.5, 1.4, 0.2}},
        {bone = 'ThighR', axis = {1, 0, 0}, angles = {0.6, -0.2, -0.8, 0, 0.6}},
        {bone = 'ShinR', axis = {1, 0, 0}, angles = {0.5, 1.4, 0.2, 0.15, 0.5}},
        {bone = 'UpperArmL', axis = {1, 0, 0}, angles = {0.7, 0, -0.7, 0, 0.7}},
        {bone = 'UpperArmR', axis = {1, 0, 0}, angles = {-0.7, 0, 0.7, 0, -0.7}},
        {bone = 'ForearmL', axis = {1, 0, 0}, angles = {-1.3, -1.3}},
        {bone = 'ForearmR', axis = {1, 0, 0}, angles = {-1.3, -1.3}},
    }}
    return {Puppet.clipOf('rest', rest), Puppet.clipOf('walk', walk), Puppet.clipOf('run', run)}
end

-- The state graph of the gaits. Each state takes a transition for every curve, in step and not, so the parameters `curve` and `sync` pick the crossfade while the walker moves on, and the crossfade never starts a clip again.
function Crossfades.graph()
    local transitions = {}
    local states = {{name = 'rest', when = 'speed < 0.5'}, {name = 'walk', when = 'speed >= 0.5 and speed < 1.5'}, {name = 'run', when = 'speed >= 1.5'}}
    for _, state in ipairs(states) do
        for index, curve in ipairs(Crossfades.curves) do
            for _, sync in ipairs({true, false}) do
                local when = string.format('%s and curve == %d and %s', state.when, index, sync and 'sync' or 'not sync')
                transitions[#transitions + 1] = {to = state.name, when = when, fade = Crossfades.fade, curve = curve, sync = sync}
            end
        end
    end
    return animation.newStateGraph({
        parameters = {speed = 0, curve = 2, sync = true},
        states = {rest = {clip = 'rest'}, walk = {clip = 'walk'}, run = {clip = 'run'}},
        initial = 'rest',
        transitions = transitions,
    })
end

function Crossfades:enter()
    self.results = Results(self.entry.code)
    self.tree = nodes3d.tree(scene.world(self))
    self.skeleton = Puppet.skeleton()
    self.materials = {}
    self.gaitChoice = 'tour'
    self.tourStep, self.tourTime = 1, 0
    self.curve, self.sync, self.stopped = 2, true, false
    self.traveled = 0
    self.checked = {}

    local world = self:renderWorld()
    self:ground({size = m.vec2(5.6, 5.6), center = m.vec2(0, 0)})
    self.meshes = NodeMeshes(world)
    self:makeWalker()
    self:makeBand()
    self:makePath(world)

    self:look({bounds = m.box3d({-2.1, 0, -2.1}, {2.1, 2, 2.1})})
    self:label({text = 'Walker', node = self.walker, box = m.box3d({-0.3, 0, -0.3}, {0.3, 1.9, 0.3})})
    self:label({text = 'Band', node = self.bandNodes[2], box = m.box3d({-1, 0, -0.3}, {1, 1.9, 0.3})})
    self:legend({{'accent', 'The circle that the walker walks'}})

    self:frame({
        hint = 'A state graph turns the walker from a rest into a walk and a run, crossfading along the curve you pick, in step or not, and the root motion of its hips carries it around the circle that its clips walk. Slow it to a stop and start it again without a jump. The band is one animator group: its clip, tempo, loop and hold reach the three puppets at once, which share one pose. Tap to start the band again.',
        act = 'Start the band again',
        code = self:source(),
        controls = {
            ui.formField{label = 'Gait', ui.stepper{id = 'gait', items = Crossfades.gaitItems, selected = 'tour', wrap = true, onChange = function(event) self:setGait(event.value) end}},
            ui.formField{label = 'Curve of the crossfade', ui.stepper{id = 'curve', items = Crossfades.curveItems, selected = 'sineInOut', wrap = true, onChange = function(event) self:setCurve(event.value) end}},
            ui.toggle{id = 'sync', text = 'Crossfade in step', checked = true, onChange = function(event) self:setSync(event.checked) end},
            ui.toggle{id = 'stopped', text = 'Slow the walker to a stop', checked = false, onChange = function(event) self:setStopped(event.checked) end},
            ui.formField{label = 'Clip of the band', ui.stepper{id = 'bandClip', items = Crossfades.bandItems, selected = 'march', wrap = true, onChange = function(event) self:setBandClip(event.value) end}},
            ui.formField{label = 'Loop of the band', ui.stepper{id = 'bandLoop', items = Crossfades.loopItems, selected = 'loop', wrap = true, onChange = function(event) self:setBandLoop(event.value) end}},
            ui.toggle{id = 'holding', text = 'Hold the last pose of a clip played once', checked = true, onChange = function(event) self:setHolding(event.checked) end},
            ui.formField{label = 'Tempo of the band', ui.slider{id = 'tempo', min = 0.25, max = 2, step = 0.25, value = 1, showValue = true, onChange = function(event) self:setTempo(event.value) end}},
        },
    })
end

-- The walker starts on the circle facing along it, and its state graph starts at rest.
function Crossfades:makeWalker()
    self.walker = self.tree:add({name = 'Walker', position = m.vec3(-Crossfades.radius, 0, 0)})
    self.animator = animation3d.animator(self.walker:addComponent('animator3d'))
    self.animator.skeleton = self.skeleton
    self.durations = {}
    for _, clip in ipairs(Crossfades.walkerClips()) do
        self.animator:addClip(clip)
        self.durations[clip.name] = clip.duration
    end
    self.animator.rootMotion = {bone = 'Hips'}
    Puppet.dress(self.walker, self.meshes, self.skeleton, self.materials)
    self.gait = Crossfades.graph():newPlayer(self.animator)
    self.gait:set('curve', self.curve)
end

-- The band plays the clips of every puppet through one group, which sets them on each animator at once.
function Crossfades:makeBand()
    self.group = animation3d.newAnimatorGroup()
    self.bandNodes = {}
    for index, x in ipairs(Crossfades.band) do
        local node = self.tree:add({name = 'Player' .. index, position = m.vec3(x, 0, 0)})
        local animator = animation3d.animator(node:addComponent('animator3d'))
        animator.skeleton = self.skeleton
        for name, description in pairs(Puppet.clips) do
            animator:addClip(Puppet.clipOf(name, description))
        end
        Puppet.dress(node, self.meshes, self.skeleton, self.materials)
        self.group:add(animator)
        self.bandNodes[index] = node
    end
    self.group.loop = 'loop'
    self.group.holding = true
    self.group.speed = 1
    self.group.clip = 'march'
end

-- Beads on the plinth mark the circle that the clips of the walker walk.
function Crossfades:makePath(world)
    local bead = parts.cylinder()
    local material = self:material('accent')
    for index = 1, 40 do
        local angle = index / 40 * math.pi * 2
        local place = m.compose({math.cos(angle) * Crossfades.radius, 0.004, math.sin(angle) * Crossfades.radius}, nil, {0.06, 0.008, 0.06})
        world:add({mesh = bead, materials = {material}, transform = place, castsShadows = false})
    end
end

function Crossfades:setGait(choice)
    self.gaitChoice = choice
    self.tourStep, self.tourTime = 1, 0
    self:setCode(self:source())
end

-- The parameter `curve` holds the place of the curve in the list, which the conditions of the graph compare.
function Crossfades:setCurve(curve)
    for index, name in ipairs(Crossfades.curves) do
        if name == curve then
            self.curve = index
        end
    end
    self.gait:set('curve', self.curve)
    self:setCode(self:source())
end

function Crossfades:setSync(sync)
    self.sync = sync
    self.gait:set('sync', sync)
    self:setCode(self:source())
end

-- The speed of the animator moves evenly to a stop or back, so the clips and the root motion slow down without a jump.
function Crossfades:setStopped(stopped)
    self.stopped = stopped
    self.animator:fadeSpeed(stopped and 0 or 1, Crossfades.stopSeconds)
    self:setCode(self:source())
end

function Crossfades:setBandClip(clip)
    self.group.clip = clip
    self:setCode(self:source())
end

function Crossfades:setBandLoop(loop)
    self.group.loop = loop
    self:setCode(self:source())
end

-- A clip of the band that played once to its end keeps its last pose, or lets the puppets stand at rest.
function Crossfades:setHolding(holding)
    self.group.holding = holding
    self:setCode(self:source())
end

function Crossfades:setTempo(tempo)
    self.group:fadeSpeed(tempo, Crossfades.tempoSeconds)
    self:setCode(self:source())
end

function Crossfades:act()
    self.group.time = 0
end

-- The gait that the walker takes now: the one the person picked, or the step of the tour.
function Crossfades:currentGait(dt)
    if self.gaitChoice ~= 'tour' then
        return self.gaitChoice
    end
    self.tourTime = self.tourTime + dt
    local step = Crossfades.tour[self.tourStep]
    if self.tourTime >= step.seconds then
        self.tourTime = self.tourTime - step.seconds
        self.tourStep = self.tourStep % #Crossfades.tour + 1
    end
    return Crossfades.tour[self.tourStep].gait
end

-- The share of one pass that the clip of the walker reached.
function Crossfades:share()
    local clip = self.animator.clip
    return clip and self.animator.time / self.durations[clip] or 0
end

-- The calls that set up the walker and the band, with the values of the controls.
function Crossfades:source()
    local lines = {
        "local graph = animation.newStateGraph({parameters = {speed = 0}, states = {rest = {clip = 'rest'}, walk = {clip = 'walk'}, run = {clip = 'run'}}, transitions = {",
        string.format("    {to = 'run', when = 'speed >= 1.5', fade = %.1f, curve = '%s', sync = %s},  -- And one for the rest and the walk.", Crossfades.fade, Crossfades.curves[self.curve], tostring(self.sync)),
        '}})',
        "animator.rootMotion = {bone = 'Hips'}  -- The walk carries the node around its circle.",
        string.format("local gait = graph:newPlayer(animator)  -- gait:set('speed', %d)", Crossfades.gaits[self:shownGait()]),
        string.format('animator:fadeSpeed(%d, %.1f)', self.stopped and 0 or 1, Crossfades.stopSeconds),
        'local band = animation3d.newAnimatorGroup()  -- band:add(animator) for each puppet.',
        string.format("band.clip, band.loop, band.holding = '%s', '%s', %s", self.group.clip, self.group.loop, tostring(self.group.holding)),
        string.format('band:fadeSpeed(%.2f, %.1f)', self.group.speed or 1, Crossfades.tempoSeconds),
    }
    return table.concat(lines, '\n')
end

function Crossfades:shownGait()
    if self.gaitChoice ~= 'tour' then
        return self.gaitChoice
    end
    return Crossfades.tour[self.tourStep].gait
end

-- The state graph takes its transitions in the update of the scene, after the trees moved the animators, so the share of the clip before is the share that a crossfade in step starts the new clip at.
function Crossfades:update(dt)
    Crossfades.super.update(self, dt)
    local gait = self:currentGait(dt)
    local before = {state = self.gait.state, share = self:share()}
    self.gait:set('speed', Crossfades.gaits[gait])
    self.gait:update(dt)
    if self.gait.state ~= before.state then
        self:checkSync(before)
        self:setCode(self:source())
    end
    self.traveled = self.traveled + self.animator.rootDelta.position:length()
    self:checkRoot()
    self:checkGroup()

    local animator, group = self.animator, self.group
    self:status(string.format('The walker is in %s and plays %s at %.2f s, speed %.2f, %.1f m traveled. The band plays %s at %.2f s, tempo %.2f, %s.', self.gait.state, animator.clip or 'no clip', animator.time, animator.speed, self.traveled, group.clip, group.time or 0, group.speed or 1, group.loop))
end

-- A crossfade in step between the walk and the run starts the new clip at the share of one pass that the clip before reached, so the feet keep their step.
function Crossfades:checkSync(before)
    local after = self.gait.state
    local between = (before.state == 'walk' and after == 'run') or (before.state == 'run' and after == 'walk')
    if not between or not self.sync or self.checked.sync then
        return
    end
    local share = self:share()
    local gap = math.abs(share - before.share)
    self.checked.sync = true
    self.results:set('sync', gap < 0.001 and 'pass' or 'fail', 'A crossfade in step starts the new clip at the share of the clip before', string.format('The %s left at %.3f of its pass and the %s started at %.3f of its pass.', before.state, before.share, after, share))
end

-- The root motion keeps the hips over the node of the walker and carries the node along the circle that the clips walk.
function Crossfades:checkRoot()
    if self.traveled < Crossfades.checkDistance or self.checked.root then
        return
    end
    local hips = self.animator:modelMatrix('Hips'):translation()
    local pin = math.sqrt(hips.x * hips.x + hips.z * hips.z)
    local position = self.walker.position
    local drift = math.abs(math.sqrt(position.x * position.x + position.z * position.z) - Crossfades.radius)
    local passed = pin < Crossfades.mostPin and drift < Crossfades.mostDrift
    self.checked.root = true
    self.results:set('root', passed and 'pass' or 'fail', 'Root motion carries the node along the path of its clips', string.format('After %.1f m the hips stand %.2f mm from the node across the ground, and the walker %.1f cm from the circle of its clips.', self.traveled, pin * 1000, drift * 100))
end

-- The animators of the group play one clip at one time.
function Crossfades:checkGroup()
    if self.checked.group or (self.group.time or 0) <= 0 then
        return
    end
    local first = self.group.animators[1].time
    local gap = 0
    for _, animator in ipairs(self.group.animators) do
        gap = math.max(gap, math.abs(animator.time - first))
    end
    self.checked.group = true
    self.results:set('group', gap < 0.00001 and 'pass' or 'fail', 'An animator group moves its animators in step', string.format('The %d puppets of the band play %s, %.6f s apart at most.', #self.group.animators, self.group.clip, gap))
end

-- The automatic run waits for the tour of gaits to reach the checks of the crossfade and the root motion.
function Crossfades:hasPendingSteps()
    return self.gaitChoice == 'tour' and not (self.checked.sync and self.checked.root)
end

-- The attachments place their nodes in the late phase, after the scenes updated, so the meshes follow them just before the frame draws.
function Crossfades:render()
    self.meshes:place()
    Crossfades.super.render(self)
end

return Crossfades
