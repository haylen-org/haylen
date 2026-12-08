-- A 3D view of the play area of a test: one pane, or several that share the play area, each a render world under a sky light and a sun that casts shadows, seen by a camera in perspective that circles a point of the world. The cameras of the panes turn and move together, so worlds that a test compares show alike. Given a box of the world, each camera stays far enough to show the whole box in its pane, and the panes split the play area side by side or one above the other, whichever shows the box larger in a play area of that shape. The person turns the camera by dragging over the play area with the mouse or a finger and with the right stick, and moves it closer or farther with the wheel, a pinch, Z and X or the triggers. A press that does not move far enough to turn the camera is a tap, which a test reads to point at the world.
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

-- The share of a pane that a framed box fills at most, and how much closer and farther than that the person moves the camera.
OrbitView.fill = 0.9
OrbitView.closest = 0.2
OrbitView.farthest = 2.5

-- The room between two panes, in the units of the screen.
OrbitView.gap = 8

-- The angle that the cameras see along the longer side of their pane.
OrbitView.fieldOfView = math.rad(60)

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

-- The table `options` takes the number of `panes`, one by default, the `target` the cameras circle and their `distance` from it, or the `bounds`, a box that each camera frames around its middle, the `yaw` around the vertical and the `pitch` above the ground in radians, the direction of the `sun`, how far its `shadowDistance` reaches and the height of the `caption` that each pane keeps over its view in the units of the screen, none by default. Each pane of `panes` holds its `world`, its `sky` light, its `sun`, its camera `eye`, the `rect` of the screen it covers and the `view` under its caption that the camera draws into.
function OrbitView:init(options)
    options = options or {}
    self.target = options.target or m.vec3(0, 1, 0)
    self.distance = options.distance or 12
    self.yaw = options.yaw or math.rad(-25)
    self.pitch = options.pitch or math.rad(22)
    self.zoom = 1
    self.caption = options.caption or 0
    self.layout = 'columns'
    self.panes = {}
    for index = 1, options.panes or 1 do
        local world = graphics3d.newRenderWorld()
        local sky = world:addLight({type = 'hemisphere', color = {r = 0.62, g = 0.74, b = 1, a = 1}, groundColor = {r = 0.32, g = 0.27, b = 0.22, a = 1}, intensity = 0.9})
        local sun = world:addLight({type = 'directional', color = {r = 1, g = 0.95, b = 0.86, a = 1}, intensity = 3, direction = options.sun or m.vec3(-0.6, -2, -0.9), castsShadows = true, shadowCascades = 3, shadowDistance = options.shadowDistance or 60})
        self.panes[index] = {world = world, sky = sky, sun = sun, eye = graphics3d.newCamera({clear = 'depth', farPlane = 400, fieldOfView = OrbitView.fieldOfView})}
    end
    self.press = nil
    self.pinch = nil
    self.tapped = false
    if options.bounds then
        self:frame(options.bounds)
    end
    self:place()
end

-- Frames the box of the world in each pane at every turn of the camera, and splits the play area again for the box.
function OrbitView:frame(box)
    self.bounds = box
    self.target = (box.min + box.max) * 0.5
    self.arranged = nil
end

-- The direction from the target to the camera.
function OrbitView:back()
    local level = math.cos(self.pitch)
    return m.vec3(math.sin(self.yaw) * level, math.sin(self.pitch), math.cos(self.yaw) * level)
end

-- The point the camera looks at and its distance from it that frame the box at the turn of the camera in a view of the `aspect`, as an editor frames what is selected. On each axis of the view the two sides of the view, narrowed to the share `fill`, touch the outermost corners of the box, so the box shows centered, and the axis that needs the camera farther back sets its distance. The point lies across from the camera at the depth of the middle of the box.
function OrbitView:fit(aspect)
    local forward = -self:back()
    local right = forward:cross(m.vec3(0, 1, 0)):normalized()
    local up = right:cross(forward)
    local tangentY = OrbitView.tangent(aspect) * OrbitView.fill
    local tangentX = tangentY * aspect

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

-- The width over the height of the views of the panes, which all share one size.
function OrbitView:aspect()
    local view = self.panes[1].view
    if not view then
        return 16 / 9
    end
    return view.width / view.height
end

-- The part of the rectangle of a pane under its caption, which the camera of the pane draws into.
function OrbitView:viewOf(rect)
    return m.rect(rect.x, rect.y + self.caption, rect.width, rect.height - self.caption)
end

-- Places every camera on its circle around the point it looks at, as far as the framed box needs or at its distance from the target, times the zoom of the person.
function OrbitView:place()
    local pivot, reach = self.target, self.distance
    if self.bounds then
        pivot, reach = self:fit(self:aspect())
    end
    local position = pivot + self:back() * reach * self.zoom
    for _, pane in ipairs(self.panes) do
        pane.eye.position = position
        pane.eye:lookAt(pivot)
    end
end

