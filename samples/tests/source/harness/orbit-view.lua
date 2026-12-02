-- A 3D view of the play area of a test: a render world under a sky light and a sun that casts shadows, seen by a camera in perspective that circles a point of the world. Given a box of the world, the camera stays far enough to show the whole box in the play area of any shape. The person turns the camera by dragging over the play area with the mouse or a finger and with the right stick, and moves it closer or farther with the wheel, a pinch, Z and X or the triggers. A press that does not move far enough to turn the camera is a tap, which a test reads to point at the world.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Test = require('harness.test')

local OrbitView = haylen.class('OrbitView')

-- How far the camera turns for each point that the pointer travels and for each second of a full stick, how much each step of the wheel moves it, how fast the keys and the triggers move it, and the travel in points past which a press turns the camera instead of tapping.
OrbitView.pointerTurn = 0.006
OrbitView.stickTurn = 1.8
OrbitView.wheelZoom = 1.12
OrbitView.keyZoom = 1.6
OrbitView.tapSlop = 8

-- The share of the play area that a framed box fills at most, and how much closer and farther than that the person moves the camera.
OrbitView.fill = 0.9
OrbitView.closest = 0.2
OrbitView.farthest = 2.5

-- The camera never looks up from under the ground nor straight down.
OrbitView.lowestPitch = math.rad(4)
OrbitView.highestPitch = math.rad(80)

-- The actions that turn and move the camera while the play area has the focus. A test whose stick or triggers do something else leaves them out.
function OrbitView.actions(options)
    options = options or {}
    local zoom = {name = 'orbitZoom', type = 'axis', positive = {'key:z'}, negative = {'key:x'}}
    if options.triggers ~= false then
        zoom.positive[#zoom.positive + 1] = 'axis:leftTrigger+'
        zoom.negative[#zoom.negative + 1] = 'axis:rightTrigger+'
    end
    local actions = {zoom}
    if options.stick ~= false then
        actions[#actions + 1] = {name = 'orbitTurn', type = 'vector', bindings = {'stick:right'}}
    end
    return actions
end

-- The table `options` takes the `target` the camera circles and its `distance` from it, or the `bounds`, a box that the camera frames around its middle, the `yaw` around the vertical and the `pitch` above the ground in radians, the direction of the `sun` and how far its `shadowDistance` reaches.
function OrbitView:init(options)
    options = options or {}
    self.target = options.target or m.vec3(0, 1, 0)
    self.distance = options.distance or 12
    self.yaw = options.yaw or math.rad(-25)
    self.pitch = options.pitch or math.rad(22)
    self.zoom = 1
    self.aspect = 16 / 9
    self.world = graphics3d.newRenderWorld()
    self.world:addLight({type = 'hemisphere', color = {r = 0.62, g = 0.74, b = 1, a = 1}, groundColor = {r = 0.32, g = 0.27, b = 0.22, a = 1}, intensity = 0.9})
    self.sun = self.world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.86, a = 1}, intensity = 3, direction = options.sun or m.vec3(-0.6, -2, -0.9), castsShadows = true, shadowCascades = 3, shadowDistance = options.shadowDistance or 60})
    self.eye = graphics3d.newCamera({clearColor = Test.stageColor, farPlane = 400})
    self.press = nil
    self.pinch = nil
    self.tapped = false
    if options.bounds then
        self:frame(options.bounds)
    end
    self:place()
end

-- Frames the box of the world in the play area at every turn of the camera.
function OrbitView:frame(box)
    self.bounds = box
    self.target = (box.min + box.max) * 0.5
end

-- The direction from the target to the camera.
function OrbitView:back()
    local level = math.cos(self.pitch)
    return m.vec3(math.sin(self.yaw) * level, math.sin(self.pitch), math.cos(self.yaw) * level)
end

-- The point the camera looks at and its distance from it that frame the box at the turn of the camera, as an editor frames what is selected. On each axis of the view the two sides of the view, narrowed to the share `fill`, touch the outermost corners of the box, so the box shows centered, and the axis that needs the camera farther back sets its distance. The point lies across from the camera at the depth of the middle of the box.
function OrbitView:fit()
    local forward = -self:back()
    local right = forward:cross(m.vec3(0, 1, 0)):normalized()
    local up = right:cross(forward)
    local tangentY = math.tan(self.eye:verticalFieldOfView(self.aspect) / 2) * OrbitView.fill
    local tangentX = tangentY * self.aspect

    -- Each corner bounds where the camera may stand across and up the view for the depth it stands at.
    local box = self.bounds
    local lowX, highX, lowY, highY = -math.huge, math.huge, -math.huge, math.huge
    for _, x in ipairs({box.min.x, box.max.x}) do
        for _, y in ipairs({box.min.y, box.max.y}) do
            for _, z in ipairs({box.min.z, box.max.z}) do
                local corner = m.vec3(x, y, z) - self.target
                local across, above, depth = corner:dot(right), corner:dot(up), corner:dot(forward)
                lowX, highX = math.max(lowX, across - tangentX * depth), math.min(highX, across + tangentX * depth)
                lowY, highY = math.max(lowY, above - tangentY * depth), math.min(highY, above + tangentY * depth)
            end
        end
    end

    local reach = math.max((lowX - highX) / (2 * tangentX), (lowY - highY) / (2 * tangentY))
    local pivot = self.target + right * ((lowX + highX) / 2) + up * ((lowY + highY) / 2)
    return pivot, reach
