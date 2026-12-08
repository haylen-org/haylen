-- The base of the tests of 3D: a play area that shows one render world, or several that a test compares, through the cameras of an orbit view, with handles that the person drags through the world, such as a lamp, the sun or a box, and an action at a point of the world, such as throwing a ball. Every device reaches all of it. The mouse and a finger drag a handle they press on, turn the camera when they press elsewhere and act where they tap, and the wheel and a pinch move the camera closer. The arrows, WASD, the left stick, the directional pad and the swipes of a TV remote move what the stepper `Move` picks, the camera or a handle, while the play area has the focus, the right stick turns the camera, Z and X and the triggers move it closer, C and the shoulder buttons pick the next handle, and Space, Enter, the south button and select act at the cross in the middle of the view. Play and Pause, Tab or the View button move the focus to the controls, where the stepper `Move` picks a handle too.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local OrbitView = require('harness.orbit-view')
local Test = require('harness.test')

local Stage3D = haylen.class('Stage3D', Test)

-- How many worlds the test shows, each in a pane of its own, and the height of the caption over each pane when there are several, in the units of the screen.
Stage3D.panes = 1
Stage3D.caption = 40

-- The turn of the camera around the vertical and the angle it looks down at the start, in radians.
Stage3D.yaw = math.rad(-25)
Stage3D.pitch = math.rad(28)

-- The distance in points within which a press takes a handle, the radius of its ring, and the speed of a handle that a stick or the keys move, in shares of the distance of the camera each second.
Stage3D.handleReach = 44
Stage3D.handleRadius = 16
Stage3D.handleSpeed = 0.5

-- How long a press of the action button may last to count as a tap rather than a hold.
Stage3D.tapTime = 0.3

