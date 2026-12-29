-- Skeletons: a cutout puppet on a node, whose animator crossfades its walk and idle through a state graph, whose back arm waves on a layer that fades over them, whose cape mesh flaps on a second layer, whose front arm reaches for the pointer through inverse kinematics and whose cap a skin swaps for a crown, with the footsteps its walk reports. While it walks the ground scrolls under it. A row of smaller puppets walks the same skeleton at other speeds and skins along a far ledge.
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

local Skeletons = haylen.class('Skeletons', AnimationTest)

Skeletons.world = {960, 540}
Skeletons.ground = 205
Skeletons.ledge = {ground = 80, height = 170}
Skeletons.scale = 1.45
Skeletons.rowScale = 0.72
Skeletons.lines = 5
-- The walk carries a puppet of scale 1 this many units a second, so its feet keep to the ground.
Skeletons.stride = 115
Skeletons.fade = 0.25
-- The seconds that the clip of the puppet takes to slow to a stop and to come back to its speed.
Skeletons.slowing = 1.5
Skeletons.actions = {actions = Pointer.actions}
Skeletons.doing = {idle = 'stands idle', walk = 'walks'}
Skeletons.gait = {
    parameters = {walking = false},
    initial = 'idle',
    states = {idle = {clip = 'idle'}, walk = {clip = 'walk'}},
    transitions = {
        {from = 'idle', to = 'walk', when = 'walking', fade = Skeletons.fade},
        {from = 'walk', to = 'idle', when = 'not walking', fade = Skeletons.fade},
    },
}

Skeletons.code = [[
local knight = tree:add({components = {skeleton2d = {}, animator2d = {}}})
local animator = animation2d.animator(knight:component('animator2d'))
animator.skeleton = assets.load('animation-2d/puppet.skeleton2d')
animator:addLayer('wave', {clip = 'wave', weight = 0})
animator:fadeLayer('wave', 1, 0.2)
animator:fadeSpeed(0, 1.5)  -- Slows its clip to a stop.
graph:newPlayer(animator):set('walking', true)  -- Crossfades.
animator.pose:setIkTarget('reach', knight:toLocal(point):unpack())
animator:on('event', function(event) self:record(event) end, {owner = self})]]

function Skeletons:enter()
    self.skeleton = assets.load('animation-2d/puppet.skeleton2d', 'skeleton2d', AnimationTest.linear)
    self.backdrop = Backdrop()
    self.tree = nodes2d.tree(scene.world(self))
    self.puppet = self.tree:add({name = 'puppet', x = -170, y = Skeletons.ground, scaleX = Skeletons.scale, scaleY = Skeletons.scale, components = {skeleton2d = {layer = 1}, animator2d = {}}})
    self.animator = animation2d.animator(self.puppet:component('animator2d'))
    self.animator.skeleton = self.skeleton
    self.animator:addLayer('wave', {clip = 'wave', weight = 0})
    self.animator:addLayer('flap', {clip = 'flap'})
    self.pose = self.animator.pose
    self.gait = animation.newStateGraph(Skeletons.gait):newPlayer(self.animator)
    self.walking = false
    self.aiming = false
    self.pace = 0
    self.offset = 0
    self.history = {}
    self.pointer = Pointer()
    self.animator:on('event', function(event) self:record(event) end, {owner = self})
    self.row = {}
    for index = 1, 4 do
        local speed = 0.7 + index * 0.15
        local node = self.tree:add({name = 'walker' .. index, y = Skeletons.ledge.ground, scaleX = Skeletons.rowScale, scaleY = Skeletons.rowScale, components = {skeleton2d = {layer = -20}, animator2d = {clip = 'walk', speed = speed}}})
        local animator = animation2d.animator(node:component('animator2d'))
        animator.skeleton = self.skeleton
        animator:addLayer('flap', {clip = 'flap', speed = speed})
        animator.pose.skin = index % 2 == 0 and 'royal' or 'default'
        self.row[index] = {node = node, speed = speed, place = index * 260}
    end
    self:loadActions(Skeletons.actions)
    self:frame{
        code = Skeletons.code,
        play = true,
        hint = 'Turn on the reach and move the pointer over the play area with the mouse, a finger, the arrows or a stick, and switch the layers with the controls.',
        controls = {
            ui.toggle{id = 'walk', text = 'Walk, crossfading from idle', onChange = function(event) self.walking = event.checked end},
            ui.toggle{id = 'slow', text = 'Slow down to a stop', onChange = function(event) self.animator:fadeSpeed(event.checked and 0 or 1, Skeletons.slowing) end},
            ui.toggle{id = 'wave', text = 'Wave on a layer', onChange = function(event) self.animator:fadeLayer('wave', event.checked and 1 or 0, 0.2) end},
            ui.toggle{id = 'aim', text = 'Reach for the pointer', onChange = function(event)
                self.aiming = event.checked
                self.pointer.shown = event.checked
                self.pose:setIkMix('reach', event.checked and 1 or 0)
            end},
            ui.toggle{id = 'royal', text = 'Wear the crown', onChange = function(event) self.pose.skin = event.checked and 'royal' or 'default' end},
            ui.sectionTitle{text = 'Footsteps'},
            ui.column{id = 'history', gap = 4, ui.label{text = 'Turn on the walk to list the steps of its feet.', color = 'textMuted'}},
        },
        focus = 'walk',
    }
