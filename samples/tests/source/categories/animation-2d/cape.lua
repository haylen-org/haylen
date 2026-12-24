-- Skeleton modifiers: a hero whose cape no clip moves. A kind of modifier of this test keeps a row of joints in the world, lets them fall and lag behind the shoulders, and turns the three bones of the cape along them after the clips posed the hero, so the cape follows every step, turn and stop.
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local AnimationTest = require('categories.animation-2d.animation-test')
local Backdrop = require('categories.animation-2d.backdrop')
local Pointer = require('harness.pointer')

local Cape = haylen.class('Cape', AnimationTest)

Cape.world = {960, 540}
Cape.ground = 205
Cape.scale = 1.45
Cape.speed = 240
-- The walk carries a hero of scale 1 this many units a second, so the feet keep to the ground.
Cape.stride = 165
-- The bones of the cape hang one under the other from the collar, each as long as a row of the mesh of the cape is high.
Cape.bones = {'capeTop', 'capeMiddle', 'capeHem'}
Cape.collar = {-8.55, -45.77}
Cape.length = 23.9
Cape.columns = 3
Cape.actions = {actions = Pointer.actions}
Cape.gait = {
    parameters = {walking = true},
    initial = 'walk',
    states = {idle = {clip = 'idle'}, walk = {clip = 'walk'}},
    transitions = {
        {from = 'idle', to = 'walk', when = 'walking', fade = 0.2},
        {from = 'walk', to = 'idle', when = 'not walking', fade = 0.2},
    },
}

Cape.code = [[
animation2d.addModifierKind('cape', function(description)
    local joints = {}
    return {apply = function(pose)
        for index, bone in ipairs(description.bones) do
            swing(joints, index, pose)  -- Falls and lags in the world.
            pose:setModelTransform(bone, {rotation = angleTo(joints[index], pose, bone)})
        end
    end}
end, {owner = self})
animator:addModifier('cape', {kind = 'cape', bones = {'capeTop', 'capeMiddle', 'capeHem'}})
animator:fadeModifier('cape', 0, 0.3)  -- Back to what the clips wrote.]]

-- One cape that swings: its joints in the world, which outlive the updates, and the air that the controls of the test change.
local Swing = haylen.class('Swing')

Swing.gravity = 1500
Swing.drag = 3.5
-- How fast the joints still move while the cape counts as moving, in units a second.
Swing.rest = 2

function Swing:init(description, air)
    self.bones = description.bones
    self.air = air
    self:reset()
end

function Swing:reset()
    self.joints = {}
    self.speed = 0
end

function Swing:apply(pose)
    local dt = math.min(pose.deltaSeconds, 1 / 30)
    local world = pose.world
    local toSkeleton = world:inverse()
    local size = math.sqrt(world.a * world.a + world.b * world.b)
    local top = pose:modelTransform(self.bones[1])
    local anchor = world:apply({top.x, top.y})
    self.speed = 0
    for index, bone in ipairs(self.bones) do
        local joint = self:move(index, anchor, pose:boneLength(bone) * size, dt)
        self.speed = math.max(self.speed, math.abs(joint.vx) + math.abs(joint.vy))

        -- The bone stands where the one above it ends, so only its turn is left to set.
        local from, to = toSkeleton:apply(anchor), toSkeleton:apply({joint.x, joint.y})
        pose:setModelTransform(bone, {rotation = math.atan(to.y - from.y, to.x - from.x)})
        anchor = m.vec2(joint.x, joint.y)
    end
end

-- Lets a joint fall, drift and slow down, then pulls it back to its distance from the one above it, which gives it the speed that the pull left.
function Swing:move(index, anchor, length, dt)
    local joint = self.joints[index]
    if not joint then
        joint = {x = anchor.x, y = anchor.y + length, vx = 0, vy = 0}
        self.joints[index] = joint
        return joint
    end
    if dt == 0 then
        return joint
    end

    local keep = math.exp(-Swing.drag * dt)
    local vx = (joint.vx + self.air.wind * dt) * keep
    local vy = (joint.vy + Swing.gravity * dt) * keep
    local dx, dy = joint.x + vx * dt - anchor.x, joint.y + vy * dt - anchor.y
    local distance = math.max(math.sqrt(dx * dx + dy * dy), 0.001)
    local x, y = anchor.x + dx / distance * length, anchor.y + dy / distance * length
    joint.vx, joint.vy = (x - joint.x) / dt, (y - joint.y) / dt
    joint.x, joint.y = x, y
    return joint
end

