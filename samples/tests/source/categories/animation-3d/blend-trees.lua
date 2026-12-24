-- Blend trees: a wooden walker whose state graph blends a rest, a walk and a run by its speed in a blend space that keeps their strides in step, fires a wave of the right arm over any gait with a one-shot masked to the upper body, and travels to a bow and back through the transitions of the graph, while the root motion of the blended strides carries it around a circle.
local animation = require('haylen.animation')
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Crossfades = require('categories.animation-3d.crossfades')
local NodeMeshes = require('categories.animation-3d.node-meshes')
local Puppet = require('categories.animation-3d.puppet')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')

local BlendTrees = haylen.class('BlendTrees3D', Stage3D)

BlendTrees.yaw = math.rad(-22)
BlendTrees.pitch = math.rad(30)

-- The speeds of the tour, each held for a while, which sweep the blend space through every pair of its points.
BlendTrees.tour = {{speed = 0, seconds = 1.5}, {speed = 1, seconds = 2.5}, {speed = 1.5, seconds = 2.5}, {speed = 2, seconds = 2.5}, {speed = 0.5, seconds = 2}}

-- The bones of the upper body that the wave moves, by their weights, so the legs keep the gait under it.
BlendTrees.upperBody = {Spine = 0.3, Chest = 0.6, UpperArmR = 1, ForearmR = 1, HandR = 1}

-- The state graph: the ground blends the gaits by the speed with the wave over them, and the bow, which the walker travels to, goes back to the ground at its end.
function BlendTrees.graph()
    return animation.newStateGraph({
        parameters = {speed = 0, wave = 'trigger', bowing = false},
        trees = {
            gaits = {node = 'blendSpace', by = 'speed', sync = true, points = {{input = 'rest', at = 0}, {input = 'walk', at = 1}, {input = 'run', at = 2}}},
        },
        states = {
            ground = {tree = {node = 'oneShot', fire = 'wave', fadeIn = 0.2, fadeOut = 0.3, base = {node = 'tree', tree = 'gaits'}, shot = {node = 'clip', clip = 'wave', mask = BlendTrees.upperBody}}},
            bow = {clip = 'bow'},
        },
        initial = 'ground',
        transitions = {
            {from = 'ground', to = 'bow', when = 'bowing', fade = 0.4, priority = 1},
            {from = 'bow', to = 'ground', atEnd = true, fade = 0.4},
        },
    })
end

function BlendTrees:enter()
    self.results = Results(self.entry.code)
    self.tree = nodes3d.tree(scene.world(self))
    self.skeleton = Puppet.skeleton()
    self.materials = {}
    self.touring = true
    self.tourStep, self.tourTime = 1, 0
    self.speed = 0
    self.waves = 0
    self.checked = {}

    local world = self:renderWorld()
    self:ground({size = m.vec2(5.6, 5.6), center = m.vec2(0, 0)})
    self.meshes = NodeMeshes(world)
    self:makeWalker()
    self:makePath(world)

    self:look({bounds = m.box3d({-2.1, 0, -2.1}, {2.1, 2, 2.1})})
    self:label({text = 'Walker', node = self.walker, box = m.box3d({-0.3, 0, -0.3}, {0.3, 1.9, 0.3})})
    self:legend({{'accent', 'The circle that the blended strides walk'}})

    self:frame({
        hint = 'A blend tree mixes the rest, the walk and the run of the walker by its speed, in step, and the root motion of the blended strides carries it around the circle. Tap to wave: a one-shot masked to the upper body waves the right arm over any gait. Travel to the bow, which the graph reaches through its transitions and leaves at its end.',
        act = 'Wave',
        code = self:source(),
        controls = {
            ui.toggle{id = 'tour', text = 'Tour of speeds', checked = true, onChange = function(event) self:setTouring(event.checked) end},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = 0, max = 2, step = 0.1, value = 0, showValue = true, onChange = function(event) self:setSpeed(event.value) end}},
            ui.button{id = 'bow', text = 'Travel to the bow', onClick = function() self:bow() end},
        },
    })
end

-- The walker starts on the circle facing along it, with the clips of the walker of the crossfades and the wave and the bow of the band.
function BlendTrees:makeWalker()
    self.walker = self.tree:add({name = 'Walker', position = m.vec3(-Crossfades.radius, 0, 0)})
    self.animator = animation3d.animator(self.walker:addComponent('animator3d'))
    self.animator.skeleton = self.skeleton
    for name in pairs(Puppet.gaits) do
        self.animator:addClip(Puppet.gaitClip(name, Crossfades.radius))
    end
    self.animator:addClip(Puppet.clipOf('wave', Puppet.clips.wave))
    self.animator:addClip(Puppet.clipOf('bow', Puppet.clips.bow))
    self.animator.rootMotion = {bone = 'Hips'}
    Puppet.dress(self.walker, self.meshes, self.skeleton, self.materials)
    self.player = BlendTrees.graph():newPlayer(self.animator)
end

