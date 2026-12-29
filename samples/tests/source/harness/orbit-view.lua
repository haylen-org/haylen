-- The panes of a 3D test: one, or several that share the play area, each a render world under the light rig of the stage, seen by a camera in perspective that one orbit control of the engine turns around the subject. The cameras of the other panes copy the camera of the first, so worlds that a test compares show alike. The camera keeps a field of view of 40 degrees along the shorter side of its pane, so the perspective is the same in a wide window, on the headless player and on a tall phone, and it frames the box of the subject whole inside the part of the pane that the overlays of the test leave free, through a lens shift that puts the middle of that part on the axis of the camera, so the orbit still turns around the middle of the subject. Several panes split the play area side by side or one above the other, and four panes also in two rows of two, whichever shows the subject larger. The person turns the camera by dragging over the play area and with the right stick, pans it with a right or middle drag and two fingers, and moves it closer with the wheel, a pinch, Z and X or the triggers, within limits that never lose the subject.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local OrbitView = haylen.class('OrbitView')

-- The angle that the cameras see along the shorter side of their pane, about a lens of 33 millimeters.
OrbitView.fieldOfView = math.rad(40)

-- The share of the free part of a pane that the framed box fills along the axis that limits it, and how much closer and farther than the framed distance the person moves the camera.
OrbitView.fill = 0.75
OrbitView.closest = 0.35
OrbitView.farthest = 2.5

-- The camera looks down at the subject between these angles, so it never looks from under the ground nor straight down.
OrbitView.lowestPitch = math.rad(5)
OrbitView.highestPitch = math.rad(80)

-- The seconds over which the camera eases toward where the person moves it, and the seconds a framing glides over.
OrbitView.smoothing = 0.08
OrbitView.glide = 0.4

-- The radians that the camera turns for each point of a turn.
OrbitView.rotateSpeed = 0.005

-- How many points a full stick turns the camera by each second, the steps of zoom of each second of a held key or trigger and of a step of the wheel, and the travel in points past which a press turns the camera instead of tapping.
OrbitView.stickSpeed = 600
OrbitView.keyZoom = 8
OrbitView.tapSlop = 8

-- The room between two panes, in the units of the screen.
OrbitView.gap = 8

-- The light rig of every pane: a warm sun that casts the shadows, 45 degrees to the left of the starting camera and 50 degrees above the horizon, a fill of a neutral sky over a warm bounce of the ground, and the exposure and tone mapping, which together show a floor in the sun close to its base color. The fill gives the shade about two fifths of the light of a lit floor, as a studio fill does, so shadows read as shade with their colors and never sink into the toe of the tone mapping, which turns the darkest light black.
OrbitView.sunColor = {r = 1, g = 0.96, b = 0.9, a = 1}
OrbitView.sunIntensity = 6.6
OrbitView.sunTurn = math.rad(45)
OrbitView.sunHeight = math.rad(50)
OrbitView.skyColor = {r = 0.8, g = 0.83, b = 0.88, a = 1}
OrbitView.groundColor = {r = 0.72, g = 0.68, b = 0.62, a = 1}
OrbitView.skyIntensity = 4.5
OrbitView.exposure = 0.35
OrbitView.toneMapping = 'neutral'

-- The backdrop of the panes, a clear sky from the top down that stays still while the camera turns. Each camera of the stage paints it as the background image of its view, so the light of glows, trails and flares adds over it as it does over the world. The colors are the light that the exposure and the neutral curve of the stage show as a deep blue that fades into a pale horizon.
OrbitView.backdropLight = {{0, '#FF5283C6'}, {0.55, '#FF7BB7E1'}, {1, '#FFA4D3E7'}}

-- The share of its light that the backdrop keeps in a scene without a sun and a sky, a dark blue night.
OrbitView.nightShare = 0.05