-- The rectangles of the panes in the play area `stage`, side by side for the layout `columns` and one above the other for `rows`, with the gap between them.
function OrbitView:split(stage, layout)
    local count = #self.panes
    local rects = {}
    if layout == 'columns' then
        local width = (stage.width - OrbitView.gap * (count - 1)) / count
        for index = 1, count do
            rects[index] = m.rect(stage.x + (index - 1) * (width + OrbitView.gap), stage.y, width, stage.height)
        end
        return rects
    end
    local height = (stage.height - OrbitView.gap * (count - 1)) / count
    for index = 1, count do
        rects[index] = m.rect(stage.x, stage.y + (index - 1) * (height + OrbitView.gap), stage.width, height)
    end
    return rects
end

-- The tangent of half the angle that a view of the `aspect` spans from its bottom to its top. The field of view of the cameras spans the longer side of the view, so a wide pane never sees wider than the field of view and stretches nothing at its sides.
function OrbitView.tangent(aspect)
    local tangent = math.tan(OrbitView.fieldOfView / 2)
    if aspect > 1 then
        return tangent / aspect
    end
    return tangent
end

-- How many units of the screen a meter at the middle of the framed box spans in a pane of the rectangle.
function OrbitView:scale(rect)
    local view = self:viewOf(rect)
    local aspect = view.width / view.height
    local _, reach = self:fit(aspect)
    return view.height / (2 * OrbitView.tangent(aspect) * reach)
end

-- Splits the play area among the panes when its size, the visible area or the framed box changes: several panes take the layout that shows the box larger at the turn of the camera, so worlds that are wide stack in a wide play area and worlds that are tall stand side by side in a tall one. Each camera takes the viewport of its pane at once, so the rays of the first frame already go through the pane.
function OrbitView:arrange(stage)
    local visible = viewport.visibleRect()
    local key = string.format('%.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f', stage.x, stage.y, stage.width, stage.height, visible.x, visible.y, visible.width, visible.height)
    if key == self.arranged then
        return
    end
    self.arranged = key
    if #self.panes > 1 and self.bounds then
        local columns, rows = self:split(stage, 'columns'), self:split(stage, 'rows')
        self.layout = self:scale(rows[1]) > self:scale(columns[1]) and 'rows' or 'columns'
    end
    for index, rect in ipairs(self:split(stage, self.layout)) do
        local pane = self.panes[index]
        pane.rect = rect
        pane.view = self:viewOf(rect)
        pane.eye.fovAxis = pane.view.width > pane.view.height and 'horizontal' or 'vertical'
        local view = pane.view
        pane.eye.viewport = {x = (view.x - visible.x) / visible.width, y = (view.y - visible.y) / visible.height, width = view.width / visible.width, height = view.height / visible.height}
    end
end

-- Turns and moves the camera from the devices over the play area `stage`, and keeps in `tapped`, `tapX` and `tapY` whether a press ended without turning it this frame, and where.
function OrbitView:update(dt, stage)
    self.tapped = false
    if not stage then
        return
    end
    self:arrange(stage)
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

-- A press that starts over the play area turns the camera as it travels, one finger or the left button of the mouse, and two fingers pinch it closer or farther, each frame by the change since the last one. The function `claim` of the view, when a test gives one, takes a press where it starts by returning `true`, and then `drag` follows it and `drop` ends it instead of the turn of the camera.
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
        self.press = {x = x, y = y, lastX = x, lastY = y, turning = false, claimed = self.claim ~= nil and self.claim(x, y)}
    elseif down and self.press then
        local press = self.press
        if not press.turning and math.abs(x - press.x) + math.abs(y - press.y) > OrbitView.tapSlop then
            press.turning = true
        end
        if press.claimed then
            self.drag(x, y)
        elseif press.turning then
            self.yaw = self.yaw - (x - press.lastX) * OrbitView.pointerTurn
            self.pitch = self.pitch + (y - press.lastY) * OrbitView.pointerTurn
        end
        press.lastX, press.lastY = x, y
    elseif not down and self.press then
        if self.press.claimed then
            self.drop(self.press.lastX, self.press.lastY)
        end
        self.tapped = not self.press.turning and not self.press.claimed
        self.tapX, self.tapY = self.press.x, self.press.y
        self.press = nil
    end
end

-- Draws the world of each pane over its part of the play area, behind the canvases of the test, which take the stage camera of the harness on top of it. Each pane paints the color of the stage and its camera clears only the depth, so its surfaces draw over the same stage color as every other test and as its caption.
function OrbitView:render(stage)
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    if not stage then
        return
    end
    for _, pane in ipairs(self.panes) do
        graphics2d.drawRect(pane.rect or stage, Test.stageColor)
        graphics3d.render(pane.world, pane.eye)
    end
end

-- The ray of the world under a point of the screen through the camera of the pane under it, the first pane when the point lies in none.
function OrbitView:ray(x, y)
    for _, pane in ipairs(self.panes) do
        if pane.view and pane.view:contains({x, y}) then
            return pane.eye:ray(x, y)
        end
    end
    return self.panes[1].eye:ray(x, y)
end

return OrbitView
