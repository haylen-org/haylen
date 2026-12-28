-- Monsters: monsters put together from painted parts by a seed. Each takes one of four bodies, one to three eyes that follow the pointer and blink, one of four mouths, a size and a pace. Three kinds walk on two feet that step in a gait and swing arms that bend on chains, and one floats on tentacles that hang from chains and sway. A click or a tap on a monster makes it roar.
local animation2d = require('haylen.animation2d')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Backdrop = require('categories.animation-2d.backdrop')
local Cutout = require('categories.procedural-2d.cutout')
local Leg = require('categories.procedural-2d.leg')
local names = require('categories.procedural-2d.names')

local Monsters = haylen.class('Monsters', AlgorithmTest)

Monsters.code = [[
local kind = kinds[(index + first) % #kinds + 1]  -- The seed picks the first body, so neighbors differ.
local monster = {eyes = random:weightedIndex({3, 5, 2}), mouth = random:integer(1, #mouths), size = random:range(0.85, 1.1)}
tentacle:reach(rootX + math.sin(time * 2 + index) * 30, rootY + tentacle.length * 0.9)  -- Hangs and sways.
cutout:bone('troll-arm', shoulderX, shoulderY, elbowX, elbowY, 44, order)  -- A painted part between two joints.
cutout:part('iris', eyeX + lookX * reach, eyeY + lookY * reach, size, size, 0, order)  -- Looks at the pointer.]]

Monsters.ground = 210
Monsters.view = {1300, 620}
-- The pixels of the atlas in a unit of the world for a monster of size 1.
Monsters.density = 1.9
-- The bodies, with the places of the eyes and the mouth from the middle of the body as shares of its size, toward the side it faces and down, and for those that walk the prefix of their limbs and the places of the shoulders.
Monsters.kinds = {
    {body = 'fluff-body', limbs = 'fluff', face = 0.05, eyes = -0.1, mouth = 0.17, shoulders = {-0.4, 0.42}, shoulderY = 0.08},
    {body = 'spike-body', limbs = 'spike', face = 0.13, eyes = -0.21, mouth = 0.04, shoulders = {-0.26, 0.42}, shoulderY = 0.12},
    {body = 'bell-body', face = 0.02, eyes = -0.12, mouth = 0.14},
    {body = 'troll-body', limbs = 'troll', face = 0.05, eyes = -0.1, mouth = 0.12, shoulders = {-0.38, 0.38}, shoulderY = 0.14},
}
Monsters.mouths = {'mouth-fangs', 'mouth-laugh', 'mouth-tooth', 'mouth-tusks'}
Monsters.roars = {'roar-round', 'roar-wide'}
-- How wide each eye is, as a share of the width of the body, for monsters of one, two and three eyes, and where each one sits across the face and over it.
Monsters.eyes = {
    {{0, 0, 0.4}},
    {{-0.16, 0, 0.28}, {0.16, -0.02, 0.24}},
    {{-0.22, 0.02, 0.2}, {0, -0.06, 0.24}, {0.22, 0.02, 0.19}},
}
Monsters.roarTime = 1.2
Monsters.tentacles = 5
Monsters.joints = 8

function Monsters:enter()
    self.cutout = Cutout('procedural-2d/monsters.json')
    self.backdrop = Backdrop()
    self.seed = 2
    self.count = 4
    self:build()
    self:frame{
        view = Monsters.view,
        code = Monsters.code,
        hint = 'Every eye watches the pointer. Click or tap a monster to make it roar. R or the X button makes new monsters.',
        controls = {
            ui.formField{label = 'Monsters', ui.slider{id = 'count', min = 2, max = 6, step = 1, value = self.count, showValue = true, decimals = 0, onChange = function(event)
                self.count = math.tointeger(event.value)
                self:build()
            end}},
            ui.button{id = 'monsters', text = 'New monsters', variant = 'primary', onClick = function() self:renew() end},
        },
    }
end

function Monsters:renew()
    self.seed = self.seed + 1
    self:build()
end

function Monsters:build()
    local random = m.random(self.seed)
    local first = random:integer(0, #Monsters.kinds - 1)
    self.monsters = {}
    for index = 1, self.count do
        local x = (index - (self.count + 1) / 2) * (1180 / self.count)
        self.monsters[index] = self:make(random, Monsters.kinds[(index + first) % #Monsters.kinds + 1], x)
    end
    self.roars = 0
end

-- Makes one monster of a kind that stands or floats at `x`.
function Monsters:make(random, kind, x)
    local source = self.cutout.sources[kind.body]
    local size = random:range(0.85, 1.1) * math.min(1, 4.6 / self.count)
    local monster = {kind = kind, x = x, home = x, size = size, name = names.person(random), width = source.width / Monsters.density * size, height = source.height / Monsters.density * size}
    monster.facing = random:chance(0.5) and 1 or -1
    monster.turn = monster.facing
    monster.speed = random:range(30, 60)
    monster.phase = random:range(0, math.pi * 2)
    monster.roar = 0
    monster.mouth = Monsters.mouths[random:integer(1, #Monsters.mouths)]
    monster.roarMouth = Monsters.roars[random:integer(1, #Monsters.roars)]
    monster.eyes = Monsters.eyes[random:weightedIndex({3, 5, 2})]
    monster.blinkIn = random:range(1, 5)

    monster.legs, monster.arms, monster.tentacles = {}, {}, {}
    if kind.limbs then
        monster.altitude = monster.height * 0.5 + 44 * size
        self:addLimbs(monster)
    else
        monster.altitude = monster.height * 0.5 + random:range(130, 160)
        self:addTentacles(monster)
    end
    self:place(monster, 0, true)
    return monster
end

function Monsters:addLimbs(monster)
    local size = monster.size
    for side = 1, 2 do
        local leg = Leg({x = monster.x, y = 0, lengths = {30, 30}, group = side, stepTime = 0.24, lift = 20 * size})
        leg.offset = (side == 1 and -0.2 or 0.22) * monster.width
        monster.legs[side] = leg
        local arm = Leg({x = monster.x, y = 0, lengths = {48 * size, 46 * size}})
        arm.shoulder, arm.side = monster.kind.shoulders[side], side == 1 and -1 or 1
        monster.arms[side] = arm
    end
end

-- Hangs the tentacles under the bell, each a chain whose painted skin is a strip of triangles along its joints.
function Monsters:addTentacles(monster)
    local texture = self.cutout.texture
    local source = self.cutout.sources['bell-tentacle']
    for index = 1, Monsters.tentacles do
        local chain = animation2d.newChain({segments = Monsters.joints - 1, length = (index % 2 == 0 and 15 or 19) * monster.size, angle = math.pi / 2, maxBend = 0.5})
        local vertices, indices = {}, {}
        for joint = 1, Monsters.joints do
            local v = (source.y + source.height * (joint - 1) / (Monsters.joints - 1)) / texture.height
            vertices[joint * 2 - 1] = {x = 0, y = 0, u = source.x / texture.width, v = v}
            vertices[joint * 2] = {x = 0, y = 0, u = (source.x + source.width) / texture.width, v = v}
            if joint > 1 then
                local last = joint * 2
                table.move({last - 3, last - 2, last, last - 3, last, last - 1}, 1, 6, #indices + 1, indices)
            end
        end
        monster.tentacles[index] = {chain = chain, spread = (index - (Monsters.tentacles + 1) / 2) / Monsters.tentacles, reach = {iterations = 6}, vertices = vertices, indices = indices}
    end
end

-- Places the body over the ground with its shoulders, its hips and the roots of its tentacles.
function Monsters:place(monster, time, settle)
    local floats = monster.kind.limbs == nil
    local bob = math.sin(time * (floats and 1.6 or 5) + monster.phase) * (floats and 12 or 2.5)
    local shake = monster.roar > 0 and math.sin(time * 60) * 3 or 0
    monster.bodyX, monster.bodyY = monster.x + shake, Monsters.ground - monster.altitude + bob
    for _, leg in ipairs(monster.legs) do
        leg.hipX, leg.hipY = monster.bodyX + leg.offset, monster.bodyY + monster.height * 0.4
        leg.restX, leg.restY = monster.x + leg.offset, Monsters.ground
        if settle then
            leg:place(leg.restX, leg.restY)
        end
    end

    -- The arms swing with the walk, and both fly up in a roar.
    local size = monster.size
    for _, arm in ipairs(monster.arms) do
        arm.hipX, arm.hipY = monster.bodyX + arm.shoulder * monster.turn * monster.width, monster.bodyY + monster.kind.shoulderY * monster.height
        local swing = math.sin(time * 3 + monster.phase + arm.side * 1.5) * 12
        local out = arm.side * monster.turn
        if monster.roar > 0 then
            arm:place(arm.hipX + out * 44 * size, arm.hipY - 62 * size + swing * 0.5)
        else
            arm:place(arm.hipX + (out * 22 + swing) * size, arm.hipY + 74 * size)
        end
        arm.poleX, arm.poleY = arm.hipX + out * 120, arm.hipY + 10
    end
    for index, tentacle in ipairs(monster.tentacles) do
        local chain = tentacle.chain
        chain.x, chain.y = monster.bodyX + tentacle.spread * monster.width * 0.72, monster.bodyY + monster.height * 0.34
        chain:reach(chain.x + math.sin(time * 2 + index + monster.phase) * 26 - monster.turn * 18, chain.y + chain.length * 0.9, tentacle.reach)
    end
end

function Monsters:update(dt)
    Monsters.super.update(self, dt)
    if not self.stage then
        return
    end
    if input.pressed('reset') then
        self:renew()
    end
    local pointer = self.pointer
    local time = haylen.elapsed()
    local pacing = 0
    for _, monster in ipairs(self.monsters) do
        if pointer.pressed and math.abs(pointer.worldX - monster.bodyX) < monster.width / 2 and math.abs(pointer.worldY - monster.bodyY) < monster.height / 2 then
            monster.roar = Monsters.roarTime
            self.roars = self.roars + 1
            self:log('%s roars.', monster.name)
        end
        monster.roar = math.max(0, monster.roar - dt)
        monster.blinkIn = monster.blinkIn - dt
        if monster.blinkIn < -0.14 then
            monster.blinkIn = 2 + (monster.phase + time) % 4
        end

        -- A monster paces around its place and turns at the ends, and stands still while it roars.
        if monster.roar == 0 then
            monster.x = monster.x + monster.facing * monster.speed * dt
            if (monster.x - monster.home) * monster.facing > 45 then
                monster.facing = -monster.facing
            end
            pacing = pacing + 1
        end
        monster.turn = m.moveToward(monster.turn, monster.facing, dt * 7)
        self:place(monster, time, false)
        Leg.gait(monster.legs, 16, monster.facing * monster.speed * 0.3, 0)
        for _, leg in ipairs(monster.legs) do
            leg:update(dt, leg.hipX, leg.hipY, 0, -1, leg.hipX + monster.facing * 40, leg.hipY)
        end
        for _, arm in ipairs(monster.arms) do
            arm:update(dt, arm.hipX, arm.hipY, 0, 0, arm.poleX, arm.poleY)
        end
    end
    local roars = self.roars == 0 and 'Touch one to make it roar.' or string.format('They roared %d %s.', self.roars, self.roars == 1 and 'time' or 'times')
    self:status(string.format('%d monsters from the seed %d, %d of them pacing. %s', #self.monsters, self.seed, pacing, roars))
end

-- Draws the legs behind the body, each a painted leg that stands on its foot and hides its top under the body.
function Monsters:drawLegs(monster)
    local cutout = self.cutout
    local name = monster.kind.limbs .. '-leg'
    local width = cutout.sources[name].width / Monsters.density * monster.size
    for _, leg in ipairs(monster.legs) do
        cutout:part(name, leg.footX, leg.footY, width, cutout:height(name, width), 0, {pivotX = 0.42, pivotY = 1, flipHorizontal = monster.turn < 0, layer = 1})
    end
end

-- Draws an arm, its forearm with the fist under its upper arm, the far one shaded behind the body and the near one before it.
function Monsters:drawArm(monster, arm)
    local cutout, limbs = self.cutout, monster.kind.limbs
    local near = arm.side < 0
    local options = {upright = true, mirrored = monster.turn < 0, color = not near and Cutout.shade or nil, layer = near and 5 or 1}
    local thickness = cutout.sources[limbs .. '-arm'].width / Monsters.density * monster.size * 0.86
    local elbowX, elbowY = arm.chain:point(2)
    cutout:bone(limbs .. '-fist', elbowX, elbowY, arm.footX, arm.footY, thickness * 1.18, options)
    cutout:bone(limbs .. '-arm', arm.hipX, arm.hipY, elbowX, elbowY, thickness, options)
end

-- Lays the painted tentacle along the joints of its chain, across the line from the joint before to the joint after each one.
function Monsters:drawTentacle(tentacle, width)
    local chain, vertices = tentacle.chain, tentacle.vertices
    for joint = 1, Monsters.joints do
        local x, y = chain:point(joint)
        local fromX, fromY = chain:point(math.max(1, joint - 1))
        local toX, toY = chain:point(math.min(Monsters.joints, joint + 1))
        local dx, dy = toX - fromX, toY - fromY
        local half = width / 2 / math.max(1e-4, math.sqrt(dx * dx + dy * dy))
        local left, right = vertices[joint * 2 - 1], vertices[joint * 2]
        left.x, left.y = x + dy * half, y - dx * half
        right.x, right.y = x - dy * half, y + dx * half
    end
    graphics2d.drawMesh(self.cutout.texture, vertices, tentacle.indices, {layer = 1})
end

-- Draws the eyes, whose irises look at the pointer, and the mouth, which opens wide in a roar.
function Monsters:drawFace(monster, scale)
    local cutout, kind, pointer = self.cutout, monster.kind, self.pointer
    local width, height = monster.width * scale, monster.height * scale
    local faceX = monster.bodyX + kind.face * width * monster.turn
    local across = math.abs(monster.turn)
    local roaring = monster.roar > 0
    for _, eye in ipairs(monster.eyes) do
        local eyeX, eyeY = faceX + eye[1] * width * monster.turn, monster.bodyY + kind.eyes * height + eye[2] * height
        local size = eye[3] * width * (roaring and 1.12 or 1)
        if monster.blinkIn < 0 then
            cutout:part('eye-closed', eyeX, eyeY, size * across, cutout:height('eye-closed', size), 0, {layer = 4})
        else
            cutout:part('eye', eyeX, eyeY, size * across, size, 0, {layer = 4})
            local lookX, lookY = pointer.worldX - eyeX, pointer.worldY - eyeY
            local reach = size * 0.18 / math.max(size * 0.18, math.sqrt(lookX * lookX + lookY * lookY))
            cutout:part('iris', eyeX + lookX * reach * across, eyeY + lookY * reach, size * 0.56 * across, size * 0.58, 0, {layer = 4})
        end
    end

    local mouth = roaring and monster.roarMouth or monster.mouth
    local mouthWidth = width * (roaring and 0.46 or 0.4)
    cutout:part(mouth, faceX, monster.bodyY + kind.mouth * height + (roaring and height * 0.06 or 0), mouthWidth * across, cutout:height(mouth, mouthWidth), 0, {flipHorizontal = monster.turn < 0, layer = 4})
end

function Monsters:drawMonster(monster, time)
    local roar = monster.roar > 0 and math.sin(math.min(1, (Monsters.roarTime - monster.roar) * 6) * math.pi / 2) or 0
    local scale = 1 + roar * 0.07
    local breath = math.sin(time * 2.4 + monster.phase) * 0.015
    if monster.kind.limbs then
        self:drawLegs(monster)
    end
    for _, tentacle in ipairs(monster.tentacles) do
        self:drawTentacle(tentacle, 30 * monster.size)
    end
    for _, arm in ipairs(monster.arms) do
        self:drawArm(monster, arm)
    end

    local across = math.max(0.3, math.abs(monster.turn))
    self.cutout:part(monster.kind.body, monster.bodyX, monster.bodyY, monster.width * scale * (1 - breath) * across, monster.height * scale * (1 + breath), 0, {flipHorizontal = monster.turn < 0, layer = 3})
    self:drawFace(monster, scale)
    if monster.roar > 0 then
        graphics2d.drawText(nil, 'Roar!', monster.bodyX, monster.bodyY - monster.height * 0.62, {size = 40, color = '#FFFFC93C', outlineWidth = 4, outlineColor = '#FF1E1B33', anchor = {0.5, 1}, layer = 6})
    end
end

function Monsters:draw(area)
    self.backdrop:draw(graphics2d.canvasBounds(), Monsters.ground, 300)
    local time = haylen.elapsed()
    for _, monster in ipairs(self.monsters) do
        Backdrop.shadow(monster.bodyX, Monsters.ground, monster.width * (monster.kind.limbs and 1.05 or 0.7), 0)
        self:drawMonster(monster, time)
        graphics2d.drawText(nil, monster.name, monster.home, Monsters.ground + 34, {size = 24, color = '#FFFFFFFF', outlineWidth = 3, outlineColor = '#FF1E1B33', anchor = {0.5, 0}, layer = 6})
    end
end

return Monsters