end

-- Places the camera on its circle around the point it looks at, as far as the framed box needs or at its distance from the target, times the zoom of the person.
function OrbitView:place()
    local pivot, reach = self.target, self.distance
    if self.bounds then
        pivot, reach = self:fit()
    end
    self.eye.position = pivot + self:back() * reach * self.zoom
    self.eye:lookAt(pivot)
end

-- Turns and moves the camera from the devices over the play area `stage`, and keeps in `tapped`, `tapX` and `tapY` whether a press ended without turning it this frame, and where.
function OrbitView:update(dt, stage)
    self.tapped = false
    if not stage then
        return
    end
    self.aspect = stage.width / stage.height
    self:follow(stage)
    local turnX, turnY = input.vector('orbitTurn')
    self.yaw = self.yaw - turnX * OrbitView.stickTurn * dt
    self.pitch = self.pitch + turnY * OrbitView.stickTurn * dt
    local zoom = input.value('orbitZoom')
    if zoom ~= 0 then
        self.zoom = self.zoom * OrbitView.keyZoom ^ (-zoom * dt)
    end
    local mouseX, mouseY = input.mousePosition()
    local _, wheel = input.mouseScroll()
    if wheel ~= 0 and stage:contains({mouseX, mouseY}) and not ui.usingPointer() then
        self.zoom = self.zoom / OrbitView.wheelZoom ^ wheel
    end
    self.pitch = m.clamp(self.pitch, OrbitView.lowestPitch, OrbitView.highestPitch)
    self.zoom = m.clamp(self.zoom, OrbitView.closest, OrbitView.farthest)
    self:place()
end

-- A press that starts over the play area turns the camera as it travels, one finger or the left button of the mouse, and two fingers pinch it closer or farther, each frame by the change since the last one.
function OrbitView:follow(stage)
    local touches = input.touches()
    local pinched = false
    for _, gesture in ipairs(input.gestures()) do
        if gesture.type == 'pinch' and stage:contains({gesture.x, gesture.y}) then
            self.zoom = self.zoom * (self.pinch or gesture.scale) / gesture.scale
            self.pinch = gesture.scale
            pinched = true
            self.press = nil
        end
    end
    if not pinched and #touches < 2 then
        self.pinch = nil
    end
    if pinched or #touches >= 2 then
        return
    end

    local x, y, down
    if #touches == 1 then
        x, y, down = touches[1].x, touches[1].y, true
    else
        x, y = input.mousePosition()
        down = input.mouseDown('left')
    end
    if down and not self.press and stage:contains({x, y}) and not ui.usingPointer() then
        self.press = {x = x, y = y, lastX = x, lastY = y, turning = false}
    elseif down and self.press then
        local press = self.press
        if not press.turning and math.abs(x - press.x) + math.abs(y - press.y) > OrbitView.tapSlop then
            press.turning = true
        end
        if press.turning then
            self.yaw = self.yaw - (x - press.lastX) * OrbitView.pointerTurn
            self.pitch = self.pitch + (y - press.lastY) * OrbitView.pointerTurn
        end
        press.lastX, press.lastY = x, y
    elseif not down and self.press then
        self.tapped = not self.press.turning
        self.tapX, self.tapY = self.press.x, self.press.y
        self.press = nil
    end
end

-- Draws the world over the play area, behind the canvases of the test, which take the stage camera of the harness on top of it.
function OrbitView:render(stage)
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    if not stage then
        return
    end
    self.eye.viewport = {x = (stage.x - visible.x) / visible.width, y = (stage.y - visible.y) / visible.height, width = stage.width / visible.width, height = stage.height / visible.height}
    graphics3d.render(self.world, self.eye)
end

-- Where a point of the world shows on the screen, and its distance in front of the camera, negative behind it.
function OrbitView:project(point)
    return self.eye:project(point)
end

-- The ray of the world under a point of the screen.
function OrbitView:ray(x, y)
    return self.eye:ray(x, y)
end

return OrbitView