-- The actions that turn, pan and move the camera and frame the subject again while the play area has the focus. A test whose stick or triggers do something else leaves them out.
function OrbitView.actions(options)
    options = options or {}
    local zoom = {name = 'orbitZoom', type = 'axis', positive = {'key:z'}, negative = {'key:x'}}
    if options.triggers ~= false then
        zoom.positive[#zoom.positive + 1] = 'axis:leftTrigger+'
        zoom.negative[#zoom.negative + 1] = 'axis:rightTrigger+'
    end
    local actions = {zoom, {name = 'orbitFrame', type = 'button', bindings = {'key:f', 'button:rightStick'}}}
    if options.stick ~= false then
        actions[#actions + 1] = {name = 'orbitTurn', type = 'vector', bindings = {{binding = 'stick:right', angularDeadZone = 0.17}}}
    end
    return actions
end

-- The table `options` takes the `owner` of the worlds of the panes, such as the scene of the test, the number of `panes`, one by default, the `bounds`, the box of the subject that the cameras frame, the `yaw` around the vertical and the `pitch` that the camera looks down at the start in radians, the fixed `distance` of a test that measures what the camera sees at a known distance, and the height of the `caption` that each pane keeps over its view in the units of the screen, none by default. Each pane of `panes` holds its `place`, the world of nodes that the owner holds, its render `world`, its `sky` light, its `sun`, its camera `eye`, the `rect` of the screen it covers, the `view` under its caption that the camera draws into and the `free` part of the view that the overlays leave.
function OrbitView:init(options)
    options = options or {}
    self.yaw = options.yaw or math.rad(-25)
    self.pitch = options.pitch or math.rad(28)
    self.distance = options.distance
    self.caption = options.caption or 0
    self.layout = 'columns'
    self.covers = {}
    self.panes = {}
    for index = 1, options.panes or 1 do
        local world, sky, sun, place = OrbitView.newWorld(self.yaw, options.owner)
        local eye = OrbitView.newEye()
        self.panes[index] = {place = place, world = world, sky = sky, sun = sun, eye = eye, ownRig = false}
    end
    self.press = nil
    self.pinch = nil
    self.fingers = {}
    self.tapped = false
    self.nudge = m.vec2(0, 0)
    self.framings = 0
    if options.bounds then
        self:frame(options.bounds)
    end
end

-- A world of nodes that the owner holds, whose render world stands under the light rig of the panes for a camera that starts at the yaw, with its sky and its sun, which it returns with the world of nodes. The trees of that world show their meshes in the render world and build their bodies in its physics world. A test whose scenes show other worlds makes them with it, so every world of the stage looks alike.
function OrbitView.newWorld(yaw, owner)
    local place = nodes.newWorld({owner = owner})
    local world, sky, sun = OrbitView.lightWorld(place, yaw)
    return world, sky, sun, place
end

-- Puts the light rig of the panes into the render world of a world of nodes, such as the one that a scene owns, and returns the render world, its sky and its sun.
function OrbitView.lightWorld(place, yaw)
    local world = graphics3d.renderWorld(place)
    local sky = world:addLight({type = 'hemisphere', color = OrbitView.skyColor, groundColor = OrbitView.groundColor, intensity = OrbitView.skyIntensity})
    local sun = world:addLight({type = 'directional', color = OrbitView.sunColor, intensity = OrbitView.sunIntensity, direction = OrbitView.sunDirection(yaw), castsShadows = true, shadowCascades = 2, shadowDistance = 30})
    return world, sky, sun
end

-- A camera of the conventions of the panes: a field of view of 40 degrees, the exposure and the tone mapping of the stage, ambient occlusion and the backdrop of the stage as the background image of its view. The table `options` takes the other properties of a camera, such as `fieldOfView` or `post`. A test that shows a world through cameras of its own, such as one that follows a car, makes them with it, so every view of the stage looks alike.
function OrbitView.newEye(options)
    local settings = {clear = 'image', background = OrbitView.background(1), farPlane = 400, fieldOfView = OrbitView.fieldOfView, exposure = OrbitView.exposure, post = {toneMapping = OrbitView.toneMapping}, effects = {'ambientOcclusion'}}
    for key, value in pairs(options or {}) do
        settings[key] = value
    end
    return graphics3d.newCamera(settings)
end

-- Gives a camera the rectangle of the screen to draw into, as a share of the visible area, and the axis of its field of view along the shorter side of the rectangle, as the cameras of the panes take them.
function OrbitView.place(eye, rect)
    local visible = viewport.visibleRect()
    eye.viewport = {x = (rect.x - visible.x) / visible.width, y = (rect.y - visible.y) / visible.height, width = rect.width / visible.width, height = rect.height / visible.height}
    eye.fovAxis = rect.width >= rect.height and 'vertical' or 'horizontal'
end

-- The direction the sun shines along for a camera that starts at the yaw: from 45 degrees to the left of the camera and 50 degrees above the horizon, so the faces toward the camera catch the light and the shadows fall to the right of what casts them.
function OrbitView.sunDirection(yaw)
    local toCamera = m.vec3(math.sin(yaw), 0, math.cos(yaw))
    local toLeft = m.vec3(-math.cos(yaw), 0, math.sin(yaw))
    local level = toCamera * math.cos(OrbitView.sunTurn) + toLeft * math.sin(OrbitView.sunTurn)
    local toSun = level * math.cos(OrbitView.sunHeight) + m.vec3(0, math.sin(OrbitView.sunHeight), 0)
    return -toSun
end

-- Frames the box of the subject in every pane, now and whenever the play area or its overlays change, from the turn of the camera as it stands, or from the starting yaw and pitch again when `restart` is `true`, such as for a subject in another place of the world.
function OrbitView:frame(box, restart)
    self.bounds = box
    self.arranged = nil
    if restart then
        self.control = nil
    end
end

-- Frames the subject again from where the camera turned to, gliding there, as the F key, the right stick pressed and a double tap on empty space do.
function OrbitView:frameAgain()
    if not self.control then
        return
    end
    self.transition = graphics3d.newCameraTransition(self.panes[1].eye, {duration = OrbitView.glide})
    self:fit(false)
end

-- Whether the camera still glides to the subject after the person asked to frame it again.
function OrbitView:isGliding()
    return self.transition ~= nil and not self.transition.finished
end

-- Carries the subject with its frame to a new middle, such as a vehicle that the camera follows: the box keeps its size around the middle, and the orbit eases its target there, as far from the middle as the framing put it, and keeps it within the box.
function OrbitView:moveSubject(middle)
    if not self.bounds then
        return
    end
    local half = (self.bounds.max - self.bounds.min) * 0.5
    self.bounds = m.box3d(middle - half, middle + half)
    if self.control then
        local target = middle + self.targetOffset
        self.control.targetBounds = OrbitView.targetBounds(self.bounds, target)
        self.control.target = target
    end
end

-- Follows the origin of the world of the panes, which moved by the `DVec3` `offset`: the subject, the cameras, their control and a framing that still glides keep their places in the world, so the panes show what they showed.
function OrbitView:shiftOrigin(offset)
    if self.bounds then
        self.bounds = m.box3d(offset:rebase(self.bounds.min), offset:rebase(self.bounds.max))
    end
    if not self.control then
        return
    end
    self.control:shiftOrigin(offset)
    if self:isGliding() then
        self.transition:shiftOrigin(offset)
    end
    self:copyCamera()
end

-- The box that the target of the orbit stays in: the subject with half its size of room on each side, and the target that the framing found, which lies on the axis of the view at the depth of the middle of the subject and so may lie outside that room, below a wide and flat subject seen from low.
function OrbitView.targetBounds(bounds, target)
    local half = (bounds.max - bounds.min) * 0.5
    return m.box3d(bounds.min - half, bounds.max + half):merged(target)
end

-- The turn of the camera around the vertical as the camera stands now, in radians, which grows as the camera circles to its right.
function OrbitView:currentYaw()
    local back = -self.panes[1].eye.forward
    return math.atan(back.x, back.z)
end

-- The direction from the target to the camera at the starting turn.
function OrbitView:back()
    local level = math.cos(self.pitch)
    return m.vec3(math.sin(self.yaw) * level, math.sin(self.pitch), math.cos(self.yaw) * level)
end

-- The part of the rectangle of a pane under its caption, which the camera of the pane draws into.
function OrbitView:viewOf(rect)
    return m.rect2d(rect.x, rect.y + self.caption, rect.width, rect.height - self.caption)
end

-- The largest part of the view that no cover reaches: each cover that lies over the view keeps the side of the view beside it with the most room.
function OrbitView:freeOf(view)
    local free = view
    for _, cover in ipairs(self.covers) do
        local left, top = math.max(free.x, cover.x), math.max(free.y, cover.y)
        local right, bottom = math.min(free.x + free.width, cover.x + cover.width), math.min(free.y + free.height, cover.y + cover.height)
        if right > left and bottom > top then
            local sides = {
                m.rect2d(free.x, free.y, left - free.x, free.height),
                m.rect2d(right, free.y, free.x + free.width - right, free.height),
                m.rect2d(free.x, free.y, free.width, top - free.y),
                m.rect2d(free.x, bottom, free.width, free.y + free.height - bottom),
            }
            local best = sides[1]
            for _, side in ipairs(sides) do
                if side.width * side.height > best.width * best.height then
                    best = side
                end
            end
            free = best
        end
    end
    return free
end

-- The layouts that the panes take: side by side, one above the other, and for four panes also two rows of two.
function OrbitView:layouts()
    if #self.panes == 4 then
        return {'columns', 'rows', 'grid'}
    end
    return {'columns', 'rows'}
end

-- The rectangles of the panes in the play area `stage`, side by side for the layout `columns`, one above the other for `rows` and two rows of two for `grid`, with the gap between them.
function OrbitView:split(stage, layout)
    local count = #self.panes
    local rects = {}
    if layout == 'grid' then
        local width = (stage.width - OrbitView.gap) / 2
        local height = (stage.height - OrbitView.gap) / 2
        for index = 1, count do
            local column, row = (index - 1) % 2, (index - 1) // 2
            rects[index] = m.rect2d(stage.x + column * (width + OrbitView.gap), stage.y + row * (height + OrbitView.gap), width, height)
        end
        return rects
    end
    if layout == 'columns' then
        local width = (stage.width - OrbitView.gap * (count - 1)) / count
        for index = 1, count do
            rects[index] = m.rect2d(stage.x + (index - 1) * (width + OrbitView.gap), stage.y, width, stage.height)
        end
        return rects
    end
    local height = (stage.height - OrbitView.gap * (count - 1)) / count
    for index = 1, count do
        rects[index] = m.rect2d(stage.x, stage.y + (index - 1) * (height + OrbitView.gap), stage.width, height)
    end
    return rects
end

-- The framing of the subject by the camera of the first pane, turned as it is, in a pane of the rectangle, with the free part of its view as the area.
function OrbitView:framingIn(rect)
    local eye = self.panes[1].eye
    local view = self:viewOf(rect)
    local free = self:freeOf(view)
    eye.fovAxis = view.width >= view.height and 'vertical' or 'horizontal'
    local area = {x = (free.x - view.x) / view.width, y = (free.y - view.y) / view.height, width = free.width / view.width, height = free.height / view.height}
    return graphics3d.framing(eye, self.bounds, view.width / view.height, {area = area, padding = (1 - OrbitView.fill) / 2})
end

-- The units of the screen that one meter of the subject spans at its framed distance in a pane of the rectangle. The field of view runs along the shorter side of the view, so a smaller view frames the subject from about the same distance and shows it smaller, and the distance alone never tells which layout shows the subject larger.
function OrbitView:framedScale(rect)
    local view = self:viewOf(rect)
    local focal = math.min(view.width, view.height) / 2 / math.tan(OrbitView.fieldOfView / 2)
    return focal / self:framingIn(rect).distance
end

-- Splits the play area among the panes when its size, the visible area, the covers or the framed box change: several panes take the layout that shows the subject larger on the screen, so worlds that are wide stack in a wide play area, worlds that are tall stand side by side in a tall one and four worlds take two rows of two where that shows them larger. Each camera takes the viewport of its pane at once, so the rays of the first frame already go through the pane, and the subject is framed again.
function OrbitView:arrange(stage)
    local visible = viewport.visibleRect()
    local parts = {stage.x, stage.y, stage.width, stage.height, visible.x, visible.y, visible.width, visible.height}
    for _, cover in ipairs(self.covers) do
        for _, value in ipairs({cover.x, cover.y, cover.width, cover.height}) do
            parts[#parts + 1] = value
        end
    end
    for index, value in ipairs(parts) do
        parts[index] = string.format('%.1f', value)
    end
    local key = table.concat(parts, ' ')
    if key == self.arranged then
        return
    end
    self.arranged = key
    if not self.control then
        self:turnToStart()
    end
    if #self.panes > 1 and self.bounds then
        local largest = 0
        for _, layout in ipairs(self:layouts()) do
            local scale = self:framedScale(self:split(stage, layout)[1])
            if scale > largest then
                largest = scale
                self.layout = layout
            end
        end
    end
    for index, rect in ipairs(self:split(stage, self.layout)) do
        local pane = self.panes[index]
        pane.rect = rect
        pane.view = self:viewOf(rect)
        pane.free = self:freeOf(pane.view)
        OrbitView.place(pane.eye, pane.view)
    end
    if self.bounds then
        self:fit(true)
    end
end

-- Turns the camera of the first pane to the starting yaw and pitch, looking at the middle of the subject.
function OrbitView:turnToStart()
    local eye = self.panes[1].eye
    local target = self.bounds and (self.bounds.min + self.bounds.max) * 0.5 or m.vec3(0, 1, 0)
    eye.position = target + self:back() * 10
    eye:lookAt(target)
end

-- Frames the subject in the free part of the first pane from the turn of its camera: the camera takes the place and the lens shift of the framing, and a new orbit control around the middle of the subject keeps the camera between the pitch limits, between the closest and the farthest distance around the framed one, and its target within the box of the subject grown by half its size. The `fresh` framing of a new size also fits the shadows of the sun to the subject, in two cascades that reach past it by twice its radius, in every pane whose rig the test did not take.
function OrbitView:fit(fresh)
    local pane = self.panes[1]
    local eye = pane.eye
    local framed = self:framingIn(pane.rect)
    local distance = self.distance or framed.distance
    eye.projection = 'frustum'
    eye.edges = framed.edges
    eye.position = framed.target - eye.forward * distance
    self.targetOffset = framed.target - self.bounds:center()
    self.control = graphics3d.newOrbitControl(eye, {
        target = framed.target,
        distance = distance,
        minDistance = distance * OrbitView.closest,
        maxDistance = distance * OrbitView.farthest,
        minPitch = -OrbitView.highestPitch,
        maxPitch = -OrbitView.lowestPitch,
        targetBounds = OrbitView.targetBounds(self.bounds, framed.target),
        smoothing = OrbitView.smoothing,
        rotateSpeed = OrbitView.rotateSpeed,
        stickSpeed = OrbitView.stickSpeed,
    })
    self.framed = distance
    self.framings = self.framings + 1
    if fresh then
        local radius = (self.bounds.max - self.bounds.min):length() * 0.5
        for _, each in ipairs(self.panes) do
            if not each.ownRig then
                each.sun.shadowCascades = 2
                each.sun.shadowDistance = distance + radius * 2
            end
        end
    end
    self:copyCamera()
end

-- The cameras of the other panes take the place, the turn and the lens of the first.
function OrbitView:copyCamera()
    local eye = self.panes[1].eye
    for index = 2, #self.panes do
        local other = self.panes[index].eye
        other.position = eye.position
        other.rotation = eye.rotation
        other.fovAxis = eye.fovAxis
        other.projection = eye.projection
        other.edges = eye.edges
    end
end

-- Turns, pans and moves the camera from the devices over the play area `stage`, whose `covers` are the rectangles of the overlays of the test on the screen, and keeps in `tapped`, `tapX` and `tapY` whether a press ended without turning the camera this frame, and where, in `doubleTapped` whether a double tap landed there, and in `moved` whether the person turned, panned or zoomed the camera.
function OrbitView:update(dt, stage, covers)
    self.tapped = false
    self.doubleTapped = false
    self.moved = false
    if not stage then
        return
    end
    self.covers = covers or {}
    self:arrange(stage)
    -- A stage without a subject has no camera to turn, but its presses still reach the test, such as one that looks around with a camera of its own.
    local motion = {rotate = m.vec2(0, 0), pan = m.vec2(0, 0), zoom = 0}
    self:follow(stage, motion)
    if not self.control then
        return
    end
    local turnX, turnY = input.vector('orbitTurn')
    motion.rotate = motion.rotate + m.vec2(turnX, turnY) * (OrbitView.stickSpeed * dt) + self.nudge
    self.nudge = m.vec2(0, 0)
    motion.zoom = motion.zoom + input.value('orbitZoom') * OrbitView.keyZoom * dt
    local mouseX, mouseY = input.mousePosition()
    local _, wheel = input.mouseScroll()
    if wheel ~= 0 and stage:contains({mouseX, mouseY}) and not ui.usingPointer() then
        motion.zoom = motion.zoom + wheel
    end
    if input.pressed('orbitFrame') then
        self:frameAgain()
    end
    self:turn(dt, motion)
end

-- Turns the camera in the next update by a turn in points of the screen, as the directions of the stage do while they move the camera.
function OrbitView:turnBy(x, y)
    self.nudge = self.nudge + m.vec2(x, y)
end

-- Moves the camera by the motion of the frame through the orbit control, and the glide of a framing over it, and keeps in `moved` whether the person moved the camera.
function OrbitView:turn(dt, motion)
    self.moved = motion.rotate:length() > 0 or motion.pan:length() > 0 or motion.zoom ~= 0
    self.control:update(dt, motion)
    if self:isGliding() then
        self.transition:apply(self.panes[1].eye, dt)
    end
    self:copyCamera()
end

-- The fingers that no GUI and no thing of the world kept as they landed, which move the camera until they lift, so two fingers that pinch a thing leave the camera alone.
function OrbitView:freeTouches()
    local fingers, free = {}, {}
    for _, touch in ipairs(input.touches()) do
        if self.fingers[touch.id] == nil then
            fingers[touch.id] = not ui.usingPointer(touch.id)
        else
            fingers[touch.id] = self.fingers[touch.id]
        end
        if fingers[touch.id] then
            free[#free + 1] = touch
        end
    end
    self.fingers = fingers
    return free
end

-- A press that starts over the play area turns the camera as it travels, one finger or the left button of the mouse, a right or middle drag pans it, and two fingers pan it with their middle and pinch it closer or farther. The function `claim` of the view, when the stage gives one, takes a press where it starts by returning `true`, and then `drag` follows it and `drop` ends it instead of the turn of the camera.
function OrbitView:follow(stage, motion)
    local touches = self:freeTouches()
    for _, gesture in ipairs(input.gestures()) do
        if gesture.type == 'doubleTap' and stage:contains({gesture.x, gesture.y}) then
            self.doubleTapped = true
            self.tapX, self.tapY = gesture.x, gesture.y
        end
    end
    if #touches >= 2 then
        self:followPinch(touches, motion)
        return
    end
    self.pinch = nil

    -- A finger that a thing keeps drives the mouse too, which then stays off the camera.
    local mouseX, mouseY = input.mousePosition()
    local mouse = next(self.fingers) == nil
    if mouse and (input.mouseDown('right') or input.mouseDown('middle')) and stage:contains({mouseX, mouseY}) then
        local dx, dy = input.mouseDelta()
        motion.pan = motion.pan + m.vec2(dx, dy)
        return
    end

    local x, y, down, usingUi
    if #touches == 1 then
        x, y, down, usingUi = touches[1].x, touches[1].y, true, ui.usingPointer(touches[1].id)
    else
        x, y, down, usingUi = mouseX, mouseY, mouse and input.mouseDown('left'), ui.usingPointer()
    end
    if down and not self.press and stage:contains({x, y}) and not usingUi then
        self.press = {x = x, y = y, lastX = x, lastY = y, turning = false, claimed = self.claim ~= nil and self.claim(x, y)}
    elseif down and self.press then
        local press = self.press
        if not press.turning and math.abs(x - press.x) + math.abs(y - press.y) > OrbitView.tapSlop then
            press.turning = true
        end
        if press.claimed then
            self.drag(x, y)
        elseif press.turning then
            motion.rotate = motion.rotate + m.vec2(x - press.lastX, y - press.lastY)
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

-- Two fingers pan the camera by the travel of their middle and pinch it by the change of their spread, each frame by the change since the last one. A press that two fingers interrupt ends as a turn, never as a tap.
function OrbitView:followPinch(touches, motion)
    if self.press then
        if self.press.claimed then
            self.drop(self.press.lastX, self.press.lastY)
        end
        self.press = nil
    end
    local first, second = touches[1], touches[2]
    local middle = m.vec2((first.x + second.x) / 2, (first.y + second.y) / 2)
    local spread = math.max(math.sqrt((first.x - second.x) ^ 2 + (first.y - second.y) ^ 2), 1)
    if self.pinch then
        motion.pan = motion.pan + (middle - self.pinch.middle)
        motion.zoom = motion.zoom + math.log(spread / self.pinch.spread) * 10
    end
    self.pinch = {middle = middle, spread = spread}
end

-- Draws the world of each pane through its camera, which paints the backdrop behind it, behind the canvases of the test, which take the stage camera of the harness on top of it.
function OrbitView:render(stage)
    for _, pane in ipairs(self.panes) do
        OrbitView.followLight(pane)
    end
    self:drawBackdrop(stage)
    if not stage then
        return
    end
    for _, pane in ipairs(self.panes) do
        graphics3d.render(pane.world, pane.eye)
    end
end

-- Dims the backdrop with the sun and the sky of a pane whose light the test changed, so a scene at night stands under a night sky. A camera that shows another background keeps it.
function OrbitView.followLight(pane)
    if not pane.ownRig or pane.eye.clear ~= 'image' then
        return
    end
    local sun = pane.sun.visible and pane.sun.intensity / OrbitView.sunIntensity or 0
    local sky = pane.sky.visible and pane.sky.intensity / OrbitView.skyIntensity or 0
    local share = m.clamp(sun + sky * 0.3, OrbitView.nightShare, 1)
    if share ~= pane.daylight then
        pane.daylight = share
        pane.eye.background = OrbitView.background(share)
    end
end

-- The background of a camera that keeps the share of the light of the backdrop.
function OrbitView.background(share)
    return {image = OrbitView.backdropTexture(), fit = 'stretch', intensity = share / OrbitView.exposure}
end

-- The color of the screen that the share of the light at a stop of the backdrop shows as, the first at the top and the last at the horizon, through the neutral curve of the stage, whose toe takes a little of every channel.
function OrbitView.backdropColor(stop, share)
    local light = m.color(OrbitView.backdropLight[stop][2]):linear() * (share or 1)
    local least = math.min(light.r, light.g, light.b)
    local toe = least < 0.08 and least - 6.25 * least * least or 0.04
    return m.colorSpace.encode(m.color(light.r - toe, light.g - toe, light.b - toe), 'srgb')
end

-- Paints the background of the screen and the caption of each pane of the play area `stage` in the top color of the backdrop, which the view under it starts with.
function OrbitView:drawBackdrop(stage)
    graphics2d.beginScreen({order = -1})
    local visible = viewport.visibleRect()
    graphics2d.drawRect(visible, ui.themeColor('background'))
    if not stage or self.caption == 0 then
        return
    end
    for _, pane in ipairs(self.panes) do
        local rect = pane.rect or stage
        graphics2d.drawRect(m.rect2d(rect.x, rect.y, rect.width, self.caption), OrbitView.backdropColor(1, pane.daylight))
    end
end

-- The texture of the light of the backdrop, painted once for the app and shared by every camera of the stage.
function OrbitView.backdropTexture()
    if not OrbitView.backdropImage then
        local sweep = graphics.newImage(4, 256)
        sweep:fillGradient({angle = math.pi / 2, stops = OrbitView.backdropLight})
        OrbitView.backdropImage = graphics.newTexture(sweep, {filter = 'linear'})
    end
    return OrbitView.backdropImage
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
