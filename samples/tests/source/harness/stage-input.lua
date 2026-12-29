-- The devices of a 3D test: the handles that the person selects and drags through the world, each a marker in the world that keeps its size on the screen and, while it is selected, the move gizmo of the engine whose arrows and squares drag it along the axes of the world, the presses of the mouse and the fingers, the stick and the keys that move the aim cursor, the camera or a handle, and the action button that acts at the aim cursor. It keeps its state and its methods apart from the stage, so the methods that a test adds to its stage never take the place of one of them. While the automatic run plays the test, it drags every handle by the path of a press, moves it with the path of the stick and drags an arrow of its gizmo, so an unattended run takes every handle through what a person does with it.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')

local Labels3D = require('harness.labels3d')
local Results = require('harness.results')
local Test = require('harness.test')
local runner = require('harness.runner')

local StageInput = haylen.class('StageInput')

-- The distance in points within which a press takes a handle, the radius of its marker on the screen, and the speed of a handle that a stick or the keys move, in shares of the distance of the camera each second.
StageInput.handleReach = 44
StageInput.handleRadius = 11
StageInput.handleSpeed = 0.5

-- The strength of the glow of a marker, which shows it in its own color under the exposure of the stage, and the outlines of a marker, a thin dark one that sets it apart from what lies behind it and shows it through what hides it, and a bright one while it is selected.
StageInput.markerGlow = 2.6
StageInput.markerOutline = {color = '#D9101420', width = 1.5, hiddenOpacity = 0.5}
StageInput.selectedOutline = {color = '#FFFFFFFF', width = 3, hiddenOpacity = 0.7}

-- The length of the arrows of the gizmo of the selected handle in points of the screen, the shares of that length where the automatic run may press an arrow, in the order it tries them, and the room in points around the arrows, their cones and squares that the name of the handle stays off.
StageInput.gizmoSize = 120
StageInput.gizmoGrips = {0.75, 0.6, 0.9, 0.5, 0.35}
StageInput.gizmoRoom = 16

-- How long a press of the action button may last to count as a tap rather than a hold.
StageInput.tapTime = 0.3

-- How fast the aim cursor crosses the free part of the view at the start of a move and at most once the move went on for a second, in shares of its height each second, how many points a full stick turns the camera each second, and the radius of the ring of the aim cursor.
StageInput.aimSpeed = 0.35
StageInput.aimTopSpeed = 1.2
StageInput.turnSpeed = 600
StageInput.aimRadius = 14

-- The frames that the automatic run drags each handle for, then moves it with the stick, then drags an arrow of its gizmo, and the points of the screen that the drag of the marker and the drag of the arrow travel.
StageInput.tourDragFrames = 12
StageInput.tourSteerFrames = 8
StageInput.tourArrowFrames = 8
StageInput.tourTravel = m.vec2(90, 40)
StageInput.tourArrowTravel = 40

-- The seconds that each frame of the automatic run moves the stick for, so the stick carries a handle as far on a slow machine as on a fast one.
StageInput.tourStep = 1 / 60

-- The steps that lay the gizmo where the first grip of its arrow meets the marker of another handle, each one taking the arrow on the screen where the step before left the gizmo.
StageInput.overMarkerSteps = 3

-- The actions of the play area that move what the stepper `Move` picks, act and pick the next handle.
StageInput.actions = {
    {name = 'stageMove', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {{binding = 'stick:left', angularDeadZone = 0.26}}},
    {name = 'stageAct', type = 'button', bindings = {'key:space', 'key:enter', 'button:south'}},
    {name = 'stageNext', type = 'button', bindings = {'key:c', 'button:rightShoulder'}},
    {name = 'stagePrevious', type = 'button', bindings = {'button:leftShoulder'}},
}

-- The input of the 3D stage of the test `test`, which takes the presses of its orbit view before the turn of the camera.
function StageInput:init(test)
    self.test = test
    self.handles = {}
    self.moving = 'camera'
    self.dragged = nil
    self.pressing = nil
    self.held = nil
    self.actTime = nil
    self.aim = nil
    self.aimTime = 0
    self.aimShown = true
    self.moves = true
    self.acts = false
    self.picks = false
    self.tour = nil
    self.pressAt = nil
    self.selected = nil
    self.gizmo = nil
    self.gizmoHeld = false
    self.markerMesh = nil
    self.markerMaterials = {}
    local orbit = test.orbit
    orbit.claim = function(x, y) return self:claim(x, y) end
    orbit.drag = function(x, y) self:drag(x, y) end
    orbit.drop = function(x, y) self:drop(x, y) end
end