-- The actions of the play area that move what the stepper `Move` picks, act and pick the next handle.
Stage3D.actions = {
    {name = 'stageMove', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left'}},
    {name = 'stageAct', type = 'button', bindings = {'key:space', 'key:enter', 'button:south'}},
    {name = 'stageNext', type = 'button', bindings = {'key:c', 'button:rightShoulder'}},
    {name = 'stagePrevious', type = 'button', bindings = {'button:leftShoulder'}},
}

function Stage3D:init(entry)
    Stage3D.super.init(self, entry)
    self.orbit = OrbitView({panes = self.panes, caption = self.panes > 1 and self.caption or 0, yaw = self.yaw, pitch = self.pitch})
    self.handles = {}
    self.moving = 'camera'
    self.dragged = nil
    self.held = nil
    self.reticle = false
    self.orbit.claim = function(x, y) return self:claim(x, y) end
    self.orbit.drag = function(x, y) self:drag(x, y) end
    self.orbit.drop = function(x, y) self:drop(x, y) end
end

-- Mounts the frame with the play area as the first focus, and loads the actions of the stage, the orbit view and the test. The table `options` takes what `Test:frame` takes and `actions`, the actions of the test, `move = false` for a test whose own actions take the directions, such as one that drives a character, `act`, the sentence of what the action does, which the hint names, and `orbit`, the options of `OrbitView.actions`. A test with handles gets the stepper `Move` at the top of its panel.
function Stage3D:frame(options)
    options.play = true
    self.moves = options.move ~= false
    self.acts = options.act ~= nil
    local controls = {}
    if #self.handles > 0 and self.moves then
        local items = {{id = 'camera', text = 'Camera'}}
        for _, handle in ipairs(self.handles) do
            items[#items + 1] = {id = handle.id, text = handle.text}
        end
        controls[1] = ui.formField{label = 'Move', ui.stepper{id = 'stageMoving', items = items, selected = 'camera', wrap = true, onChange = function(event) self.moving = event.value end}}
    end
    for _, control in ipairs(options.controls or {}) do
        controls[#controls + 1] = control
    end
    options.controls = #controls > 0 and controls or nil
    options.hint = self:hint(options)
    Stage3D.super.frame(self, options)

    local actions = {}
    for _, list in ipairs({self.moves and Stage3D.actions or {}, options.actions or {}, OrbitView.actions(options.orbit)}) do
        for _, action in ipairs(list) do
            actions[#actions + 1] = action
        end
    end
    self:loadActions({actions = actions})
end

-- The hint of the test followed by how every device moves the view and the handles and acts.
function Stage3D:hint(options)
    local parts = {options.hint}
    if #self.handles > 0 then
        parts[#parts + 1] = 'Drag a ring to move what it marks, or pick it under Move and move it with the arrows, WASD, the left stick or the remote.'
        parts[#parts + 1] = 'Drag elsewhere or use the right stick to turn the view, and the wheel, a pinch, Z and X or the triggers to move closer.'
    else
        parts[#parts + 1] = 'Drag the view or use the right stick to turn it, and the wheel, a pinch, Z and X or the triggers to move closer.'
    end
    -- A test whose own actions take the directions takes the buttons too, so only a tap acts there.
    if options.act and not self.moves then
        parts[#parts + 1] = options.act .. ' with a tap.'
    elseif options.act then
        parts[#parts + 1] = options.act .. ' with a tap, Space, Enter, the south button or select.'
    end
    return table.concat(parts, ' ')
end

-- Adds a handle that the person drags through the world. The table `options` takes the `id` and the `text` of the handle, `get`, a function that returns where it stands, and `set`, a function that moves it there, the `color` of its ring, the index of its `pane`, the first by default, and how it moves: `'ground'` across the level it stands at, `'wall'` up and across a wall that faces the camera, or `'sky'` around the point `center` at its distance, as the sun moves around the scene. The optional `box` keeps it inside a box of the world.
function Stage3D:addHandle(options)
    local handle = {id = options.id, text = options.text, get = options.get, set = options.set, color = options.color or Test.warm, pane = options.pane or 1, plane = options.plane or 'ground', center = options.center, box = options.box}
    self.handles[#self.handles + 1] = handle
    return handle
end

-- The handle that the stepper `Move` picks, or `nil` for the camera.
function Stage3D:movingHandle()
    for _, handle in ipairs(self.handles) do
        if handle.id == self.moving then
            return handle
        end
    end
    return nil
end

-- Picks the next handle, or the one before it, after the camera and around again.
function Stage3D:pickNext(step)
    local ids = {'camera'}
    for _, handle in ipairs(self.handles) do
        ids[#ids + 1] = handle.id
    end
    local place = 1
    for index, id in ipairs(ids) do
        if id == self.moving then
            place = index
        end
    end
    self.moving = ids[(place - 1 + step) % #ids + 1]
    self:set('stageMoving', {selected = self.moving})
end

-- The camera of the pane of the index.
function Stage3D:eye(pane)
    return self.orbit.panes[pane or 1].eye
end

-- The render world of the pane of the index.
function Stage3D:renderWorld(pane)
    return self.orbit.panes[pane or 1].world
end

-- Where a handle lands on the screen, and whether it lies in front of its camera.
function Stage3D:project(handle)
    local x, y, depth = self:eye(handle.pane):project(handle.get())
    return x, y, depth > 0
end

-- The handle within reach of a point of the screen, the nearest when several are.
function Stage3D:handleAt(x, y)
    local best, bestDistance = nil, Stage3D.handleReach
    for _, handle in ipairs(self.handles) do
        local hx, hy, front = self:project(handle)
        local distance = math.sqrt((hx - x) ^ 2 + (hy - y) ^ 2)
        if front and distance < bestDistance then
            best, bestDistance = handle, distance
        end
    end
    return best
end

-- Where the ray of the screen meets the surface a handle moves on: the level it stands at, the wall through it that faces the camera, or the sphere around its center.
function Stage3D:dragPoint(handle, ray)
    local at = handle.get()
    if handle.plane == 'sky' then
        local center = handle.center
        local radius = (at - center):length()
        local hit = ray:cast(m.sphere(center, radius))
        if hit then
            return hit.point
        end
        local closest = ray:at(math.max((center - ray.origin):dot(ray.direction), 0))
        return center + (closest - center):normalized() * radius
    end
    local normal = m.vec3(0, 1, 0)
    if handle.plane == 'wall' then
        local forward = self:eye(handle.pane).forward
        normal = m.vec3(forward.x, 0, forward.z):normalized()
    end
    local hit = ray:cast(m.planeFromPoint(normal, at))
    if hit and hit.distance < 1000 then
        return hit.point
    end
    return nil
end

-- Moves a handle to a point, kept inside its box and, for the sky, above the horizon of its center.
function Stage3D:place(handle, point)
    if handle.box then
        point = m.vec3(m.clamp(point.x, handle.box.min.x, handle.box.max.x), m.clamp(point.y, handle.box.min.y, handle.box.max.y), m.clamp(point.z, handle.box.min.z, handle.box.max.z))
    end
    if handle.plane == 'sky' and point.y < handle.center.y + 0.05 then
        local radius = (handle.get() - handle.center):length()
        local flat = m.vec3(point.x - handle.center.x, 0, point.z - handle.center.z)
        local level = flat:length() > 1.0e-4 and flat:normalized() or m.vec3(1, 0, 0)
        point = handle.center + (level * math.cos(0.05) + m.vec3(0, math.sin(0.05), 0)) * radius
    end
    handle.set(point)
end

-- Moves the handle that `Move` picks by the stick or the keys: across the ground along the turn of the camera, up and across a wall, or around the sky.
function Stage3D:steer(handle, x, y, dt)
    local eye = self:eye(handle.pane)
    local at = handle.get()
    local reach = (at - eye.position):length()
    local step = reach * Stage3D.handleSpeed * dt
    local right = m.vec3(eye.right.x, 0, eye.right.z):normalized()
    local ahead = m.vec3(eye.forward.x, 0, eye.forward.z):normalized()
    if handle.plane == 'sky' then
        local radius = (at - handle.center):length()
        local direction = (at - handle.center) / radius
        local turned = m.fromAxisAngle({0, 1, 0}, -x * dt * 1.2):rotate(direction)
        local axis = m.vec3(0, 1, 0):cross(turned)
        if axis:length() > 1.0e-4 then
            turned = m.fromAxisAngle(axis:normalized(), y * dt * 1.2):rotate(turned)
        end
        self:place(handle, handle.center + turned:normalized() * radius)
    elseif handle.plane == 'wall' then
        self:place(handle, at + right * (x * step) + m.vec3(0, -y * step, 0))
    else
        self:place(handle, at + right * (x * step) - ahead * (y * step))
    end
end

-- Called with the ray of the world and the pane where the person acts: a tap of the play area, or the action button at the middle of the view. Tests that act override it.
function Stage3D:act(ray, pane)
end

-- Called while the person holds the action button over the middle of the view, with the phase `began` at the start, which a test answers with `true` when it takes the hold, such as to grab a body, then with `moved` and the ray in every frame while the directions turn the camera and the held thing with it, and once with `ended`. Tests that grab override it.
function Stage3D:hold(ray, pane, phase)
    return false
end

-- Called when a press of the mouse or a finger starts over the play area, which a test answers with `true` when it takes the press, such as to grab a body, and then with the ray as the press moves and once more at its end. A press on a handle drags the handle before a test sees it.
function Stage3D:press(ray, pane, phase)
    return false
end

-- The ray of the world under a point of the screen, and the pane it lies in.
function Stage3D:rayAt(x, y)
    for index, pane in ipairs(self.orbit.panes) do
        if pane.view and pane.view:contains({x, y}) then
            return pane.eye:ray(x, y), index
        end
    end
    return self:eye(1):ray(x, y), 1
end

-- The ray through the middle of the view of the first pane, where the cross of the action stands.
function Stage3D:centerRay()
    local view = self.orbit.panes[1].view or self.stage
    return self:eye(1):ray(view.x + view.width / 2, view.y + view.height / 2), 1
end

-- A press of the mouse or a finger first takes the handle under it, then goes to the test, and else turns the camera.
function Stage3D:claim(x, y)
    local handle = self:handleAt(x, y)
    if handle then
        self.dragged = handle
        self.moving = handle.id
        self:set('stageMoving', {selected = handle.id})
        return true
    end
    local ray, pane = self:rayAt(x, y)
    if self:press(ray, pane, 'began') then
        self.pressing = pane
        return true
    end
    return false
end

function Stage3D:drag(x, y)
    local ray = self:rayAt(x, y)
    if self.dragged then
        local point = self:dragPoint(self.dragged, ray)
        if point then
            self:place(self.dragged, point)
        end
    elseif self.pressing then
        self:press(ray, self.pressing, 'moved')
    end
end

function Stage3D:drop(x, y)
    if self.pressing then
        self:press(self:rayAt(x, y), self.pressing, 'ended')
    end
    self.dragged, self.pressing = nil, nil
end

-- Follows the play area, the presses and the devices. Tests call it first from their own update.
function Stage3D:update(dt)
    Stage3D.super.update(self, dt)
    local orbit = self.orbit
    orbit:update(dt, self.stage)
    if not self.stage then
        return
    end
    if orbit.tapped and self.acts then
        local ray, pane = self:rayAt(orbit.tapX, orbit.tapY)
        self:act(ray, pane)
    end
    if not self.moves then
        return
    end

    if input.pressed('stageNext') then
        self:pickNext(1)
    elseif input.pressed('stagePrevious') then
        self:pickNext(-1)
    end
    local x, y = input.vector('stageMove')
    local handle = not self.held and self:movingHandle()
    if handle and (x ~= 0 or y ~= 0) then
        self:steer(handle, x, y, dt)
    elseif x ~= 0 or y ~= 0 then
        orbit.yaw = orbit.yaw - x * OrbitView.stickTurn * dt
        orbit.pitch = m.clamp(orbit.pitch - y * OrbitView.stickTurn * dt, OrbitView.lowestPitch, OrbitView.highestPitch)
        orbit:place()
    end
    self:followAction(dt)
    if self.held then
        self:hold(self:centerRay(), self.held, 'moved')
    end
end

-- The action button acts with a short press, and holds what the test takes with a long one, at the cross in the middle of the view.
function Stage3D:followAction(dt)
    if not self.acts then
        return
    end
    if input.pressed('stageAct') then
        self.actTime = 0
        self.reticle = true
    end
    if input.down('stageAct') and self.actTime then
        self.actTime = self.actTime + dt
        if not self.held and self.actTime >= Stage3D.tapTime then
            local ray, pane = self:centerRay()
            self.held = self:hold(ray, pane, 'began') and pane or nil
            if not self.held then
                self.actTime = nil
            end
        end
    end
    if input.released('stageAct') then
        if self.held then
            self:hold(self:centerRay(), self.held, 'ended')
        elseif self.actTime and self.actTime < Stage3D.tapTime then
            self:act(self:centerRay())
        end
        self.held, self.actTime = nil, nil
    end
    if input.lastDevice() == 'touch' then
        self.reticle = false
    end
end

-- Draws the worlds through the cameras, then the handles, the cross of the action and what the test draws over them in the coordinates of the screen, clipped to the play area, so a handle near its edge never draws over the frame around it.
function Stage3D:render()
    self.orbit:render(self.stage)
    if not self.area then
        return
    end
    graphics2d.beginScreen({order = 1})
    graphics2d.pushClip(self.stage)
    self:drawHandles()
    if self.reticle and self.acts then
        local view = self.orbit.panes[1].view or self.stage
        local x, y = view.x + view.width / 2, view.y + view.height / 2
        graphics2d.drawRing(x, y, 14, 3, self.held and Test.warm or '#E6FFFFFF', {layer = 60})
        graphics2d.drawCircle(x, y, 3, '#E6FFFFFF', {layer = 60})
    end
    self:draw(self.area)
end

-- Each handle shows as a ring with its name, brighter while it moves, with a line down to the level of the ground under it.
function Stage3D:drawHandles()
    for _, handle in ipairs(self.handles) do
        local x, y, front = self:project(handle)
        if front then
            local at = handle.get()
            local active = handle == self.dragged or handle.id == self.moving
            if handle.plane ~= 'sky' and at.y > 0.05 then
                local gx, gy, groundFront = self:eye(handle.pane):project(m.vec3(at.x, 0, at.z))
                if groundFront then
                    graphics2d.drawLine(x, y, gx, gy, 2, '#80FFFFFF', {layer = 50})
                    graphics2d.drawCircle(gx, gy, 4, '#80FFFFFF', {layer = 50})
                end
            end
            graphics2d.drawCircle(x, y, Stage3D.handleRadius, active and '#B0101420' or '#80101420', {layer = 51})
            graphics2d.drawRing(x, y, Stage3D.handleRadius, active and 5 or 3, handle.color, {layer = 52})
            Test.caption(handle.text, x + Stage3D.handleRadius + 8, y, {size = 18, color = '#FFFFFFFF', anchor = {0, 0.5}, wrap = false, layer = 52})
        end
    end
end

return Stage3D
