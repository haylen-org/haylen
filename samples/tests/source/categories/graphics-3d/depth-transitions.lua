-- Depth transitions: a ball, a crate and a column stand on the plinth of the test, and a ring, a cone and a tall block on the plinth of a scene that the test pushes, a world of its own under the same rig that a twin of the stage camera shows. The test pushes that scene with a transition of 3D and pops back with the same one, so the nearest surfaces of each set come in first and the backdrop comes last. The person picks the transition and the color of the edge of the wipe, plays it, or lets it play by itself.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')
local navigation = require('harness.navigation')

local DepthTransitions = haylen.class('DepthTransitions', Stage3D)

DepthTransitions.bounds = m.box3d({-1.6, 0, -1.4}, {1.6, 1.6, 1.4})
DepthTransitions.yaw = math.rad(-20)
DepthTransitions.pitch = math.rad(18)

-- The seconds that each transition and the visit of the second set last.
DepthTransitions.duration = 1.4
DepthTransitions.stay = 1.6

DepthTransitions.effects = {{id = 'depthBlend', text = 'Depth blend'}, {id = 'depthWipe', text = 'Depth wipe'}, {id = 'depthDissolve', text = 'Depth dissolve'}}
DepthTransitions.colors = {{id = '#FFFFC870', text = 'Warm'}, {id = '#FF70D8FF', text = 'Cold'}, {id = '#FFFFFFFF', text = 'White'}}

function DepthTransitions:enter()
    self.depth = scene.size()
    self:look({bounds = DepthTransitions.bounds, yaw = DepthTransitions.yaw, pitch = DepthTransitions.pitch})
    self:ground()
    local world = self:renderWorld()
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.35, widthSegments = 64, heightSegments = 32})), materials = {self:material('body')}, transform = m.compose({-0.9, 0.35, 0.9})})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.6, 0.6, 0.6), radius = 0.04})), materials = {self:material('wood')}, transform = m.compose({0.2, 0.3, 0}, m.fromAxisAngle(m.vec3(0, 1, 0), math.rad(25)))})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.22, bottomRadius = 0.26, height = 1.5, radialSegments = 48})), materials = {self:material('stone')}, transform = m.compose({1.0, 0.75, -1.0})})

    -- The scene that the test pushes shows a world of its own under the same rig, so neither set casts its shadows into the scene of the other.
    local visit, _, sun = OrbitView.newWorld(DepthTransitions.yaw, self)
    self.visitWorld = visit
    self.visitSun = sun
    self:ground({world = visit})
    visit:add({mesh = graphics3d.newMesh(graphics3d.primitives.torus({radius = 0.3, tube = 0.09, radialSegments = 32, tubularSegments = 96})), materials = {self:material('accent')}, transform = m.compose({0.9, 0.39, 0.9}, m.fromAxisAngle(m.vec3(1, 0, 0), math.rad(90)))})
    visit:add({mesh = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0, bottomRadius = 0.4, height = 0.9, radialSegments = 48})), materials = {self:material('soft')}, transform = m.compose({-0.2, 0.45, 0})})
    visit:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.5, 1.5, 0.5), radius = 0.04})), materials = {self:material('good')}, transform = m.compose({-1.0, 0.75, -1.0})})

    self.chosen = {effect = 'depthWipe', color = DepthTransitions.colors[1].id, auto = true}
    self.waited = 0
    self:label({text = 'Near, comes in first', at = m.vec3(-0.9, 0.8, 0.9), around = DepthTransitions.bounds})
    self:label({text = 'Far, comes in last', at = m.vec3(1.0, 1.6, -1.0), around = DepthTransitions.bounds})
    self:showCode()
    self:frame({
        hint = 'Play pushes a scene with the ring, the cone and the tall block through the chosen transition of 3D and pops back with it after a moment. The views of both scenes write their depth into the images of the change, so each set comes in from its nearest surfaces to its farthest ones, and the backdrop comes last.',
        actions = {navigation.leaveAction},
        controls = {
            ui.formField{label = 'Transition', ui.stepper{id = 'effect', items = DepthTransitions.effects, selected = self.chosen.effect, loop = true, onChange = function(event) self:choose('effect', event.selected) end}},
            ui.formField{label = 'Edge of the wipe', ui.stepper{id = 'color', items = DepthTransitions.colors, selected = self.chosen.color, loop = true, onChange = function(event) self:choose('color', event.selected) end}},
            ui.toggle{id = 'auto', text = 'Play by itself', checked = true, onChange = function(event) self:choose('auto', event.checked) end},
            ui.button{id = 'play', text = 'Play', onClick = function() self:play() end},
        },
    })
end

function DepthTransitions:choose(key, value)
    self.chosen[key] = value
end

-- The options of the transition that the person picked, which the push and the pop share.
function DepthTransitions:transition()
    return {effect = self.chosen.effect, color = self.chosen.color, duration = DepthTransitions.duration, ease = 'sineInOut'}
end

-- Pushes the scene of the second set, which draws the plinth and the second set through a twin of the stage camera and pops itself once the visit ends, or leaves with the test when the person goes back.
function DepthTransitions:play()
    if scene.transitioning() or scene.top() ~= self then
        return
    end
    local test = self
    local twin = OrbitView.newEye()
    local fitted = self.orbit.panes[1].sun
    self.visitSun.shadowCascades = fitted.shadowCascades
    self.visitSun.shadowDistance = fitted.shadowDistance
    local leaving = DepthTransitions.duration + DepthTransitions.stay
    local visit = {elapsed = 0}
    function visit.update(_, dt)
        visit.elapsed = visit.elapsed + dt
        navigation.followLeave(test)
        if visit.elapsed >= leaving and not scene.transitioning() then
            leaving = math.huge
            scene.pop(test:transition())
        end
    end
    function visit.render()
        local eye = test:eye()
        twin.position = eye.position
        twin.rotation = eye.rotation
        twin.viewport = eye.viewport
        twin.fovAxis = eye.fovAxis
        graphics3d.render(test.visitWorld, twin)
    end
    self.waited = 0
    scene.push(visit, self:transition())
end

-- The card follows the transition on screen, written again only when a value it shows changes.
function DepthTransitions:showCode()
    local options = self.chosen.effect == 'depthWipe' and string.format("effect = 'depthWipe', color = '%s'", self.chosen.color) or string.format("effect = '%s'", self.chosen.effect)
    local lines = {
        string.format("scene.push(visit, {%s, duration = %.1f, ease = 'sineInOut'})", options, DepthTransitions.duration),
        string.format("scene.pop({%s, duration = %.1f, ease = 'sineInOut'})", options, DepthTransitions.duration),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

-- Plays by itself a moment after the last change ended, while the person lets it.
function DepthTransitions:update(dt)
    DepthTransitions.super.update(self, dt)
    self:showCode()
    if scene.transitioning() then
        self.waited = 0
        self:status('The transition plays')
        return
    end
    self.waited = self.waited + dt
    if self.chosen.auto and self.waited >= DepthTransitions.stay then
        self:play()
    end
    self:status(string.format('Ready to play %s', self.chosen.effect))
end

return DepthTransitions