-- Adds a handle, with the options of `Stage3D:addHandle`.
function StageInput:addHandle(options)
    local test = self.test
    local pane = options.pane or 1
    local handle = {id = options.id, text = options.text, get = options.get, set = options.set, color = options.color or Test.warm, pane = pane, plane = options.plane or 'ground', center = options.center, box = options.box, size = options.size or 0, start = options.get()}
    handle.label = test.stageLabels:add({text = options.text, at = options.get(), size = handle.size, ring = StageInput.handleRadius, pane = pane, eye = test:eye(pane)})
    handle.labelSide = handle.label.side
    self.markerMesh = self.markerMesh or graphics3d.newMesh(graphics3d.primitives.sphere({radius = 1, widthSegments = 24, heightSegments = 12}))
    handle.marker = test:renderWorld(pane):add({mesh = self.markerMesh, materials = {self:markerMaterial(handle.color)}, transform = m.compose(handle.start), castsShadows = false})
    handle.marker.outline = StageInput.markerOutline
    self.handles[#self.handles + 1] = handle
    return handle
end

-- The material of the markers of a color, which glows in that color, so a marker reads the same in the light and in the shade, made once for each color.
function StageInput:markerMaterial(color)
    local material = self.markerMaterials[color]
    if not material then
        local tone = m.color(color)
        material = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, roughness = 1, emissiveColor = {r = tone.r, g = tone.g, b = tone.b, a = 1}, emissiveStrength = StageInput.markerGlow})
        self.markerMaterials[color] = material
    end
    return material
end

-- Selects a handle, which its marker shows with a bright outline and the stepper `Move` with its name, or nothing for `nil`.
function StageInput:select(handle)
    if self.selected == handle then
        return
    end
    if self.selected then
        self.selected.marker.outline = StageInput.markerOutline
    end
    self.selected = handle
    if handle then
        handle.marker.outline = StageInput.selectedOutline
    end
    self:placeGizmo(handle)
end

-- Puts the move gizmo of the engine on a handle that moves across the ground or a wall, with the arrows of the axes it moves along: `x` and `z` across the ground and every axis on a wall. A handle of the sky, which moves around a point, and no handle hide it.
function StageInput:placeGizmo(handle)
    local gizmo = self.gizmo
    if gizmo then
        gizmo:release()
        gizmo.visible = false
    end
    self.gizmoHeld = false
    self:guardLabel(self.guarded, nil)
    self.guarded = nil
    if not handle or handle.plane == 'sky' then
        return
    end
    gizmo = gizmo or graphics3d.newGizmo({modes = {'move'}, viewMove = false, size = StageInput.gizmoSize})
    self.gizmo = gizmo
    gizmo.world = self.test:renderWorld(handle.pane)
    gizmo.moveAxes = {x = true, y = handle.plane == 'wall', z = true}
    gizmo.position = handle.get()
    gizmo.visible = true
    self.guarded = handle
end

-- Keeps the name of a handle off the rectangle of the screen `rect`, the arrows of its gizmo, on the side of its marker that the arrows reach least, or lets it go back to its own side for `nil`. The label looks for its place again whenever the side changes, and keeps it while the arrows stay on their sides.
function StageInput:guardLabel(handle, rect)
    if not handle then
        return
    end
    local label = handle.label
    local side = handle.labelSide
    if rect then
        local x, y = self:project(handle)
        local reaches = {right = rect.x + rect.width - x, left = x - rect.x, above = y - rect.y, below = rect.y + rect.height - y}
        side = label.guard and label.side or 'above'
        for _, each in ipairs({'above', 'left', 'right', 'below'}) do
            if not label.guard and reaches[each] < reaches[side] then
                side = each
            end
        end
    end
    if side ~= label.side then
        label.side, label.place = side, nil
    end
    label.guard = rect
end

