-- Camera controls: a plaza of pillars around a rolling ball, seen through an orbit control that drags around the plaza, a fly control that moves with the move keys and the sticks, a follow control whose arm shortens before a pillar comes between it and the ball, or a rail that circles the plaza, with a shake on demand and a smooth transition at each change.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')

local CameraControls = haylen.class('CameraControls', Test)

local kControls = {{id = 'orbit', text = 'Orbit'}, {id = 'fly', text = 'Fly'}, {id = 'follow', text = 'Follow the ball'}, {id = 'rail', text = 'Rail around the plaza'}}

local kCode = [[
local orbit = graphics3d.newOrbitControl(camera, {target = m.vec3(0, 0.5, 0)})
local follow = graphics3d.newFollowControl(camera, {distance = 4,
    probe = function(ray) local hit = world:raycast(ray) return hit and hit.distance end})
follow.follow = ball
control:update(dt)
shake:apply(camera, dt)]]

function CameraControls:enter()
    self.time = 0
    self.world = graphics3d.newRenderWorld()
    local primitives = graphics3d.primitives
    local stone = graphics3d.newMaterial({baseColor = {r = 0.75, g = 0.72, b = 0.66, a = 1}, roughness = 0.8})
    local ground = graphics3d.newMaterial({baseColor = {r = 0.35, g = 0.42, b = 0.3, a = 1}, roughness = 0.95})
    local red = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.2, b = 0.15, a = 1}, roughness = 0.4})
    self.world:add({mesh = graphics3d.newMesh(primitives.plane({size = m.vec2(20, 20)})), materials = {ground}})
    local pillar = graphics3d.newMesh(primitives.cylinder({topRadius = 0.25, bottomRadius = 0.3, height = 2.5}), {pickable = true})
    for index = 0, 7 do
        local angle = index * math.pi / 4
        self.world:add({mesh = pillar, materials = {stone}, transform = m.compose({math.cos(angle) * 3, 1.25, math.sin(angle) * 3})})
    end
    self.ball = {worldPosition = m.vec3(0, 0.3, 0)}
    self.ballInstance = self.world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = 0.3})), materials = {red}, layers = 2})
    self.world:addLight({type = 'hemisphere', color = {r = 0.6, g = 0.7, b = 0.9, a = 1}, groundColor = {r = 0.25, g = 0.22, b = 0.18, a = 1}, intensity = 1})
    self.world:addLight({type = 'directional', direction = m.vec3(-0.5, -1, -0.3), intensity = 3, castsShadows = true})
    self.eye = graphics3d.newCamera({position = m.vec3(0, 3, 7), clearColor = {r = 0.62, g = 0.75, b = 0.9, a = 1}})
    self.eye:lookAt(m.vec3(0, 0.5, 0))
    self.shake = graphics3d.newCameraShake()
    self:frame({
        hint = 'Drag or use a stick to turn the orbit and the follow cameras, and the wheel, a pinch or the triggers to zoom. The fly camera moves with the move keys or the left stick. The follow camera pulls in before a pillar comes between it and the ball, and the rail circles the plaza and looks at the ball. Each change eases from the camera before.',
        code = kCode,
        controls = {
            ui.formField{label = 'Control', ui.stepper{id = 'control', items = kControls, selected = 'orbit', onChange = function(event) self:choose(event.value) end}},
            ui.button{id = 'shake', text = 'Shake', onClick = function() self.shake:addTrauma(0.6) end},
        },
        focus = 'control',
    })
    self:choose('orbit')
end

-- Starts the control from the camera as it is, behind a transition that eases from where the camera was.
function CameraControls:choose(kind)
    self.transition = graphics3d.newCameraTransition(self.eye, {duration = 0.8})
    if kind == 'orbit' then
        self.control = graphics3d.newOrbitControl(self.eye, {target = m.vec3(0, 0.5, 0), minDistance = 2, maxDistance = 15})
    elseif kind == 'fly' then
        self.control = graphics3d.newFlyControl(self.eye, {speed = 3})
    elseif kind == 'follow' then
        local world = self.world
        self.control = graphics3d.newFollowControl(self.eye, {pivot = m.vec3(0, 0.6, 0), distance = 4.5, probe = function(ray) return CameraControls.probe(world, ray) end})
        self.control.follow = self.ball
    else
        local circle = {}
        for step = 0, 15 do
            local angle = step * math.pi / 8
            circle[#circle + 1] = m.vec3(math.cos(angle) * 5.5, 2.2, math.sin(angle) * 5.5)
        end
        self.control = graphics3d.newRailControl(self.eye, m.spline3d(circle, {closed = true}), {follow = self.ball})
    end
end

-- The distance at which the ray from the ball toward the camera meets a pillar, which only the pillars answer, since the ball lies on a layer of its own.
function CameraControls.probe(world, ray)
    local hit = world:raycast(ray, {layers = 1})
    return hit and hit.distance
end

function CameraControls:update(dt)
    CameraControls.super.update(self, dt)
    self.time = self.time + dt
    local x = math.sin(self.time * 0.6) * 4
    local z = math.sin(self.time * 1.2) * 1.5
    self.ball.worldPosition = m.vec3(x, 0.3, z)
    self.ballInstance.transform = m.compose({x, 0.3, z}, m.fromAxisAngle(m.vec3(0, 0, 1), -x / 0.3))
    self.control:update(dt)
    self.transition:apply(self.eye, dt)
    self.shake:apply(self.eye, dt)
    self:status(string.format('Camera %.1f, %.1f, %.1f', self.eye.position.x, self.eye.position.y, self.eye.position.z))
end

-- The view covers the play area, whose place on the screen the camera takes as a share of the visible area.
function CameraControls:render()
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

return CameraControls
