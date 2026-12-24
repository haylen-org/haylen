-- Skeleton modifiers: the wooden puppet with a tail plays a clip while modifiers move its bones after the clip wrote them. Foot placement stands the left foot on a step of the physics world and the right one on the floor, a look turns the spine and the head toward a ball, two bones reach the left hand to it, and the tail swings as springs or reaches a goal by one of the solvers of chains.
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Puppet = require('categories.animation-3d.puppet')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Modifiers = haylen.class('SkeletonModifiers3D', Stage3D)

Modifiers.yaw = math.rad(-38)
Modifiers.pitch = math.rad(12)

-- The tail of the puppet, which grows back from the hips and a little up, so it shows beside the legs from the front.
Modifiers.tailBones = {
    {name = 'Tail1', parent = 'Hips', position = {0, -0.02, -0.12}},
    {name = 'Tail2', parent = 'Tail1', position = {0, 0.04, -0.16}},
    {name = 'Tail3', parent = 'Tail2', position = {0, 0.04, -0.16}},
    {name = 'Tail4', parent = 'Tail3', position = {0, 0.04, -0.16}},
    {name = 'TailEnd', parent = 'Tail4', position = {0, 0.04, -0.14}},
}

Modifiers.tailLimbs = {
    {bone = 'Tail1', to = 'Tail2', radius = 0.04, color = 'lilac'},
    {bone = 'Tail2', to = 'Tail3', radius = 0.035, color = 'lilac'},
    {bone = 'Tail3', to = 'Tail4', radius = 0.03, color = 'lilac'},
    {bone = 'Tail4', to = 'TailEnd', radius = 0.025, color = 'lilac'},
    {bone = 'TailEnd', ball = 0.05, color = 'cream'},
}

-- The step under the left foot, in meters: a static box of the physics world that the clips know nothing of.
Modifiers.stepCenter = {0.5, 0.1, 0}
Modifiers.stepSize = {0.5, 0.2, 0.8}

-- The puppet starts with its left foot over the step and its right foot beside it, on the floor.
Modifiers.start = m.vec3(0.3, 0, 0)

-- The height of the ankles over the soles of the feet in the rest pose, so an ankle stands that high over the ground under it.
Modifiers.ankle = 0.07

Modifiers.clipItems = {{id = 'wave', text = 'Wave'}, {id = 'bow', text = 'Bow'}, {id = 'march', text = 'March'}}
Modifiers.tailItems = {
    {id = 'springBones', text = 'Springs'},
    {id = 'ccd', text = 'CCD'},
    {id = 'fabrik', text = 'FABRIK'},
    {id = 'jacobian', text = 'Damped least squares'},
    {id = 'spline', text = 'Spline'},
    {id = 'wag', text = 'Wag of the app'},
}

-- The description of the tail for each kind: the springs swing under gravity and keep out of the thighs, and the solvers reach the goal, the turning ones within a cone at every joint.
Modifiers.tails = {
    springBones = {kind = 'springBones', chains = {{root = 'Tail1', tip = 'TailEnd'}}, stiffness = 30, damping = 4, gravity = {0, -9.81, 0}, radius = 0.03, colliders = {
        {bone = 'ThighL', radius = 0.07, offset = {0, 0, 0}, ['end'] = {0, -0.42, 0}},
        {bone = 'ThighR', radius = 0.07, offset = {0, 0, 0}, ['end'] = {0, -0.42, 0}},
    }},
    ccd = {kind = 'ccd', root = 'Tail1', tip = 'TailEnd', limits = {Tail2 = {cone = 0.9}, Tail3 = {cone = 0.9}, Tail4 = {cone = 0.9}}},
    fabrik = {kind = 'fabrik', root = 'Tail1', tip = 'TailEnd'},
    jacobian = {kind = 'jacobian', root = 'Tail1', tip = 'TailEnd', damping = 0.1, limits = {Tail2 = {cone = 0.9}, Tail3 = {cone = 0.9}, Tail4 = {cone = 0.9}}},
    spline = {kind = 'spline', root = 'Tail1', tip = 'TailEnd'},
    wag = {kind = 'wag', bones = {'Tail1', 'Tail2', 'Tail3', 'Tail4'}, swing = 0.35, speed = 7},
}

Modifiers.feet = {kind = 'footPlacement', hips = 'Hips', legs = {
    {upper = 'ThighL', middle = 'ShinL', ['end'] = 'FootL', pole = {0, 0, 1}},
    {upper = 'ThighR', middle = 'ShinR', ['end'] = 'FootR', pole = {0, 0, 1}},
}}
Modifiers.gaze = {kind = 'lookAt', bones = {'Spine', 'Chest', 'Head'}, maxAngle = 1.4}
Modifiers.reach = {kind = 'twoBone', upper = 'UpperArmL', middle = 'ForearmL', ['end'] = 'HandL', pole = {0.4, -0.6, -1}}

