-- Camera controls: a plaza of pillars on the plinth of the stage around a rolling ball, seen through an orbit control that drags around the plaza, a fly control that moves with the move keys and the sticks, a first person who walks among the pillars and whose head bobs with each step, a follow control whose arm shortens before a pillar comes between it and the ball, or a rail that circles the plaza, with a shake on demand and a smooth transition at each change. The controls of the test move a camera of the conventions of the stage in place of the orbit of the stage, since the controls are what the test shows.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local CameraControls = haylen.class('CameraControls', Stage3D)

CameraControls.kinds = {{id = 'orbit', text = 'Orbit'}, {id = 'fly', text = 'Fly'}, {id = 'walk', text = 'First person'}, {id = 'follow', text = 'Follow the ball'}, {id = 'rail', text = 'Rail around the plaza'}}

-- The pillars around the plaza and the radius of their ring, the radius of the ball, and the layer of the ball, which the probe of the follow control leaves out.
CameraControls.pillars = 8
CameraControls.ringRadius = 3
CameraControls.pillarHeight = 2.5
CameraControls.ballRadius = 0.3
CameraControls.ballLayer = 2

CameraControls.bounds = m.box3d({-4.4, 0, -3.4}, {4.4, 2.8, 3.4})

CameraControls.code = [[
local orbit = graphics3d.newOrbitControl(camera, {target = m.vec3(0, 0.5, 0)})
local follow = graphics3d.newFollowControl(camera, {distance = 4,
    probe = function(ray) local hit = world:raycast(ray) return hit and hit.distance end})
follow.follow = ball
control:update(dt)
shake:apply(camera, dt)]]

function CameraControls:enter()
    self.time = 0
    self:look({bounds = CameraControls.bounds})
    self:ground()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives
    local height = CameraControls.pillarHeight
    local shaft = graphics3d.newMesh(primitives.cylinder({topRadius = 0.22, bottomRadius = 0.26, height = height - 0.3, radialSegments = 32}), {pickable = true})
    local block = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.7, 0.15, 0.7), radius = 0.03, segments = 3}), {pickable = true})
    local stone = self:material('stone')
    for index = 0, CameraControls.pillars - 1 do
        local angle = index * math.pi * 2 / CameraControls.pillars
        local x, z = math.cos(angle) * CameraControls.ringRadius, math.sin(angle) * CameraControls.ringRadius
        world:add({mesh = block, materials = {stone}, transform = m.compose({x, 0.075, z})})
        world:add({mesh = shaft, materials = {stone}, transform = m.compose({x, height / 2, z})})
        world:add({mesh = block, materials = {stone}, transform = m.compose({x, height - 0.075, z})})
    end
    local radius = CameraControls.ballRadius
    self.ball = {worldPosition = m.vec3(0, radius, 0)}
    self.ballInstance = world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = radius, widthSegments = 48, heightSegments = 24})), materials = {self:material('bad')}, layers = CameraControls.ballLayer})
    self.stripe = world:add({mesh = graphics3d.newMesh(primitives.torus({radius = radius, tube = 0.035, radialSegments = 12, tubularSegments = 48})), materials = {self:material('accent')}, layers = CameraControls.ballLayer})
    self.controlled = OrbitView.newEye({position = m.vec3(0, 3.6, 9)})
    self.controlled:lookAt(m.vec3(0, 0.6, 0))
    self.shake = graphics3d.newCameraShake()
    self:frame({
        hint = 'Drag or use a stick to turn the orbit and the follow cameras, and the wheel, a pinch or the triggers to zoom. The fly camera and the first person move with the move keys or the left stick, and the head of the first person bobs with each step. The follow camera pulls in before a pillar comes between it and the ball, and the rail circles the plaza and looks at the ball. Each change eases from the camera before.',
        move = false,
        orbit = {stick = false, triggers = false},
        controls = {
            ui.formField{label = 'Control', ui.stepper{id = 'control', items = CameraControls.kinds, selected = 'orbit', wrap = true, onChange = function(event) self:choose(event.selected) end}},
            ui.button{id = 'shake', text = 'Shake', onClick = function() self.shake:addTrauma(0.6) end},
        },
    })
    self:choose('orbit')
end

-- The hint of the test alone, since the controls of the test take the place of the orbit of the stage.
function CameraControls:hint(options)
    return options.hint
end

-- Every press of the mouse or a finger belongs to the control of the test, which reads the devices itself, so the orbit of the stage never turns.
function CameraControls:press()
    return true
end

-- Starts the control from the camera as it is, behind a transition that eases from where the camera was.
function CameraControls:choose(kind)
    self.transition = graphics3d.newCameraTransition(self.controlled, {duration = 0.8})
    if kind == 'orbit' then
        self.control = graphics3d.newOrbitControl(self.controlled, {target = m.vec3(0, 0.5, 0), minDistance = 2, maxDistance = 15})
    elseif kind == 'fly' then
        self.control = graphics3d.newFlyControl(self.controlled, {speed = 3})
    elseif kind == 'walk' then
        self.controlled.position = m.vec3(0, 1.65, 4.6)
        self.controlled:lookAt(m.vec3(0, 0.9, 0))
        self.control = graphics3d.newFlyControl(self.controlled, {mode = 'firstPerson', speed = 1.5, bobHeight = 0.04, bobSway = 0.02})
    elseif kind == 'follow' then
        local world = self:renderWorld()
        self.control = graphics3d.newFollowControl(self.controlled, {pivot = m.vec3(0, 0.6, 0), distance = 4.5, probe = function(ray) return CameraControls.probe(world, ray) end})
        self.control.follow = self.ball
    else
        local circle = {}
        for step = 0, 15 do
            local angle = step * math.pi / 8
            circle[#circle + 1] = m.vec3(math.cos(angle) * 5.5, 2.2, math.sin(angle) * 5.5)
        end
        self.control = graphics3d.newRailControl(self.controlled, m.spline3d(circle, {closed = true}), {follow = self.ball})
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
    local radius = CameraControls.ballRadius
    local x = math.sin(self.time * 0.6) * 4
    local z = math.sin(self.time * 1.2) * 1.5
    self.ball.worldPosition = m.vec3(x, radius, z)
    local roll = m.fromAxisAngle(m.vec3(0, 0, 1), -x / radius)
    self.ballInstance.transform = m.compose({x, radius, z}, roll)
    self.stripe.transform = m.compose({x, radius, z}, roll * m.fromAxisAngle(m.forward(), math.pi / 2))
    self.control:update(dt)
    self.transition:apply(self.controlled, dt)
    self.shake:apply(self.controlled, dt)
    self:status(string.format('Camera %.1f, %.1f, %.1f', self.controlled.position.x, self.controlled.position.y, self.controlled.position.z))
end

-- Draws the plaza in front of the backdrop through the camera that the control of the test moves.
function CameraControls:drawViews()
    local stage = self.stage
    self.orbit:drawBackdrop(stage)
    if not stage then
        return
    end
    OrbitView.place(self.controlled, self.orbit.panes[1].view or stage)
    graphics3d.render(self:renderWorld(), self.controlled)
end

return CameraControls