end

function Skeletons:record(event)
    table.insert(self.history, 1, string.format('%s%s foot steps at %.1f s of the walk', event.data:sub(1, 1):upper(), event.data:sub(2), event.time))
    self.history[Skeletons.lines + 1] = nil
    local rows = {}
    for index, text in ipairs(self.history) do
        rows[index] = ui.label{text = text, color = index == 1 and 'text' or 'textMuted'}
    end
    self.gui:replaceChildren('history', rows)
end

function Skeletons:update(dt)
    Skeletons.super.update(self, dt)
    if not self.area then
        return
    end
    Backdrop.frame(self, Skeletons.world, Skeletons.ground, 0.85)
    self.pointer:update(dt, self)
    if self.aiming then
        local target = self.puppet:toLocal(m.vec2(self.pointer.worldX, self.pointer.worldY))
        self.pose:setIkTarget('reach', target.x, target.y)
    end
    self.gait:set('walking', self.walking)
    self.gait:update(dt)

    -- The ground scrolls under the walking puppet at the pace of its feet, easing in and out with the crossfade and slowing with the speed of its clip.
    self.pace = m.moveToward(self.pace, self.walking and 1 or 0, dt / Skeletons.fade)
    self.offset = self.offset + self.pace * self.animator.speed * Skeletons.stride * Skeletons.scale * dt

    -- The row walks along the far ledge, which scrolls slower, and comes back on the other side of the view.
    local bounds = self.camera:visibleBounds()
    local left, span = bounds.x - 120, bounds.width + 240
    for _, entry in ipairs(self.row) do
        entry.place = entry.place + Skeletons.stride * Skeletons.rowScale * entry.speed * dt
        entry.node.x = left + (entry.place - self.offset * 0.6 - left) % span
    end
    local wave = math.floor(self.animator:layerWeight('wave') * 100 + 0.5)
    self:status(string.format('The puppet %s at %.1f times its speed, its wave layer shows at %d%% and its cape flaps on a second layer.', Skeletons.doing[self.animator.clip], self.animator.speed, wave))
end

function Skeletons:draw(area)
    self.backdrop:draw(graphics2d.canvasBounds(), Skeletons.ground, 300, self.offset, Skeletons.ledge)
    for _, entry in ipairs(self.row) do
        Backdrop.shadow(entry.node.x, Skeletons.ledge.ground, 70, -21)
    end
    Backdrop.shadow(self.puppet.x, Skeletons.ground, 150, 0)
    self.tree:draw()
    -- While the arm reaches, a dot marks the point of the hand that inverse kinematics brings to the pointer.
    local x, y = self.pose:point('hand')
    if x and self.aiming then
        local hand = self.puppet:toWorld(m.vec2(x, y))
        graphics2d.drawShape({hand.x - 8, hand.y - 8, 16, 16}, {kind = 'ellipse', color = '#FFFFC93C', borderWidth = 3, borderColor = '#FF1E1B33', layer = 5})
    end
end

function Skeletons:ui()
    self.pointer:draw()
end

return Skeletons