-- How long the modifiers that the toggles turn on and off take to come in and go out, in seconds.
Modifiers.fade = 0.3

-- How far an ankle may stand from where the ground under it puts it, and how far the head may look from the ball, once the modifiers settled.
Modifiers.footTolerance = 0.02
Modifiers.lookTolerance = math.rad(2)

-- Makes a modifier of the kind `wag`, which the app adds: it turns each bone of a chain from side to side around the up axis, a little later than the bone before it.
function Modifiers.wag(description)
    local time = 0
    return {
        apply = function(pose)
            time = time + pose.deltaSeconds
            for index, name in ipairs(description.bones) do
                pose:rotateModel(pose:findBone(name), m.fromAxisAngle(m.up(), math.sin(time * description.speed - index * 0.7) * description.swing))
            end
        end,
        reset = function() time = 0 end,
        moving = function() return true end,
    }
end

function Modifiers:enter()
    animation3d.addModifierKind('wag', Modifiers.wag, {owner = self})
    self.tailKind = 'springBones'
    self.clip = 'wave'
    self.ballPoint = m.vec3(0.7, 1.45, 0.8)
    self.goalPoint = m.vec3(0.3, 0.6, -0.8)
    self.toggles = {feet = true, look = true, reach = true}
    self.results = Results(self.entry.code)

    local world = scene.world(self)
    self.physics = physics3d.world(world)
    self.physics:addBody({type = 'static', shape = physics3d.newBox({6, 0.2, 6}), position = {0, -0.1, 0}})
    self.physics:addBody({type = 'static', shape = physics3d.newBox(Modifiers.stepSize), position = Modifiers.stepCenter})

    self.tree = nodes3d.tree(world)
    self.skeleton = Modifiers.skeleton()
    self.puppet = self.tree:add({name = 'Puppet'})
    self.puppet.position = Modifiers.start
    self.animator = animation3d.animator(self.puppet:addComponent('animator3d', {clip = self.clip}))
    self.animator.skeleton = self.skeleton
    for name, turns in pairs(Puppet.clips) do
        self.animator:addClip(Puppet.clipOf(name, turns))
    end

    self.animator:addModifier('feet', Modifiers.feet)
    self.animator:addModifier('look', Modifiers.gaze, {target = self.ballPoint})
    self.animator:addModifier('reach', Modifiers.reach, {target = self.ballPoint, weight = 0.8})
    self:addTail()

    local render = self:renderWorld()
    self:ground({size = m.vec2(5.6, 5.6), center = m.vec2(0, 0)})
    render:add({mesh = shapes.box(1), materials = {parts.material('stone')}, transform = m.compose(Modifiers.stepCenter, nil, Modifiers.stepSize)})
    self.meshes = NodeMeshes(render)
    local materials = {}
    Puppet.dress(self.puppet, self.meshes, self.skeleton, materials)
    for _, limb in ipairs(Modifiers.tailLimbs) do
        local node = self.puppet:add({name = 'Limb' .. limb.bone})
        node:addComponent('boneAttachment3d', {bone = limb.bone})
        materials[limb.color] = materials[limb.color] or parts.material(limb.color)
        self.meshes:add(node, Puppet.limbMesh(limb), materials[limb.color], Puppet.limbPlace(limb, self.skeleton))
    end
    self.ball = render:add({mesh = shapes.sphere(1), materials = {parts.material('sun', {roughness = 0.35})}})
    self.goal = render:add({mesh = shapes.sphere(1), materials = {parts.material('lilac', {roughness = 0.35})}})

    self:addHandle({id = 'puppet', text = 'Puppet', color = Test.green, box = m.box3d({-2.5, 0, -2.5}, {2.5, 0, 2.5}), get = function() return self.puppet.position end, set = function(point) self:movePuppet(point) end})
    self:addHandle({id = 'ball', text = 'Ball', color = Test.warm, size = 0.07, box = m.box3d({-2.5, 0.3, -2.5}, {2.5, 2.5, 2.5}), get = function() return self.ballPoint end, set = function(point) self:moveBall(point) end})
    self:addHandle({id = 'goal', text = 'Tail goal', color = Test.violet, size = 0.05, box = m.box3d({-2.5, 0.1, -2.5}, {2.5, 2, 2.5}), get = function() return self.goalPoint end, set = function(point) self:moveGoal(point) end})
    self:look({yaw = Modifiers.yaw, pitch = Modifiers.pitch, bounds = m.box3d({-0.4, 0, -1}, {1, 1.9, 1})})
    self:label({text = 'Step', at = m.vec3(0.5, 0.2, 0.4)})
    self:label({text = 'Tail', node = self.puppet, box = m.box3d({-0.05, 0.8, -0.8}, {0.05, 1.1, -0.1})})
    self:legend({{'#FFFFC74D', 'The ball that the head looks at and the left hand reaches'}, {'#FFB899F2', 'The goal of the tail'}})

    self:frame({
        hint = 'Modifiers move the bones after the clip wrote them. The left foot stands on the step and the right one on the floor, the head and the left hand follow the ball, and the tail swings as springs or reaches its goal. Drag the puppet on and off the step, move the ball and the goal, and turn the modifiers off to see the clip alone.',
        act = 'Walk the puppet there',
        code = self:source(),
        controls = {
            ui.formField{label = 'Clip', ui.stepper{id = 'clip', items = Modifiers.clipItems, selected = self.clip, wrap = true, onChange = function(event) self:setClip(event.value) end}},
            ui.formField{label = 'Tail', ui.stepper{id = 'tail', items = Modifiers.tailItems, selected = self.tailKind, wrap = true, onChange = function(event) self:setTail(event.value) end}},
            ui.toggle{id = 'feet', text = 'Stand the feet on the ground', checked = true, onChange = function(event) self:setActive('feet', event.checked) end},
            ui.toggle{id = 'look', text = 'Look at the ball', checked = true, onChange = function(event) self:setActive('look', event.checked) end},
            ui.toggle{id = 'reach', text = 'Reach the ball with the left hand', checked = true, onChange = function(event) self:setActive('reach', event.checked) end},
        },
    })