-- Beads on the plinth mark the circle that the strides walk.
function BlendTrees:makePath(world)
    local bead = parts.cylinder()
    local material = self:material('accent')
    for index = 1, 40 do
        local angle = index / 40 * math.pi * 2
        local place = m.compose({math.cos(angle) * Crossfades.radius, 0.004, math.sin(angle) * Crossfades.radius}, nil, {0.06, 0.008, 0.06})
        world:add({mesh = bead, materials = {material}, transform = place, castsShadows = false})
    end
end

function BlendTrees:setTouring(touring)
    self.touring = touring
    self.tourStep, self.tourTime = 1, 0
    self:setCode(self:source())
end

function BlendTrees:setSpeed(speed)
    self.touring = false
    self.speed = speed
    self:setCode(self:source())
end

-- A tap fires the one-shot, which the trigger starts once.
function BlendTrees:act()
    self.player:trigger('wave')
    self.waves = self.waves + 1
end

-- The player follows the fewest transitions to the bow, and the bow goes back to the ground at its end.
function BlendTrees:bow()
    if self.player.state == 'ground' then
        self.player:travel('bow')
        self:setCode(self:source())
    end
end

-- The speed of the tour, or the one the person set.
function BlendTrees:currentSpeed(dt)
    if not self.touring then
        return self.speed
    end
    self.tourTime = self.tourTime + dt
    local step = BlendTrees.tour[self.tourStep]
    if self.tourTime >= step.seconds then
        self.tourTime = self.tourTime - step.seconds
        self.tourStep = self.tourStep % #BlendTrees.tour + 1
        if self.tourStep == 3 then
            self:act()
        end
    end
    return BlendTrees.tour[self.tourStep].speed
end

-- The calls that set up the walker, with the values of the controls.
function BlendTrees:source()
    local lines = {
        'local graph = animation.newStateGraph({',
        "    parameters = {speed = 0, wave = 'trigger'},",
        "    trees = {gaits = {node = 'blendSpace', by = 'speed', sync = true, points = {{input = 'rest', at = 0}, {input = 'walk', at = 1}, {input = 'run', at = 2}}}},",
        "    states = {ground = {tree = {node = 'oneShot', fire = 'wave', base = {node = 'tree', tree = 'gaits'},",
        "        shot = {node = 'clip', clip = 'wave', mask = {Chest = 0.6, UpperArmR = 1, ForearmR = 1, HandR = 1}}}}, bow = {clip = 'bow'}},",
        "    transitions = {{from = 'ground', to = 'bow', when = 'bowing', priority = 1}, {from = 'bow', to = 'ground', atEnd = true}},",
        '})',
        string.format("player:set('speed', %.1f)  -- player:trigger('wave') waves, player:travel('bow') bows.", self.touring and BlendTrees.tour[self.tourStep].speed or self.speed),
    }
    return table.concat(lines, '\n')
end

function BlendTrees:update(dt)
    BlendTrees.super.update(self, dt)
    local before = self.player.state
    self.player:set('speed', self:currentSpeed(dt))
    self.player:update(dt)
    if self.player.state ~= before then
        self:checkTravel(before)
        self:setCode(self:source())
    end
    self:checkTree()
    self:checkTour()

    self:status(string.format('The walker is in %s at speed %.1f, its heaviest clip %s, %s, with %d waves fired.', self.player.state, self.player:get('speed'), self.player.clip, self.player.traveling and 'traveling to the bow' or 'not traveling', self.waves))
end

-- Once the tree of the ground takes the whole pose, the animator lets go of the clip under it.
function BlendTrees:checkTree()
    if self.checked.tree or self.player.state ~= 'ground' or self.player.stateTime < 1 then
        return
    end
    self.checked.tree = true
    local clip = self.animator.clip
    self.results:set('tree', clip == nil and 'pass' or 'fail', 'A blend tree that takes the whole pose lets go of the clip under it', string.format('The animator plays %s under the tree of the ground.', clip or 'no clip'))
end

-- The tour travels to the bow once, after it swept the speeds.
function BlendTrees:checkTour()
    if not self.touring or self.checked.started or self.tourStep < #BlendTrees.tour then
        return
    end
    self.checked.started = true
    self:bow()
end

-- The travel reaches the bow through its transition, and the bow goes back to the ground at its end.
function BlendTrees:checkTravel(before)
    local after = self.player.state
    if before == 'ground' and after == 'bow' then
        self.arrived = not self.player.traveling
    elseif before == 'bow' and after == 'ground' and not self.checked.travel then
        self.checked.travel = true
        self.results:set('travel', self.arrived and 'pass' or 'fail', 'A travel reaches its state and the graph goes on from there', 'The walker traveled to the bow, ended the way there and went back to the ground at the end of the bow.')
    end
end

-- The automatic run waits for the tour to reach the checks of the tree and the travel.
function BlendTrees:hasPendingSteps()
    return self.touring and not (self.checked.tree and self.checked.travel)
end

-- The attachments place their nodes in the late phase, after the scenes updated, so the meshes follow them just before the frame draws.
function BlendTrees:render()
    self.meshes:place()
    BlendTrees.super.render(self)
end

return BlendTrees