-- The points of the screen where the gizmo of a handle shows through the camera `eye`: its middle and the tip of each arrow it shows, or `nil` while it lies behind the camera.
function StageInput:gizmoArrows(handle, eye)
    local at = self.gizmo.position
    local middle = StageInput.screenScale(eye, at)
    if not middle then
        return nil
    end
    local axes = {m.vec3(1, 0, 0), m.vec3(0, 0, 1)}
    if handle.plane == 'wall' then
        axes[3] = m.vec3(0, 1, 0)
    end
    local tips = {}
    for _, axis in ipairs(axes) do
        local offset = StageInput.arrowOffset(eye, at, axis)
        if offset then
            tips[#tips + 1] = middle + offset
        end
    end
    return middle, tips
end

-- Where the point `at` of the world shows on the screen of the camera `eye` and how many points of the screen one meter spans there, or `nil` while it lies behind the camera.
function StageInput.screenScale(eye, at)
    local x, y, depth = eye:project(at)
    local ux, uy, upDepth = eye:project(at + eye.up)
    local perMeter = math.sqrt((ux - x) ^ 2 + (uy - y) ^ 2)
    if depth <= 0 or upDepth <= 0 or perMeter < 1.0e-6 then
        return nil
    end
    return m.vec2(x, y), perMeter
end

-- The arrow of the axis `axis` of a gizmo at the point `at` on the screen of the camera `eye`, from its middle to its tip, which a view along the axis shortens, or `nil` while either end lies behind the camera.
function StageInput.arrowOffset(eye, at, axis)
    local middle, perMeter = StageInput.screenScale(eye, at)
    if not middle then
        return nil
    end
    local tx, ty, depth = eye:project(at + axis * (StageInput.gizmoSize / perMeter))
    if depth <= 0 then
        return nil
    end
    return m.vec2(tx, ty) - middle
end

-- The rectangle of the screen around the middle and the arrows of the gizmo, grown by the room that the name of its handle stays off.
function StageInput.arrowsRect(middle, tips)
    local left, top, right, bottom = middle.x, middle.y, middle.x, middle.y
    for _, tip in ipairs(tips) do
        left, top, right, bottom = math.min(left, tip.x), math.min(top, tip.y), math.max(right, tip.x), math.max(bottom, tip.y)
    end
    local room = StageInput.gizmoRoom
    return m.rect2d(left - room, top - room, right - left + 2 * room, bottom - top + 2 * room)
end

-- The gizmo of the selected handle while it shows, and the camera of its pane.
function StageInput:shownGizmo()
    local gizmo = self.gizmo
    if not gizmo or not gizmo.visible or not self.selected then
        return nil, nil
    end
    return gizmo, self.test:eye(self.selected.pane)
end

-- Keeps the gizmo on the selected handle and lays it out through the camera of its pane, with the handle under the mouse lit.
function StageInput:followGizmo()
    local gizmo, eye = self:shownGizmo()
    if not gizmo then
        return
    end
    if not self.gizmoHeld then
        gizmo.position = self.selected.get()
    end
    if input.lastDevice() == 'keyboardMouse' and input.mouseInside() and not self.gizmoHeld then
        gizmo:hover(eye, input.mousePosition())
    else
        gizmo:hover(eye)
    end
    gizmo:draw(eye)
    local middle, tips = self:gizmoArrows(self.selected, eye)
    self:guardLabel(self.selected, middle and StageInput.arrowsRect(middle, tips) or nil)
end

-- The options of a press of the gizmo: the wider reach of a finger.
function StageInput.pressOptions()
    return {touch = input.lastDevice() == 'touch'}
end

-- Places the marker of every handle where the handle stands, at the size that keeps its radius on the screen, and hides a marker that lies behind its camera.
function StageInput:followMarkers()
    for _, handle in ipairs(self.handles) do
        local at = handle.get()
        local _, perMeter = StageInput.screenScale(self.test:eye(handle.pane), at)
        handle.marker.visible = perMeter ~= nil
        if perMeter then
            local radius = StageInput.handleRadius / perMeter
            handle.marker.transform = m.compose(at, nil, m.vec3(radius, radius, radius))
        end
    end
end

-- The items of the stepper `Move`: the aim cursor of a test that acts, the camera and then every handle, whose items take ids of their own, so a handle may share its id with the aim cursor or the camera.
function StageInput:moveItems()
    local items = {}
    if self.acts then
        items[1] = {id = 'aim', text = 'Aim'}
    end
    items[#items + 1] = {id = 'camera', text = 'Camera'}
    for _, handle in ipairs(self.handles) do
        items[#items + 1] = {id = StageInput.itemOf(handle), text = handle.text}
    end
    return items
end

-- The id of the item of the stepper `Move` that picks the handle.
function StageInput.itemOf(handle)
    return 'handle:' .. handle.id
end

-- Moves the aim cursor, the camera or the handle of the item of the id with the stick and the keys from now on.
function StageInput:pick(id)
    self.moving = id
    self:select(self:movingHandle())
end

-- The handle that the stepper `Move` picks, or `nil` for the camera.
function StageInput:movingHandle()
    for _, handle in ipairs(self.handles) do
        if StageInput.itemOf(handle) == self.moving then
            return handle
        end
    end
    return nil
end

-- Picks the next handle, or the one before it, after the aim cursor and the camera and around again.
function StageInput:pickNext(step)
    local ids = {}
    for _, item in ipairs(self:moveItems()) do
        ids[#ids + 1] = item.id
    end
    local place = 1
    for index, id in ipairs(ids) do
        if id == self.moving then
            place = index
        end
    end
    self:show(ids[(place - 1 + step) % #ids + 1])
end

-- Picks the item of the id and shows it in the stepper `Move`.
function StageInput:show(id)
    self.moving = id
    self:select(self:movingHandle())
    self.test:set('stageMoving', {selected = id})
end

-- The free part of the first pane, where the aim cursor moves.
function StageInput:aimArea()
    local pane = self.test.orbit.panes[1]
    return pane.free or pane.view or self.test.stage
end

-- The point of the screen of the aim cursor, which starts in the middle of the free part of the first pane and stays inside it.
function StageInput:aimPoint()
    local free = self:aimArea()
    local at = self.aim or m.vec2(free.x + free.width / 2, free.y + free.height / 2)
    self.aim = m.vec2(m.clamp(at.x, free.x, free.x + free.width), m.clamp(at.y, free.y, free.y + free.height))
    return self.aim
end

-- The ray under the aim cursor, and the pane it lies in.
function StageInput:aimRay()
    local at = self:aimPoint()
    return self.test:rayAt(at.x, at.y)
end

-- Moves the aim cursor by the directions over the seconds of the frame, faster the longer the move goes on.
function StageInput:moveAim(x, y, dt)
    self.aimTime = self.aimTime + dt
    self.aimShown = true
    local speed = m.lerp(StageInput.aimSpeed, StageInput.aimTopSpeed, math.min(self.aimTime, 1)) * self:aimArea().height * dt
    self.aim = self:aimPoint() + m.vec2(x, y) * speed
end

-- Where a handle lands on the screen, and whether it lies in front of its camera.
function StageInput:project(handle)
    local x, y, depth = self.test:eye(handle.pane):project(handle.get())
    return x, y, depth > 0
end

-- Keeps what the handles remember in its place in the world after the origin of the world moved by the `DVec3` `offset`. The gizmo measures a drag from where it began, so a drag of its arrows ends, while a drag of a marker goes on.
function StageInput:shiftOrigin(offset)
    if self.gizmoHeld then
        self:drop(self.pressAt.x, self.pressAt.y)
    end
    for _, handle in ipairs(self.handles) do
        handle.start = offset:rebase(handle.start)
        if handle.target then
            handle.target = offset:rebase(handle.target)
        end
        if handle.center then
            handle.center = offset:rebase(handle.center)
        end
        if handle.box then
            handle.box = m.box3d(offset:rebase(handle.box.min), offset:rebase(handle.box.max))
        end
    end
end

-- The names of the handles that stand where the test put them and whose markers leave the free part of their panes or lie behind their cameras, so the framing check fails a test that starts a handle out of sight.
function StageInput:hiddenHandles()
    local hidden = {}
    local radius = StageInput.handleRadius
    for _, handle in ipairs(self.handles) do
        local free = self.test.orbit.panes[handle.pane].free
        local x, y, front = self:project(handle)
        local started = (handle.get() - handle.start):length() < 1.0e-4
        local inside = free and front and x - radius >= free.x and y - radius >= free.y and x + radius <= free.x + free.width and y + radius <= free.y + free.height
        if started and not inside then
            hidden[#hidden + 1] = handle.text
        end
    end
    return hidden
end

-- The handle within reach of a point of the screen, the nearest when several are.
function StageInput:handleAt(x, y)
    local best, bestDistance = nil, StageInput.handleReach
    for _, handle in ipairs(self.handles) do
        local distance = self:markerDistance(handle, x, y)
        if distance < bestDistance then
            best, bestDistance = handle, distance
        end
    end
    return best
end

-- How far a point of the screen lies from the middle of the marker of a handle, endless for a handle behind its camera.
function StageInput:markerDistance(handle, x, y)
    local hx, hy, front = self:project(handle)
    if not front then
        return math.huge
    end
    return math.sqrt((hx - x) ^ 2 + (hy - y) ^ 2)
end

-- Starts a drag of an arrow or a square of the gizmo of the selected handle under a press in its pane, and tells whether the gizmo took the press.
function StageInput:pressGizmo(x, y)
    local gizmo, eye = self:shownGizmo()
    if not gizmo then
        return false
    end
    local ray, pane = self.test:rayAt(x, y)
    if pane ~= self.selected.pane or not gizmo:press(eye, ray, StageInput.pressOptions()) then
        return false
    end
    self.dragged = self.selected
    self.gizmoHeld = true
    return true
end

-- Where the ray of the screen meets the surface a handle moves on: the level it stands at, the wall through it that faces the camera, or the sphere around its center.
function StageInput:dragPoint(handle, ray)
    local at = handle.get()
    if handle.plane == 'sky' then
        local center = handle.center
        local radius = (at - center):length()
        local hit = ray:cast(m.sphere3d(center, radius))
        if hit then
            return hit.point
        end
        local closest = ray:at(math.max((center - ray.origin):dot(ray.direction), 0))
        return center + (closest - center):normalized() * radius
    end
    local normal = m.vec3(0, 1, 0)
    if handle.plane == 'wall' then
        local forward = self.test:eye(handle.pane).forward
        normal = m.vec3(forward.x, 0, forward.z):normalized()
    end
    local hit = ray:cast(m.plane3dFromPoint(normal, at))
    if hit and hit.distance < 1000 then
        return hit.point
    end
    return nil
end

-- Moves a handle to a point, kept inside its box and, for the sky, above the horizon of its center.
function StageInput:moveHandle(handle, point)
    point = StageInput.inBox(handle, point)
    if handle.plane == 'sky' and point.y < handle.center.y + 0.05 then
        local radius = (handle.get() - handle.center):length()
        local flat = m.vec3(point.x - handle.center.x, 0, point.z - handle.center.z)
        local level = flat:length() > 1.0e-4 and flat:normalized() or m.vec3(1, 0, 0)
        point = handle.center + (level * math.cos(0.05) + m.vec3(0, math.sin(0.05), 0)) * radius
    end
    handle.target = point
    handle.set(point)
end

-- The point inside the box of a handle nearest to a point, or the point itself for a handle without a box.
function StageInput.inBox(handle, point)
    local box = handle.box
    if not box then
        return point
    end
    return m.vec3(m.clamp(point.x, box.min.x, box.max.x), m.clamp(point.y, box.min.y, box.max.y), m.clamp(point.z, box.min.z, box.max.z))
end

-- Moves a handle by the stick or the keys: across the ground along the turn of the camera, up and across a wall, or around the sky.
function StageInput:steer(handle, x, y, dt)
    local eye = self.test:eye(handle.pane)
    local at = handle.get()
    local reach = (at - eye.position):length()
    local step = reach * StageInput.handleSpeed * dt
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
        self:moveHandle(handle, handle.center + turned:normalized() * radius)
    elseif handle.plane == 'wall' then
        self:moveHandle(handle, at + right * (x * step) + m.vec3(0, -y * step, 0))
    else
        self:moveHandle(handle, at + right * (x * step) - ahead * (y * step))
    end
end

-- A press of the mouse or a finger first selects and drags the handle under it, then goes to the press of the test, and else turns the camera.
function StageInput:claim(x, y)
    self.pressAt = m.vec2(x, y)
    local handle = self:handleAt(x, y)
    local onMarker = handle and self:markerDistance(handle, x, y) <= StageInput.handleRadius
    if not onMarker and self:pressGizmo(x, y) then
        return true
    end
    if handle then
        self.dragged = handle
        self:show(StageInput.itemOf(handle))
        return true
    end
    local ray, pane = self.test:rayAt(x, y)
    if self.test:press(ray, pane, 'began', x, y) then
        self.pressing = pane
        return true
    end
    return false
end

function StageInput:drag(x, y)
    self.pressAt = m.vec2(x, y)
    local ray = self.test:rayAt(x, y)
    if self.gizmoHeld then
        self:dragGizmo(ray)
    elseif self.dragged then
        local point = self:dragPoint(self.dragged, ray)
        if point then
            self:moveHandle(self.dragged, point)
        end
    elseif self.pressing then
        self.test:press(ray, self.pressing, 'moved', x, y)
    end
end

-- Follows the drag of the gizmo to a ray and moves the handle where the gizmo took it, kept inside its box, which the gizmo then follows.
function StageInput:dragGizmo(ray)
    local gizmo, eye = self:shownGizmo()
    if gizmo and gizmo:drag(eye, ray, StageInput.pressOptions()) then
        self:moveHandle(self.dragged, gizmo.position)
        gizmo.position = self.dragged.target
    end
end

function StageInput:drop(x, y)
    if self.pressing then
        self.test:press(self.test:rayAt(x, y), self.pressing, 'ended', x, y)
    end
    if self.gizmoHeld and self.gizmo then
        self.gizmo:release()
    end
    self.dragged, self.pressing, self.pressAt, self.gizmoHeld = nil, nil, nil, false
end

-- The item of the stepper `Move` that nothing selected picks: the aim cursor of a test that acts, else the camera.
function StageInput:restingItem()
    return self.acts and 'aim' or 'camera'
end

-- Lets go of the handle that a press drags, the press that the test took and the hold of the action button, as their ends do, or else lets go of the selected handle, and tells whether any of them was held, so Back goes through the layers from the top before it leaves the test.
function StageInput:release()
    local released = self.dragged ~= nil or self.pressing ~= nil or self.held ~= nil
    if not released and self.selected then
        self:show(self:restingItem())
        return true
    end
    if self.dragged or self.pressing then
        local at = self.pressAt or self:aimPoint()
        self:drop(at.x, at.y)
    end
    if self.held then
        self.test:hold(self:aimRay(), self.held, 'ended')
    end
    self.held, self.actTime = nil, nil
    return released
end

-- Whether the person points with the mouse or a finger in this frame, which needs no aim cursor.
function StageInput.isPointing()
    local dx, dy = input.mouseDelta()
    return dx ~= 0 or dy ~= 0 or input.mousePressed('left') or input.lastDevice() == 'touch'
end

-- Follows the taps, the stick, the keys and the action button, after the orbit view followed the play area.
function StageInput:update(dt)
    local test = self.test
    local orbit = test.orbit
    if StageInput.isPointing() then
        self.aimShown = false
    end
    if orbit.tapped and self.selected then
        self:show(self:restingItem())
    elseif orbit.tapped and self.acts then
        local ray, pane = test:rayAt(orbit.tapX, orbit.tapY)
        test:act(ray, pane)
    end
    if runner.current == test then
        self:followTour()
    end
    if not self.moves then
        return
    end

    if self.picks and input.pressed('stageNext') then
        self:pickNext(1)
    elseif self.picks and input.pressed('stagePrevious') then
        self:pickNext(-1)
    end
    local x, y = input.vector('stageMove')
    local handle = not self.held and self:movingHandle()
    if x == 0 and y == 0 then
        self.aimTime = 0
    elseif handle then
        self:steer(handle, x, y, dt)
    elseif self.moving == 'aim' or self.held then
        self:moveAim(x, y, dt)
    else
        orbit:turnBy(x * StageInput.turnSpeed * dt, y * StageInput.turnSpeed * dt)
    end
    self:followAction(dt)
    if self.held then
        test:hold(self:aimRay(), self.held, 'moved')
    end
end

-- The action button acts with a short press, and holds what the test takes with a long one, at the aim cursor.
function StageInput:followAction(dt)
    if not self.acts then
        return
    end
    local test = self.test
    if input.pressed('stageAct') then
        self.actTime = 0
        self.aimShown = true
    end
    if input.down('stageAct') and self.actTime then
        self.actTime = self.actTime + dt
        if not self.held and self.actTime >= StageInput.tapTime then
            local ray, pane = self:aimRay()
            self.held = test:hold(ray, pane, 'began') and pane or nil
            if not self.held then
                self.actTime = nil
            end
        end
    end
    if input.released('stageAct') then
        if self.held then
            test:hold(self:aimRay(), self.held, 'ended')
        elseif self.actTime and self.actTime < StageInput.tapTime then
            test:act(self:aimRay())
        end
        self.held, self.actTime = nil, nil
    end
end

-- Whether the automatic run still has handles to take through their drags.
function StageInput:isTouring()
    if #self.handles == 0 then
        return false
    end
    return self.tour == nil or self.handles[self.tour.index] ~= nil
end

-- Takes each handle in turn through a drag of a press over the screen, a move of the stick and a drag of an arrow of its gizmo, one frame at a time, once the play area has a size. The drag of the marker of the last handle ends with Back instead of a lift, which lets go of the handle and keeps the test.
function StageInput:followTour()
    if #self.handles == 0 or not self.test.stage then
        return
    end
    local tour = self.tour or {index = 1, frame = 0}
    self.tour = tour
    local handle = self.handles[tour.index]
    if not handle then
        return
    end

    local dragFrames, steerFrames = StageInput.tourDragFrames, StageInput.tourSteerFrames
    local arrowFrom = dragFrames + steerFrames + 2
    local arrowTo = arrowFrom + StageInput.tourArrowFrames
    tour.frame = tour.frame + 1
    if tour.frame == 1 then
        local x, y = self:project(handle)
        tour.from = m.vec2(x, y)
        tour.start = handle.get()
        tour.claimed = self:claim(x, y) and self.dragged == handle
        tour.selected = self.selected == handle
    elseif tour.frame <= dragFrames then
        local at = tour.from + StageInput.tourTravel * ((tour.frame - 1) / (dragFrames - 1))
        self:drag(at.x, at.y)
    elseif tour.frame == dragFrames + 1 then
        tour.dragged = handle.get()
        if tour.index == #self.handles then
            self.test:cancel()
            self:checkBack(handle)
        else
            local at = tour.from + StageInput.tourTravel
            self:drop(at.x, at.y)
        end
    elseif tour.frame <= dragFrames + steerFrames + 1 then
        self:steer(handle, -1, 0.5, StageInput.tourStep)
    elseif tour.frame <= arrowTo and handle.plane ~= 'sky' then
        self:followTourArrow(handle, tour, tour.frame - arrowFrom)
    else
        self:checkTour(handle, tour)
        if tour.index == #self.handles then
            self:checkDeselect(handle)
        end
        tour.index, tour.frame = tour.index + 1, 0
    end
end

-- Presses an arrow of the gizmo of the selected handle at the step 0 of the arrow, drags it along the axis toward the middle of the box of the handle over the steps that follow and lifts it at the last step, then settles whether the arrow took the press and moved the handle along its axis alone.
function StageInput:followTourArrow(handle, tour, step)
    if step == 0 then
        self:checkTourLabel(handle)
        local arrow = self:tourArrow(handle)
        tour.arrow = arrow
        if not arrow then
            return
        end
        self:checkTourArrowBesideMarker(handle, arrow)
        local eye = self.test:eye(handle.pane)
        local middle = StageInput.screenScale(eye, handle.get())
        local offset = StageInput.arrowOffset(eye, handle.get(), arrow.axis)
        arrow.from = middle and offset and self:arrowGrip(handle, middle, offset)
        arrow.start = StageInput.inBox(handle, handle.get())
        if not arrow.from then
            tour.arrow = nil
            self:checkTourArrow(handle, arrow)
            return
        end
        arrow.claimed = self:claim(arrow.from.x, arrow.from.y) and self.gizmoHeld and self.gizmo.held == arrow.name
        return
    end
    local arrow = tour.arrow
    if not arrow then
        return
    end
    local at = arrow.from + arrow.direction * (arrow.sign * StageInput.tourArrowTravel * step / StageInput.tourArrowFrames)
    if step < StageInput.tourArrowFrames then
        self:drag(at.x, at.y)
        return
    end
    self:drop(at.x, at.y)
    self:checkTourArrow(handle, arrow)
end

-- The point of the screen where the automatic run presses the arrow of the gizmo whose middle shows at `middle` and whose arrow runs over `offset` on the screen: the first share of `StageInput.gizmoGrips` whose point lies inside the view of the pane of the handle, past whose edge the arrow does not show, and clear of the marker of every other handle, since a press on a marker takes its handle, or `nil` when no share has such a point.
function StageInput:arrowGrip(handle, middle, offset)
    local view = self.test.orbit.panes[handle.pane].view
    for _, share in ipairs(StageInput.gizmoGrips) do
        local point = middle + offset * share
        local clear = view == nil or view:contains(point)
        for _, other in ipairs(self.handles) do
            if other ~= handle and self:markerDistance(other, point.x, point.y) <= StageInput.handleRadius then
                clear = false
            end
        end
        if clear then
            return point
        end
    end
    return nil
end

-- Settles whether the automatic run takes an arrow of the gizmo when the marker of another handle of its pane covers the point where it presses the arrow first, as the gizmo stands where the handles of a test lead it. For that one press the gizmo stands where its first grip meets that marker, then goes back to its handle. A handle alone in its pane has no other marker to check.
function StageInput:checkTourArrowBesideMarker(handle, arrow)
    local gizmo, eye = self:shownGizmo()
    local other = nil
    for _, each in ipairs(self.handles) do
        local _, _, front = self:project(each)
        if not other and each ~= handle and each.pane == handle.pane and front then
            other = each
        end
    end
    if not gizmo or not other then
        return
    end

    -- The gizmo moves on the plane through the handle that faces the camera until its first grip lands on the marker.
    local x, y = self:project(other)
    local marker = m.vec2(x, y)
    local facing = m.plane3dFromPoint(eye.forward, handle.get())
    local at = handle.get()
    for _ = 1, StageInput.overMarkerSteps do
        local offset = StageInput.arrowOffset(eye, at, arrow.axis)
        if not offset then
            break
        end
        local middle = marker - offset * StageInput.gizmoGrips[1]
        local hit = eye:ray(middle.x, middle.y):cast(facing)
        if not hit then
            break
        end
        at = hit.point
    end

    gizmo.position = at
    local middle = StageInput.screenScale(eye, at)
    local offset = StageInput.arrowOffset(eye, at, arrow.axis)
    local grip = middle and offset and self:arrowGrip(handle, middle, offset)
    local claimed = grip ~= nil and self:claim(grip.x, grip.y) and self.gizmoHeld and gizmo.held == arrow.name
    if grip then
        self:drop(grip.x, grip.y)
    end
    gizmo.position = handle.get()
    local detail
    if claimed then
        detail = string.format('The arrow %s took the press beside the marker of %s.', arrow.name, other.text)
    elseif not grip then
        detail = string.format('The marker of %s or the edge of the view takes every point where the run presses the arrow %s.', other.text, arrow.name)
    else
        detail = string.format('The press at the arrow %s beside the marker of %s did not take it.', arrow.name, other.text)
    end
    local test = self.test
    test.results = test.results or Results(test.entry.code)
    test.results:set('stageArrowBesideMarker-' .. handle.id, claimed and 'pass' or 'fail', string.format('An arrow of the gizmo of the handle %s takes the press of the run beside the marker of another handle', handle.text), detail)
end

-- Settles whether the name of the selected handle stands clear of every arrow of its gizmo, which the label drew in the frame before, as a person sees it before they grab an arrow.
function StageInput:checkTourLabel(handle)
    local test = self.test
    local gizmo, eye = self:shownGizmo()
    local bounds = handle.label.gui:bounds('plate')
    local middle, tips = nil, nil
    if gizmo then
        middle, tips = self:gizmoArrows(handle, eye)
    end
    local crossed = nil
    for _, tip in ipairs(tips or {}) do
        if bounds and StageInput.crosses(bounds, middle, tip) then
            crossed = tip
        end
    end
    local clear = gizmo ~= nil and middle ~= nil and bounds ~= nil and crossed == nil
    local detail
    if not gizmo or not middle then
        detail = 'The gizmo of the selected handle did not show.'
    elseif not bounds then
        detail = 'The name of the handle did not show.'
    elseif crossed then
        detail = string.format('The name at %.0f, %.0f covers the arrow that ends at %.0f, %.0f.', bounds.x, bounds.y, crossed.x, crossed.y)
    else
        detail = 'The name stands clear of every arrow of the gizmo.'
    end
    test.results = test.results or Results(test.entry.code)
    test.results:set('stageGizmoLabel-' .. handle.id, clear and 'pass' or 'fail', string.format('The name of the handle %s stands clear of the arrows of its gizmo', handle.text), detail)
end

-- Whether the segment of the screen from `from` to `to` passes through the rectangle `rect`, checked at points closer together than a point of the screen.
function StageInput.crosses(rect, from, to)
    local steps = math.max(1, math.ceil((to - from):length()))
    for step = 0, steps do
        local at = from + (to - from) * (step / steps)
        if at.x >= rect.x and at.y >= rect.y and at.x <= rect.x + rect.width and at.y <= rect.y + rect.height then
            return true
        end
    end
    return false
end

-- The arrow of the gizmo that the automatic run drags on a handle: the arrow of `x` or `z` that shows longer on the screen among those whose axis the box of the handle leaves room along, with the direction of the arrow on the screen and the sign that carries the handle toward the middle of its box.
function StageInput:tourArrow(handle)
    local eye = self.test:eye(handle.pane)
    local at = handle.get()
    local x, y = eye:project(at)
    local reach = (at - eye.position):length() * 0.05
    local box = handle.box
    local best = nil
    for _, axis in ipairs({{name = 'moveX', direction = m.vec3(1, 0, 0)}, {name = 'moveZ', direction = m.vec3(0, 0, 1)}}) do
        local ax, ay = eye:project(at + axis.direction * reach)
        local onScreen = m.vec2(ax - x, ay - y)
        local room = box and (box.max - box.min):dot(axis.direction) or 1
        if room > 1.0e-3 and onScreen:length() > 1.0e-3 and (not best or onScreen:length() > best.length) then
            local middle = box and (box.min + box.max) * 0.5 or at
            local sign = (middle - at):dot(axis.direction) >= 0 and 1 or -1
            best = {name = axis.name, axis = axis.direction, direction = onScreen:normalized(), length = onScreen:length(), sign = sign}
        end
    end
    return best
end

-- Settles whether the press of the automatic run took the arrow of the gizmo and its drag moved the handle along the axis of the arrow and along no other axis, from where the handle stands inside its box, since a test may place what the handle moves on a surface of its own near the point it was handed.
function StageInput:checkTourArrow(handle, arrow)
    local test = self.test
    local start = arrow.start
    local target = handle.target or handle.get()
    local along = (target - start):dot(arrow.axis)
    local across = (target - start) - arrow.axis * along
    local moved = arrow.claimed and StageInput.isFinite(target) and math.abs(along) > 1.0e-4 and across:length() < 1.0e-3
    local detail
    if not arrow.from then
        detail = string.format('The markers of other handles or the edge of the view take every point where the run presses the arrow %s.', arrow.name)
    elseif not arrow.claimed then
        detail = string.format('The press at the arrow %s of the gizmo did not take it.', arrow.name)
    else
        detail = string.format('The arrow %s took it from (%.2f, %.2f, %.2f) to (%.2f, %.2f, %.2f).', arrow.name, start.x, start.y, start.z, target.x, target.y, target.z)
    end
    test.results = test.results or Results(test.entry.code)
    test.results:set('stageArrow-' .. handle.id, moved and 'pass' or 'fail', string.format('An arrow of the gizmo moves the handle %s along its axis', handle.text), detail)
end

-- Settles whether a Back while a handle is selected and nothing is held lets go of the selection and keeps the test, which a later Back leaves.
function StageInput:checkDeselect(handle)
    local test = self.test
    local selected = self.selected == handle
    test:cancel()
    local kept = selected and self.selected == nil and runner.current == test
    test.results = test.results or Results(test.entry.code)
    test.results:set('stageDeselect', kept and 'pass' or 'fail', 'Back lets go of the selected handle before it leaves the test', kept and 'The selection was let go, and the test stayed.' or (selected and 'Back did not let go of the selection, or it left the test.' or string.format('The press of the automatic run left the handle %s unselected.', handle.text)))
end

-- Settles whether the press of the automatic run took the handle, its drag moved it and the drag and the stick handed it finite points inside its box, so a press that misses the handle, a drag that raises, stalls or carries a handle out of its box fails the run. The test may still place what the handle moves on a surface of its own near that point, such as a walker on its navigation mesh.
function StageInput:checkTour(handle, tour)
    local test = self.test
    local start = tour.start
    local at = handle.get()
    local target = handle.target or at
    local finite = StageInput.isFinite(at) and StageInput.isFinite(target)
    local box, slack = handle.box, 1.0e-3
    local inside = not box or (target.x >= box.min.x - slack and target.y >= box.min.y - slack and target.z >= box.min.z - slack and target.x <= box.max.x + slack and target.y <= box.max.y + slack and target.z <= box.max.z + slack)
    local dragged = tour.claimed and tour.selected and StageInput.isFinite(tour.dragged) and (tour.dragged - start):length() > 1.0e-4
    local moved = finite and (at - start):length() > 1.0e-4
    local detail
    if not tour.claimed then
        detail = 'The press at the handle did not take it.'
    elseif not tour.selected then
        detail = 'The press at the handle did not select it.'
    elseif not dragged then
        detail = 'The drag of the press did not move it.'
    else
        detail = string.format('It went from (%.2f, %.2f, %.2f) to (%.2f, %.2f, %.2f)%s.', start.x, start.y, start.z, at.x, at.y, at.z, inside and '' or ', carried out of its box')
    end
    test.results = test.results or Results(test.entry.code)
    test.results:set('stageTour-' .. handle.id, dragged and finite and inside and moved and 'pass' or 'fail', string.format('A drag and the stick move the handle %s', handle.text), detail)
end

-- Settles whether Back in the middle of the drag of a handle let go of the handle and kept the test, which a second Back leaves.
function StageInput:checkBack(handle)
    local test = self.test
    local released = self.dragged == nil and self.pressing == nil
    test.results = test.results or Results(test.entry.code)
    test.results:set('stageBack-' .. handle.id, released and 'pass' or 'fail', string.format('Back lets go of the handle %s before it leaves the test', handle.text), released and 'The handle was let go, and the test stayed.' or 'The handle was still held after Back.')
end

-- Whether every coordinate of a point is a finite number.
function StageInput.isFinite(point)
    return math.abs(point.x) + math.abs(point.y) + math.abs(point.z) < math.huge
end

-- Places the markers, the gizmo of the selected handle and the labels of the handles where the handles stand once the input of the frame moved them, so the labels of the stage place each name beside its handle, clear of the size of the thing, of the arrows of the gizmo and of every other label.
function StageInput:follow()
    self:followMarkers()
    self:followGizmo()
    self:followLabels()
end

-- Moves the label of every handle to where the handle stands now.
function StageInput:followLabels()
    for _, handle in ipairs(self.handles) do
        Labels3D.move(handle.label, handle.get())
    end
end

-- Each handle above the ground shows a line from its marker down to the level of the ground under it, while its name is a label of the stage. The aim cursor shows as a ring that hides once the person points with the mouse or a finger, until a key, a stick or a remote moves it or acts at it again.
function StageInput:draw()
    local test = self.test
    for _, handle in ipairs(self.handles) do
        local x, y, front = self:project(handle)
        if front then
            local at = handle.get()
            local eye = test:eye(handle.pane)
            if handle.plane ~= 'sky' and at.y > 0.05 then
                local gx, gy, groundFront = eye:project(m.vec3(at.x, 0, at.z))
                local drop = m.vec2(gx - x, gy - y)
                if groundFront and drop:length() > StageInput.handleRadius then
                    local edge = m.vec2(x, y) + drop:normalized() * StageInput.handleRadius
                    graphics2d.drawLine(edge.x, edge.y, gx, gy, 2, '#80FFFFFF', {layer = 50})
                    graphics2d.drawCircle(gx, gy, 4, '#80FFFFFF', {layer = 50})
                end
            end
        end
    end
    if self.acts and self.aimShown then
        local at = self:aimPoint()
        local color = self.held and Test.warm or '#E6FFFFFF'
        graphics2d.drawRing(at.x, at.y, StageInput.aimRadius, 3, color, {layer = 60})
        graphics2d.drawCircle(at.x, at.y, 3, color, {layer = 60})
    end
end

return StageInput