end

-- The skeleton of the puppet with the bones of its tail after the 16 bones of every puppet.
function Modifiers.skeleton()
    local bones = {}
    local places = {}
    for index, bone in ipairs(Puppet.bones) do
        bones[index] = {name = bone.name, parent = bone.parent, position = m.vec3(bone.position[1], bone.position[2], bone.position[3])}
        places[bone.name] = index
    end
    for _, bone in ipairs(Modifiers.tailBones) do
        local index = #bones + 1
        bones[index] = {name = bone.name, parent = places[bone.parent], position = m.vec3(bone.position[1], bone.position[2], bone.position[3])}
        places[bone.name] = index
    end
    return animation3d.newSkeleton(bones)
end

-- Whether the tail reaches for its goal, which the springs and the wag of the app leave alone.
function Modifiers:reachesGoal()
    return self.tailKind ~= 'springBones' and self.tailKind ~= 'wag'
end

-- Adds the tail of the kind that the stepper picks as the last modifier, so it moves the tail after the feet moved the hips.
function Modifiers:addTail()
    local target = nil
    if self:reachesGoal() then
        target = self.goalPoint
    end
    self.tail = self.animator:addModifier('tail', Modifiers.tails[self.tailKind], {target = target})
end

function Modifiers:setTail(kind)
    self.tailKind = kind
    self.animator:removeModifier('tail')
    self:addTail()
    self:setCode(self:source())
end

function Modifiers:setClip(clip)
    self.clip = clip
    self.animator.clip = clip
    self:setCode(self:source())
end

-- Fades a modifier in or out, so the pose eases between the clip and what the modifier writes.
function Modifiers:setActive(name, active)
    self.toggles[name] = active
    local weight = 0
    if active then
        weight = name == 'reach' and 0.8 or 1
    end
    self.animator:fadeModifier(name, weight, Modifiers.fade)
    self:setCode(self:source())
end

function Modifiers:movePuppet(point)
    self.puppet.position = m.vec3(m.clamp(point.x, -2.5, 2.5), 0, m.clamp(point.z, -2.5, 2.5))
    self.moved = true
end

function Modifiers:moveBall(point)
    self.ballPoint = point
    self.animator:modifier('look').target = point
    self.animator:modifier('reach').target = point
    self.moved = true
end

function Modifiers:moveGoal(point)
    self.goalPoint = point
    if self:reachesGoal() then
        self.tail.target = point
    end
end

function Modifiers:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:movePuppet(hit.point)
    end
end