-- Builds the skeleton of the puppet with three bones for its cape, whose mesh follows them row by row, and with the clips that move the body alone.
function Cape.newSkeleton()
    local document = assets.load('animation-2d/puppet.skeleton', 'json')
    local bones = table.move(document.bones, 1, #document.bones, 1, {})
    for index, name in ipairs(Cape.bones) do
        local first = index == 1
        bones[#bones + 1] = {name = name, parent = first and 'torso' or Cape.bones[index - 1], x = first and Cape.collar[1] or Cape.length, y = first and Cape.collar[2] or 0, rotation = first and 90 or 0, length = Cape.length}
    end

    local skins = {}
    for name, slots in pairs(document.skins) do
        skins[name] = {}
        for slot, attachments in pairs(slots) do
            skins[name][slot] = attachments
        end
    end
    skins.default.cape = {cape = Cape.mesh(document.skins.default.cape.cape)}
    local atlas = assets.load('animation-2d/puppet.json', 'spriteAtlas2d', AnimationTest.linear)
    return animation2d.newSkeleton({bones = bones, slots = document.slots, skins = skins, ik = document.ik, clips = {walk = document.clips.walk, idle = document.clips.idle}}, atlas)
end

-- Returns the mesh of the cape with every row of its vertices on the joint between two of its bones. The bones point down from the collar, so the x of a bone runs down the cape.
function Cape.mesh(mesh)
    local weights = {}
    for vertex = 1, #mesh.vertices // 2 do
        local row = (vertex - 1) // Cape.columns
        local across, down = Cape.collar[1] - mesh.vertices[vertex * 2 - 1], mesh.vertices[vertex * 2] - Cape.collar[2]
        local above, below = math.max(row, 1), math.min(row + 1, #Cape.bones)
        local share = above == below and 1 or 0.5
        weights[vertex] = {{bone = Cape.bones[above], x = down - (above - 1) * Cape.length, y = across, weight = share}}
        if above ~= below then
            weights[vertex][2] = {bone = Cape.bones[below], x = down - (below - 1) * Cape.length, y = across, weight = share}
        end
    end
    return {type = 'mesh', frame = mesh.frame, uvs = mesh.uvs, triangles = mesh.triangles, weights = weights}
end

function Cape:enter()
    self.air = {wind = 0}
    self.backdrop = Backdrop()
    self.pointer = Pointer({confined = true, shown = true})
    self.heading = 1
    self.tree = nodes2d.tree(scene.world(self))
    self.hero = self.tree:add({name = 'hero', y = Cape.ground, scaleX = Cape.scale, scaleY = Cape.scale, components = {skeleton2d = {layer = 1}, animator2d = {}}})
    self.animator = animation2d.animator(self.hero:component('animator2d'))
    self.animator.skeleton = Cape.newSkeleton()
    self.gait = animation.newStateGraph(Cape.gait):newPlayer(self.animator)
    animation2d.addModifierKind('cape', function(description)
        local swing = Swing(description, self.air)
        return {
            apply = function(pose) swing:apply(pose) end,
            reset = function() swing:reset() end,
            moving = function() return swing.speed > Swing.rest end,
        }
    end, {owner = self})
    self.cape = self.animator:addModifier('cape', {kind = 'cape', bones = Cape.bones})

    self:loadActions(Cape.actions)
    self:frame{
        code = Cape.code,
        play = true,
        hint = 'The hero walks to and fro. Move the mouse, a finger or the right stick over the play area, and the hero follows it with the cape behind.',
        controls = {
            ui.toggle{id = 'cape', text = 'The cape follows', checked = true, onChange = function(event) self.animator:fadeModifier('cape', event.checked and 1 or 0, 0.3) end},
            ui.toggle{id = 'joints', text = 'Show the bones of the cape', onChange = function(event) self.showing = event.checked end},
            ui.formField{label = 'Wind', ui.slider{id = 'wind', min = -1500, max = 1500, value = 0, showValue = true, decimals = 0, onChange = function(event) self.air.wind = event.value end}},
        },
        focus = 'cape',
    }
end

function Cape:update(dt)
    Cape.super.update(self, dt)
    if not self.area then
        return
    end
    Backdrop.frame(self, Cape.world, Cape.ground, 0.85)
    self.pointer:update(dt, self)
    self:walk(dt)
    self:status(string.format('The hero %s, and the modifier of the cape shows at %.0f percent%s.', self.walking and 'walks' or 'stands', self.animator:modifierWeight('cape') * 100, self.cape.moving and ' while it swings' or ' at rest'))
end

-- Walks to and fro across the view, or toward the pointer once the person moved it, and stands where the pointer is.
function Cape:walk(dt)
    local hero = self.hero
    local bounds = self.camera:visibleBounds()
    local left, right = bounds.x + 130, bounds:right() - 130
    local target = self.pointer.moved and m.clamp(self.pointer.worldX, left, right) or (self.heading > 0 and right or left)
    local gap = target - hero.x
    self.walking = math.abs(gap) > 8
    if self.walking then
        hero.x = m.moveToward(hero.x, target, Cape.speed * dt)
        hero.scaleX = gap > 0 and Cape.scale or -Cape.scale
    elseif not self.pointer.moved then
        self.heading = -self.heading
    end
    self.animator.speed = self.gait.state == 'walk' and Cape.speed / (Cape.stride * Cape.scale) or 1
    self.gait:set('walking', self.walking or not self.pointer.moved)
    self.gait:update(dt)
end

function Cape:draw(area)
    self.backdrop:draw(graphics2d.canvasBounds(), Cape.ground, 300)
    Backdrop.shadow(self.hero.x, Cape.ground, 150, 0)
    self.tree:draw()
    if self.showing then
        self:drawBones()
    end
end

-- Draws the three bones of the cape as the pose holds them, each from its joint to the next one.
function Cape:drawBones()
    local fromX, fromY
    for index, name in ipairs(Cape.bones) do
        local bone = self.animator.pose:bone(name)
        local start = self.hero:toWorld(m.vec2(bone.worldX, bone.worldY))
        local reach = Cape.length * bone.worldScaleX
        local stop = self.hero:toWorld(m.vec2(bone.worldX + math.cos(bone.worldRotation) * reach, bone.worldY + math.sin(bone.worldRotation) * reach))
        graphics2d.drawLine(start.x, start.y, stop.x, stop.y, 5, '#FFFFC93C', {layer = 5})
        graphics2d.drawCircle(start.x, start.y, 7, '#FF1E1B33', {layer = 6})
        graphics2d.drawCircle(start.x, start.y, 4, '#FFFFFFFF', {layer = 6})
        fromX, fromY = stop.x, stop.y
    end
    graphics2d.drawCircle(fromX, fromY, 7, '#FF1E1B33', {layer = 6})
    graphics2d.drawCircle(fromX, fromY, 4, '#FFFFFFFF', {layer = 6})
end

function Cape:ui()
    self.pointer:draw()
end

return Cape