-- The calls that add the modifiers, with the values of the controls.
function Modifiers:source()
    local tails = {
        springBones = "{kind = 'springBones', chains = {{root = 'Tail1', tip = 'TailEnd'}}, gravity = {0, -9.81, 0}, colliders = thighs}",
        ccd = "{kind = 'ccd', root = 'Tail1', tip = 'TailEnd', limits = {Tail2 = {cone = 0.9}}}, {target = goal}",
        fabrik = "{kind = 'fabrik', root = 'Tail1', tip = 'TailEnd'}, {target = goal}",
        jacobian = "{kind = 'jacobian', root = 'Tail1', tip = 'TailEnd', damping = 0.1}, {target = goal}",
        spline = "{kind = 'spline', root = 'Tail1', tip = 'TailEnd'}, {target = goal}",
        wag = "{kind = 'wag', bones = {'Tail1', 'Tail2', 'Tail3', 'Tail4'}, swing = 0.35, speed = 7}",
    }
    local lines = {
        string.format("animator.clip = '%s'", self.clip),
        "world:addBody({type = 'static', shape = physics3d.newBox({0.5, 0.2, 0.8}), position = {0.5, 0.1, 0}})",
        "animator:addModifier('feet', {kind = 'footPlacement', hips = 'Hips', legs = {leftLeg, rightLeg}})",
        "animator:addModifier('look', {kind = 'lookAt', bones = {'Spine', 'Chest', 'Head'}}, {target = ball})",
        "animator:addModifier('reach', {kind = 'twoBone', upper = 'UpperArmL', middle = 'ForearmL', ['end'] = 'HandL'}, {target = ball})",
        string.format("animator:addModifier('tail', %s)", tails[self.tailKind]),
    }
    if self.tailKind == 'wag' then
        table.insert(lines, #lines, "animation3d.addModifierKind('wag', function(description) return {apply = turnBones} end)  -- A kind of the app.")
    end
    for _, name in ipairs({'feet', 'look', 'reach'}) do
        if not self.toggles[name] then
            lines[#lines + 1] = string.format("animator:fadeModifier('%s', 0, %.1f)", name, Modifiers.fade)
        end
    end
    return table.concat(lines, '\n')
end

function Modifiers:render()
    self.meshes:place()
    self.ball.transform = m.compose(self.ballPoint, nil, {0.14, 0.14, 0.14})
    self.goal.visible = self:reachesGoal()
    self.goal.transform = m.compose(self.goalPoint, nil, {0.1, 0.1, 0.1})
    Modifiers.super.render(self)
end

-- The place of a bone in the world.
function Modifiers:bonePoint(bone)
    return (self.puppet.worldMatrix * self.animator:modelMatrix(bone)):translation()
end

function Modifiers:update(dt)
    Modifiers.super.update(self, dt)
    self:check()

    local left, right = self:bonePoint('FootL'), self:bonePoint('FootR')
    local tip = self:bonePoint('TailEnd')
    local reach = (self:bonePoint('HandL') - self.ballPoint):length()
    self:status(string.format('The animator plays %s under the modifiers %s. The left ankle stands %.2f m high and the right one %.2f m, the left hand is %.2f m from the ball and the tip of the tail %.2f m from its goal, and the tail %s.', self.clip, table.concat(self.animator.modifiers, ', '), left.y, right.y, reach, (tip - self.goalPoint):length(), self.tail.moving and 'still moves' or 'rests'))
end

-- Once the modifiers settled at the start, the left ankle stands its height over the step and the right one over the floor, and the head looks straight at the ball.
function Modifiers:check()
    if self.checked or self.moved or self.animator.time < 1 then
        return
    end
    self.checked = true

    local stepTop = Modifiers.stepCenter[2] + Modifiers.stepSize[2] / 2
    local left, right = self:bonePoint('FootL'), self:bonePoint('FootR')
    local gap = math.max(math.abs(left.y - stepTop - Modifiers.ankle), math.abs(right.y - Modifiers.ankle))
    self.results:set('feet', gap < Modifiers.footTolerance and 'pass' or 'fail', 'Foot placement stands each foot on the ground under it', string.format('The left ankle stands %.3f m high over a step %.2f m high and the right one %.3f m high over the floor, %.1f mm from where the ground puts them at most.', left.y, stepTop, right.y, gap * 1000))

    local head = self.puppet.worldMatrix * self.animator:modelMatrix('Head')
    local forward = head:applyVector(m.vec3(0, 0, 1)):normalized()
    local toward = (self.ballPoint - head:translation()):normalized()
    local angle = math.acos(math.min(1, forward:dot(toward)))
    self.results:set('look', angle < Modifiers.lookTolerance and 'pass' or 'fail', 'The look turns the spine and the head to the ball over the clip', string.format('The head looks %.1f degrees away from the ball.', math.deg(angle)))
end

return Modifiers
