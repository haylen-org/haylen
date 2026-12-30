# 📖 `haylen.input`

The module `haylen.input` reads the keyboard, the mouse, touch screens, gestures, gamepads with their motion sensors and touchpads, and TV remotes, and turns them into named actions through the action map. Gameplay reads actions, such as `jump` or `move`, so every device and every on-screen control works without extra code. Menus and tools read the devices themselves when they need to. The [input guide](../input/input.md) explains the action map, how the game and the UI share the devices, and what each device and platform does.

```lua
local input = require('haylen.input')
```

## Functions

### Frame timing

The engine updates the devices and the action map once at the start of every frame. A state such as `input.keyPressed` or `input.pressed` stays `true` for that whole frame, in every scene callback, and is `false` again on the next frame. Read these frame states in `update`. In `fixedUpdate`, read actions with [`input.stepPressed`](#inputsteppressedaction), [`input.stepReleased`](#inputstepreleasedaction) and [`input.stepDown`](#inputstepdownaction), which give each press to exactly one fixed step. Positions are in design coordinates, the space that `design` of `haylen.json` sets. The [input guide](../input/input.md#frame-timing) explains why.

### Listening

#### input.on(type, fn, options)

Calls `fn(event)` for every input of the player of the kind `type`, such as `'keyDown'` or `'touchBegan'`, and returns a [`Connection`](signal.md#connection) of `haylen.signal`. Its method `disconnect()` stops the listener. The listeners hear each input in the order it arrived, at the start of the frame after it arrived, before the scenes update. The table `options` is optional and takes one key.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner of the listener, whose end ends it, as [owners](events.md#owners) describe. |

The owner also decides when the listener hears input. A [scene](scene.md#input) hears it only while it is the top scene and takes input. Any other owner, such as an autoload, hears it while its `processMode` field runs in the current pause state, and a listener without an owner hears it while the game is not paused. No listener hears input while an error stopped the app. A kind that is no input raises `The input "<type>" is unknown. Listen to one of "keyDown", ...`, with every kind that the [events](#events) list.

```lua
local input = require('haylen.input')

local hud = {processMode = 'always'}
input.on('mouseDown', function(event)
    print('Clicked at ' .. event.x .. ', ' .. event.y .. ' with the ' .. event.button .. ' button.')
end, {owner = hud})
```

#### input.addFilter(fn, options)

Calls `fn(event)` for every input of the player as it arrives, before the state of the devices, the listeners of [`input.on`](#inputontype-fn-options), the UI and the action map read it, and returns a [`Connection`](signal.md#connection) of `haylen.signal`. The function returns `true` to take the input, which then reaches nothing else. The filters hear each input in the order they were added, and the first that takes it keeps it. A filter hears the kinds `keyDown`, `keyUp`, `character`, `mouseDown`, `mouseUp`, `mouseMove`, `mouseScroll`, `mouseEnter`, `mouseLeave`, the four kinds of touches and `rotary`, with the fields of the [events](#events), and a touch event holds one finger in `touches`. A filter that takes a key, a mouse button or a finger as it goes down keeps that press: its repeats, the moves of the mouse while the button is held and its release reach that filter alone, also once it was removed. The table `options` is optional and takes the key `owner`, which decides when the filter hears input the same way as for `input.on`. An error of the filter lets the input pass and shows the error screen. The [input guide](../input/input.md#the-order-of-the-input) explains the order of the input.

```lua
local input = require('haylen.input')

local overlay = {processMode = 'always', visible = false}
input.addFilter(function(event)
    if event.key ~= 'f1' then
        return false
    end

    if event.type == 'keyDown' and not event['repeat'] then
        overlay.visible = not overlay.visible
    end

    return true
end, {owner = overlay})
```

#### input.emit(inputs)

Posts a list of inputs of the player, which the engine handles in order at the start of the next frame as if the platform reported them. The filters, the state of the devices, the UI, the gestures, the listeners of [`input.on`](#inputontype-fn-options) and the action map all read them, so a tutorial that plays by itself, an automated playtest or a remote control drives the app through its normal paths. Each input is a table with the fields that the [events](#events) list for its `type`, which is one of `keyDown`, `keyUp`, `character`, `mouseDown`, `mouseUp`, `mouseMove`, `mouseScroll`, `mouseEnter`, `mouseLeave`, `touchBegan`, `touchMoved`, `touchEnded`, `touchCancelled` and `rotary`. Positions are in design coordinates.

- A key input names its `key`, a character input its `character` and a touch input its `touches`, a list of 1 to 10 fingers with `id`, `x`, `y` and `changed`, which is `true` when it is left out.
- A mouse input without `x` and `y` happens where the mouse is, and a `mouseMove` without `deltaX` and `deltaY` moves from there.
- An input without `modifiers` holds the modifier keys that the real keyboard holds and that the keys before it in the list press or release.
- A character that the app emits types into the text field of the UI that has the focus, also while the native text field of the platform edits it, which then receives the new text.

The whole list is read before any input is posted, so a list with a mistake posts nothing.

```lua
local input = require('haylen.input')

-- Selects every item of a list as a person does, with Control and A, and then taps the middle of the screen.
input.emit({
    {type = 'keyDown', key = 'leftControl'},
    {type = 'keyDown', key = 'a'},
    {type = 'keyUp', key = 'a'},
    {type = 'keyUp', key = 'leftControl'},
    {type = 'touchBegan', touches = {{id = 1, x = 960, y = 540}}},
    {type = 'touchEnded', touches = {{id = 1, x = 960, y = 540}}},
})
```

### Keyboard

Keys have the names that [Key names](#key-names) lists, such as `'space'`, `'leftShift'` or `'f3'`. An unknown name raises a bad argument error with `unknown value '<name>'`.

#### input.keyDown(key)

Returns `true` while the key is held.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.running = input.keyDown('leftShift')
    end,
})
```

#### input.keyPressed(key)

Returns `true` in the frame the key went down. The repeats of a held key are not new presses.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.keyPressed('escape') then
            scene.pop()
        end
    end,
})
```

#### input.keyReleased(key)

Returns `true` in the frame the key went up. The keys held when the window loses the focus or the app is suspended are released in that frame.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.keyReleased('space') then
            print('The charge was released.')
        end
    end,
})
```

#### input.anyKeyPressed()

Returns `true` when any key went down in this frame. It suits title screens.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.anyKeyPressed() or input.mousePressed() then
            print('Start the game.')
        end
    end,
})
```

#### input.modifiers()

Returns a table with the booleans `shift`, `control`, `alt` and `super`, taken from the latest key event. They all read `false` again from the frame the window loses the focus or the app is suspended.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.modifiers().control and input.keyPressed('s') then
            print('Save.')
        end
    end,
})
```

#### input.text()

Returns the text typed in this frame as a UTF-8 string, or an empty string. It follows the keyboard layout and the input methods of the platform, so read it for text instead of key names. The text fields of [`haylen.ui`](ui.md) already handle typing. Text arrives only while the system takes text: while a text field edits, a field of `input.editText` edits, or the plain keyboard of [`window.setKeyboardVisible(true)`](window.md#windowsetkeyboardvisiblevisible) is open, as the [input guide](../input/input.md#keyboard) explains.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local window = require('haylen.window')

local name = ''

scene.push({
    enter = function(self)
        window.setKeyboardVisible(true)
    end,
    update = function(self, dt)
        name = name .. input.text()
        if input.keyPressed('backspace') then
            name = name:sub(1, -2)
        end
    end,
})
```

#### input.keyCaptured(key)

Returns `true` while the current press of a key belongs to the UI of [`haylen.ui`](ui.md). Examples are the Escape that closes a combo list and a key typed into a text field. The press stays with the UI until the key is released. Meanwhile the `key:` bindings of the [action map](#action-map) read it as up, while the keyboard functions above keep reporting the key. The [input guide](../input/input.md#what-the-ui-captures) lists which presses the UI takes.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.keyPressed('escape') and not input.keyCaptured('escape') then
            print('Escape reached the game.')
        end
    end,
})
```

### Mouse

Mouse buttons are `'left'`, `'right'`, `'middle'` and, at the side of many mice, `'back'` and `'forward'`. The argument `button` is `'left'` when it is left out.

#### input.mouseDown(button)

Returns `true` while the mouse button is held.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.painting = input.mouseDown()
    end,
})
```

#### input.mousePressed(button)

Returns `true` in the frame the mouse button went down.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.mousePressed('right') then
            print('Open the context menu.')
        end
    end,
})
```

#### input.mouseReleased(button)

Returns `true` in the frame the mouse button went up.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.mouseReleased('middle') then
            print('Stop panning.')
        end
    end,
})
```

#### input.mousePosition()

Returns the position of the mouse in design coordinates, as two numbers. Turn it into a place in the world with `camera:screenToWorld` of [`haylen.graphics2d`](graphics2d.md), which takes design coordinates and counts the viewport of the camera.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        local x, y = input.mousePosition()
        self.worldX, self.worldY = self.camera:screenToWorld(x, y)
    end,
})
```

#### input.mouseFramebufferPosition()

Returns the position of the mouse in pixels of the framebuffer, as two numbers, before any conversion to design coordinates. Use it for code that draws or reads the pixels of the window itself.

```lua
local input = require('haylen.input')

local x, y = input.mouseFramebufferPosition()
print('Pixel ' .. x .. ', ' .. y .. '.')
```

#### input.mouseDelta(options)

Returns how far the mouse moved in this frame, in design units, as two numbers. It keeps reporting movement while the mode `locked` of [`window.setMouseModeAsync`](window.md#windowsetmousemodeasyncmode-options) locks the mouse. A pointer that comes into the window, or a finger that lands while it drives the mouse, arrives without moving, so the mouse never jumps from where it left.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `raw` | boolean | `false` | Returns the raw movement of a locked mouse instead, in the counts of the device without the acceleration of the system, while the mode `locked` holds the mouse with the option `raw`, which [`window.mouseRaw`](window.md#windowmouseraw) tells. It returns `0, 0` in every other mode. |

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        if input.mouseDown('middle') then
            local dx, dy = input.mouseDelta()
            self.camera.x = self.camera.x - dx
            self.camera.y = self.camera.y - dy
        end
    end,
})
```

#### input.mouseScroll(display)

Returns the scroll of this frame as two numbers, horizontal and vertical, in steps of a wheel. Positive values scroll to the left and up. A step of a mouse wheel counts as `1`, and a trackpad counts every 40 points of the screen it moves as one step. Chromium and Safari report most mouse wheels to a page in points, about 100 for a step, so there a step counts as about `2.5`. The speed of [`input.setScrollSpeed`](#inputsetscrollspeedspeed) multiplies both numbers.

Without `display` it is the scroll of the window. With the id of a display that a plugin provides, it is the scroll of that display, such as a pan of the map of the car display of CarPlay, in the same steps, which never adds to the scroll of the window.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        local _, scroll = input.mouseScroll()
        self.camera:zoomAt(1 + scroll * 0.1, input.mousePosition())
        -- A pan of the car display moves its map, which the window never hears.
        local panX, panY = input.mouseScroll('rides-car.carplay')
        self.panX, self.panY = (self.panX or 0) + panX * 40, (self.panY or 0) + panY * 40
    end,
})
```

#### input.mouseInside()

Returns `true` while the mouse is inside the window. A finger that drives the mouse with `input.setTouchAsMouse` takes the mouse out of the window when it lifts, since a touch screen has no hover.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.showCursor = input.mouseInside()
    end,
})
```

#### input.mouseReported()

Returns whether the mouse reported its place since the window last changed. A window that changes, such as one that goes to full screen, moves under a mouse that keeps still, so until the next move `input.mousePosition()` returns where the mouse would be if it had kept its place in the window. A drag that waits for the report and starts again from it never jumps, as the [input guide](../input/input.md#drags-while-the-window-changes) shows. The first move after the change adds nothing to `input.mouseDelta()` where the platform gives the move no distance of its own, since nobody knows how far it went.

```lua
local input = require('haylen.input')

if input.mouseDown('left') and input.mouseReported() then
    print('The mouse holds the point', input.mousePosition())
end
```

#### input.pointerCaptured()

Returns `true` while the UI of [`haylen.ui`](ui.md) owns the pointer, which is what `ui.usingPointer()` reported at the end of the frame before. A mouse button pressed meanwhile stays with the UI until it is released, and the `mouse:` bindings of the [action map](#action-map) read it as released. So a click on a menu button never swings a sword bound to `mouse:left`. A button pressed in the game stays with the game while the pointer passes over the UI.

The UI learns what the pointer is over while it draws. So a press with no hover before it goes to the game, unless the UI owned the pointer in the frame before. The tap of a finger that drives the mouse is such a press. The mouse functions above keep reporting every button, and the virtual buttons of touch controls keep driving their actions.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.mousePressed() and not input.pointerCaptured() then
            print('The player clicked the world.')
        end
    end,
})
```

#### input.scrollCaptured()

Returns `true` while something that scrolls owns the wheel, such as a GUI under the mouse or a panel of a 3D world, as it was at the end of the frame before. The camera controls of [`haylen.graphics3d`](graphics3d.md) read it before they zoom. It differs from `input.pointerCaptured` over a node of the 3D world that the person may drag: the press belongs to the node, and the wheel stays free for the camera.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    distance = 8,
    update = function(self, dt)
        local _, scroll = input.mouseScroll()
        if not input.scrollCaptured() then
            self.distance = self.distance - scroll
        end
    end,
})
```

#### input.setScrollSpeed(speed)

Multiplies every scroll of the wheels and the trackpads by `speed` before the UI, `input.mouseScroll` and the `mouseScroll` events see it. It is `1` by default, and it suits a setting of the player for how fast the wheel scrolls. The key `input.scrollSpeed` of `haylen.json` sets it at start. A value that is not positive raises `The scroll speed must be a positive number.` and keeps the current speed.

```lua
local input = require('haylen.input')

input.setScrollSpeed(0.5)
```

#### input.scrollSpeed()

Returns the speed of every scroll that acts now, as `input.setScrollSpeed` or [`input.addSettings`](#inputaddsettingssettings-options) set it.

```lua
local input = require('haylen.input')

print(input.scrollSpeed()) -- 1
```

#### input.rotary()

Returns how far the rotary input turned in this frame, in steps of the device, positive clockwise. The crown and the bezel of a watch are rotary inputs, and a device without one reads `0`. The speed of [`input.setScrollSpeed`](#inputsetscrollspeedspeed) does not apply to it. The [input guide](../input/input.md#rotary-input) explains how the UI and the action map read it.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.zoom = 1
    end,
    update = function(self, dt)
        -- Each step of the crown zooms the map by a tenth.
        self.zoom = math.max(0.5, self.zoom + input.rotary() * 0.1)
    end,
})
```

### Touch

#### input.touches()

Returns a list of the fingers of the app on the screen, with the fingers that lifted in this frame. A finger that lands on a [touch control](ui.md#touch-controls) belongs to the touch controls until it lifts, wherever it slides, so this list, the gestures and the mouse of `input.setTouchAsMouse` never show it, and [`input.controlTouches`](#inputcontroltouches) lists it instead. Each finger is a table with these fields.

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | integer | A number that stays the same while the finger is down. |
| `x`, `y` | number | The position now, in design coordinates. |
| `startX`, `startY` | number | Where the finger landed. |
| `deltaX`, `deltaY` | number | The movement since the frame before, adding up every move of the frame. |
| `phase` | string | One of `'began'`, `'moved'`, `'stationary'`, `'ended'` or `'cancelled'`. |
| `duration` | number | The seconds since the system felt the finger land, also between two frames. A finger that lifted gives the seconds that it was down, as the system measured them. |
| `travel` | number | The farthest that the finger was from where it landed, also between two frames, so a finger that went away and came back is no tap. |
| `reported` | boolean | Whether the finger reported its place since the window last changed, such as with a phone that turns. Until it moves again, `x` and `y` tell where the finger would be if it had kept its place in the window, and its first report after the change leaves `deltaX` and `deltaY` at `0`. Each finger answers for itself. |
| `began` | boolean | Whether the finger landed since the frame before. It is `true` too for a finger that landed and lifted between two frames, whose phase is `'ended'`. |

- A finger that lands and moves in the same frame keeps the phase `'began'` for that frame.
- Fingers in the phase `'ended'` or `'cancelled'` leave the list on the next frame.
- A platform may give a new finger the `id` of a finger that lifted in the same frame. Then the list holds both for that frame, the lifted finger first.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        for _, touch in ipairs(input.touches()) do
            if touch.phase == 'began' then
                print('Finger ' .. touch.id .. ' landed at ' .. touch.x .. ', ' .. touch.y .. '.')
            elseif touch.phase == 'ended' then
                print('Finger ' .. touch.id .. ' lifted after ' .. touch.duration .. ' seconds.')
            end
        end
    end,
})
```

#### input.controlTouches()

Returns a list of the fingers that landed on a [touch control](ui.md#touch-controls), such as a `touchStick`, with the fields of `input.touches`. They belong to the touch controls until they lift, so a camera that the fingers of the app turn never moves with the thumb on a virtual stick, while a second finger elsewhere still turns it, as [`ui.usingPointer(id)`](ui.md#uiusingpointerid) answers for each finger.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.thumbsOnControls = #input.controlTouches()
        self.fingersOnWorld = #input.touches()
    end,
})
```

#### input.findTouch(id)

Returns the finger of the app with the number `id`, as a table with the fields of `input.touches`, or `nil` when no such finger is on the screen. It suits code that follows one finger from the frame it landed. When a new finger takes the number of a finger that lifted in the same frame, it returns the lifted finger for that frame.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if self.finger == nil then
            local first = input.touches()[1]
            self.finger = first and first.id
        end
        local touch = self.finger and input.findTouch(self.finger)
        if touch == nil then
            self.finger = nil
        else
            self.dragX, self.dragY = touch.x - touch.startX, touch.y - touch.startY
        end
    end,
})
```

### Gestures

The engine recognizes taps, double taps, long presses, swipes and pinches from the touches of every frame. While no finger is down, the left mouse button acts as a finger too, so gestures also work on desktops. The app and plugins add recognizers of their own, whose gestures join the same list.

#### input.gestures()

Returns a list of the gestures recognized in this frame. Each gesture is a table with these fields.

| Field | Type | Meaning |
| --- | --- | --- |
| `type` | string | One of `'tap'`, `'doubleTap'`, `'longPress'`, `'swipe'` or `'pinch'`, or a type that a recognizer of the app or of a plugin names. The gestures of the engine come first. |
| `x`, `y` | number | Where the gesture happened, in design coordinates. A pinch reports the center between its two fingers. |
| `deltaX`, `deltaY` | number | For a swipe, the movement from where the finger landed to where it lifted. For a pinch, the movement of its center since exactly two fingers touched the screen, which pans a map with two fingers. Other gestures report `0`. |
| `scale` | number | For a pinch, the spread of the fingers divided by their spread when exactly two fingers touched the screen, which is always above 0. A third finger that comes or goes starts it again. Other gestures report `1`. |
| `rotation` | number | For a pinch, how far it turned since exactly two fingers touched the screen, in radians from -π to π. It is positive in the direction that turns the x axis toward the y axis. Other gestures report `0`. |

- A tap fires when a finger lifts quickly without moving far.
- The second tap of a double tap reports both a `'tap'` and a `'doubleTap'` in the same frame.
- A long press fires once while the finger is still down, and that finger ends without a tap.
- A swipe fires when a finger lifts after it moved far enough, quickly enough.
- A pinch fires in every frame where one of exactly two fingers moves. Fingers of a pinch never end as taps or swipes. Fingers less than 8 design units apart, such as those of a simulator that meet in one point, have no spread and no direction: a pinch begins once they part, and one whose fingers meet keeps its last `scale` and `rotation` while its center moves on.
- A finger that the system cancels ends without a gesture. So does every finger or mouse press still down when the window loses the focus or the app is suspended.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
        self.baseZoom, self.baseRotation = 1, 0
    end,
    update = function(self, dt)
        for _, gesture in ipairs(input.gestures()) do
            if gesture.type == 'doubleTap' then
                self.camera.zoom = {1, 1}
            elseif gesture.type == 'swipe' and math.abs(gesture.deltaX) > math.abs(gesture.deltaY) then
                print(gesture.deltaX > 0 and 'Next page.' or 'Previous page.')
            elseif gesture.type == 'longPress' then
                print('Open the menu at ' .. gesture.x .. ', ' .. gesture.y .. '.')
            elseif gesture.type == 'pinch' then
                self.camera.zoom = {self.baseZoom * gesture.scale, self.baseZoom * gesture.scale}
                self.camera.rotation = self.baseRotation + gesture.rotation
            end
        end
        if #input.touches() < 2 then
            self.baseZoom, self.baseRotation = self.camera.zoom.x, self.camera.rotation
        end
    end,
})
```

#### input.addRecognizer(types, fn, options)

Adds a recognizer of gestures of the app and returns a [`Connection`](signal.md#connection) of `haylen.signal` that removes it. The list `types` names the types of the gestures that it emits, each a word in camel case that no other recognizer names, such as `'shake'`. The function `fn(dt)` runs once in every frame, after the recognizer of the engine and in the order the recognizers were added, and emits gestures with `input.emitGesture`. The option `owner` ends the recognizer with its owner, and the recognizer runs only while its owner takes input, as `input.on` does. A recognizer added inside `fn` runs from the next frame on. These errors can happen:

- A type that is not a word in camel case raises `The type of a gesture must be a word in camel case, such as "circle", not "<type>".`.
- A type that another recognizer names, such as `'tap'`, raises `The gesture type "<type>" belongs to another recognizer already.`.
- An empty list raises `A recognizer names at least one type of gesture that it emits.`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        input.addRecognizer({'twoFingerTap'}, function(dt)
            local touches = input.touches()
            if #touches == 2 and touches[1].phase == 'ended' and touches[1].duration < 0.2 then
                input.emitGesture({type = 'twoFingerTap', x = touches[1].x, y = touches[1].y})
            end
        end, {owner = self})
    end,
    update = function(self, dt)
        for _, gesture in ipairs(input.gestures()) do
            if gesture.type == 'twoFingerTap' then
                print('Undo.')
            end
        end
    end,
})
```

#### input.emitGesture(gesture)

Adds a gesture to the gestures of the frame. The table `gesture` has the fields of [`input.gestures`](#inputgestures): a `type` that a recognizer names, and an optional `x`, `y`, `deltaX`, `deltaY`, `scale` and `rotation`, which default to `0`, `0`, `0`, `0`, `1` and `0`. A gesture emitted while the recognizers run joins the gestures of this frame, and one emitted at another time joins those of the next frame. A type that no recognizer names raises `No recognizer emits gestures of the type "<type>". Add a recognizer that names it first.`, and an unknown key raises `Unknown option "<key>".`.

```lua
local input = require('haylen.input')

input.addRecognizer({'shake'}, function(dt)
    if input.gamepadPressed('north') then
        input.emitGesture({type = 'shake', x = 0, y = 0})
    end
end)
```

#### input.setGestureSettings(settings)

Changes the limits of the gesture recognition of the plugin `haylen.input.gestures`. Only the keys that `settings` holds change. Distances are in design units and times in seconds. An unknown key raises `Unknown option "<key>".`, and a distance or a time that is negative or not finite raises `The gesture setting "<key>" must be a finite number from 0.`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `tapMaxDuration` | number | `0.3` | The longest press that still counts as a tap. |
| `tapMaxMovement` | number | `24` | The farthest a finger can move from where it landed and still tap or long press. A finger that went farther never taps or long presses, even when it comes back. |
| `doubleTapInterval` | number or `nil` | `nil` | The longest time between the two taps of a finger that make a double tap, or `nil` for the time of the system. |
| `doubleTapDistance` | number | `48` | The farthest apart the two taps of a finger that make a double tap can be. |
| `doubleClickInterval` | number or `nil` | `nil` | The longest time between the two clicks of the mouse that make a double tap, or `nil` for the time of the system. |
| `doubleClickDistance` | number | `6` | The farthest apart the two clicks of the mouse that make a double tap can be. |
| `longPressDuration` | number or `nil` | `nil` | The time a finger must stay down for a long press, or `nil` for the time of the system. |
| `swipeMinDistance` | number | `90` | The shortest movement that counts as a swipe. |
| `swipeMaxDuration` | number | `0.5` | The longest time a swipe can take. |
| `mouse` | boolean | `true` | Lets the left mouse button act as a finger while no finger is down. |

The person sets the times of the system for their hands, so an app names its own only for a game that needs them. The function [`accessibility.settings()`](accessibility.md#accessibilitysettings) reads them. A time that `input.setGestureSettings` named stays. An app that wants its own for a while, such as in one scene, uses [`input.addSettings`](#inputaddsettingssettings-options), whose end gives the time back to the system.

The UI and the pointers of 3D count double and triple presses by the same double tap and double click settings, and the UI measures the distances in its own units.

An app that removes the plugin `haylen.input.gestures` in the `engine` section of `haylen.json`, such as one whose plugin recognizes taps and swipes in its place, has no such settings, so this function and `input.gestureSettings` raise `The settings of the gestures belong to the plugin "haylen.input.gestures", which the app removes. Keep that plugin in the "engine" section of "haylen.json".`.

```lua
local input = require('haylen.input')

input.setGestureSettings({longPressDuration = 0.8, swipeMinDistance = 60, mouse = false})
```

#### input.gestureSettings()

Returns every limit of gesture recognition that acts now, those of [`input.addSettings`](#inputaddsettingssettings-options) included, as a table with the keys that `input.setGestureSettings` takes. A time that the settings leave to the system is the one of the system here. A settings screen can show and change them.

```lua
local input = require('haylen.input')

local settings = input.gestureSettings()
input.setGestureSettings({longPressDuration = settings.longPressDuration * 1.5})
```

### Gamepads

The engine tracks up to eight gamepads. The argument `index` picks one from `1` to `8`, and it is `1` when it is left out. An index outside that range raises a bad argument error with `gamepad index out of range`. Buttons and axes have the names that [Gamepad names](#gamepad-names) lists.

#### input.gamepadConnected(index)

Returns `true` when a gamepad is connected at the index. The events `gamepadConnected` and `gamepadDisconnected` of [`haylen.events`](events.md#engine-events) announce each change with the index and the name.

```lua
local input = require('haylen.input')

for index = 1, 4 do
    if input.gamepadConnected(index) then
        print('Player ' .. index .. ' is ready.')
    end
end
```

#### input.gamepadName(index)

Returns the name that the platform reports for the gamepad, or an empty string when none is connected.

```lua
local input = require('haylen.input')

print(input.gamepadName(1))
```

#### input.gamepadLabels(index)

Returns how the gamepad labels its face buttons, so prompts show what the player sees on them.

| Labels | Meaning |
| --- | --- |
| `'letters'` | A at the bottom and B on the right. |
| `'swappedLetters'` | B at the bottom and A on the right. |
| `'shapes'` | Shapes instead of letters. |
| `'unknown'` | The labels are not known, or no gamepad is connected. |

Bindings keep naming the buttons by their place, so `button:south` is the bottom button whatever its label says. Apple platforms read the symbol of the bottom button. Windows reads only gamepads with letters. Android, Linux and browsers tell the labels from the maker of the gamepad, which leaves gamepads of other makers `'unknown'`. A mapping of [`input.addGamepadMapping`](#inputaddgamepadmappingmapping) tells the labels of the gamepads that these rules miss or get wrong.

#### input.gamepadIds(index)

Returns the USB ids of the gamepad as a table with `vendor`, the id of its maker, and `product`, the id of the gamepad or `0` where the system reports only the maker. They are the keys that [`input.addGamepadMapping`](#inputaddgamepadmappingmapping) takes. It returns `nil` when no gamepad is connected and for one whose system reports no ids, such as a gamepad that Apple platforms read through the GameController framework and a [virtual gamepad](#virtualgamepad).

```lua
local input = require('haylen.input')

-- The player says that the button at the bottom of the gamepad in hand shows a B.
local ids = input.gamepadIds(1)
if ids then
    input.addGamepadMapping({vendor = ids.vendor, product = ids.product, labels = 'swappedLetters'})
end
```

#### input.addGamepadMapping(mapping)

Tells how the gamepads of a maker, or of one product of it, label their face buttons, and returns a [`Connection`](signal.md#connection) of `haylen.signal` that removes the mapping. The key `vendor` is the USB vendor id of the maker, from `1` to `0xFFFF`, the key `product` is the USB product id of the gamepad, up to `0xFFFF`, or `0` and missing for every gamepad of the maker, and the key `labels` is one of the values of `input.gamepadLabels`. The key `owner` ends the mapping with its owner. A gamepad that a mapping names takes its labels from the mapping added last that names it, before the labels that its system reports, from its next frame on. Gamepads whose system reports no USB ids, such as those that Apple platforms read through the GameController framework, keep their own labels, and [`input.gamepadIds`](#inputgamepadidsindex) tells the ids of a connected one. An unknown key raises `Unknown option "<key>".`, and an id outside its range raises `A gamepad mapping needs the USB vendor id of the maker from 1 to 0xFFFF, not <vendor>.` or `A gamepad mapping needs a USB product id of at most 0xFFFF, or 0 for every gamepad of the maker, not <product>.`. Plugins add their mappings through `haylen.input.GamepadMappings` of the contract.

```lua
local input = require('haylen.input')

input.addGamepadMapping({vendor = 0x2DC8, labels = 'swappedLetters'})
input.addGamepadMapping({vendor = 0x2DC8, product = 0x3106, labels = 'letters'})
```

```lua
local input = require('haylen.input')

local prompts = {letters = 'A', swappedLetters = 'B', shapes = 'Cross', unknown = 'South'}
print('Press ' .. prompts[input.gamepadLabels(1)] .. ' to jump.')
```

#### input.rumble(index, options)

Runs the motors of a gamepad. The table `options` holds these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `low` | number | `0` | The strength of the low frequency motor, from `0` to `1`. |
| `high` | number | `0` | The strength of the high frequency motor, from `0` to `1`. |
| `duration` | number | `0.2` | How long the rumble lasts in seconds, above `0`. |

Both motors at `0` stop the gamepad. A new rumble replaces the one that runs. The engine stops every gamepad when the app loses the focus, leaves the foreground or stops. A [virtual gamepad](#inputaddgamepadoptions) hands its rumbles to its `onRumble`. A strength out of range raises `The motors of a rumble run from 0 to 1.`, a `duration` that is not positive raises `A rumble lasts a positive number of seconds.`, and an unknown key raises `Unknown option "<key>".`.

| Platform | How it rumbles |
| --- | --- |
| iOS, iPadOS, tvOS and Mac Catalyst | The haptics engine of the controller plays one continuous event. Its intensity follows the stronger motor, and its sharpness follows the share of the high frequency motor. |
| macOS | Both motors of the controller through the gamepad API of SDL, where the controller and its driver rumble. |
| Android | The vibrators of the controller, one motor on each when it has two, and the stronger motor on one. It needs the permission `VIBRATE`, which the Android backend declares in every app unless `removedPermissions` names it. |
| Windows | Both motors of the controller through the gamepad API of SDL, for XInput, Windows.Gaming.Input and HID controllers that rumble. |
| Linux | Both motors through the gamepad API of SDL, with the force feedback of the event device of the controller or its HID driver, when the user may write to the device. The rules of most distributions allow it for the user at the computer. |
| Web | The dual rumble of the Gamepad API through the gamepad API of SDL, in browsers that offer it. |

```lua
local input = require('haylen.input')

input.rumble(1, {low = 0.8, high = 0.3, duration = 0.25})
```

#### input.gamepadDown(button, index)

Returns `true` while the button is held.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.aiming = input.gamepadDown('rightShoulder')
    end,
})
```

#### input.gamepadPressed(button, index)

Returns `true` in the frame the button went down, also for a tap that began and ended between two frames.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.gamepadPressed('start', 2) then
            print('Player 2 paused the game.')
        end
    end,
})
```

#### input.gamepadReleased(button, index)

Returns `true` in the frame the button went up, also when it is down again already.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.gamepadReleased('west') then
            print('Throw.')
        end
    end,
})
```

#### input.gamepadButtonCaptured(button, index)

Returns `true` while the current press of a gamepad button belongs to the UI, such as the east button that closes a popup. Meanwhile the `button:` bindings read it as up.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.gamepadPressed('east') and not input.gamepadButtonCaptured('east') then
            print('The east button reached the game.')
        end
    end,
})
```

#### input.gamepadAxis(axis, index)

Returns the value of one axis, with the dead zone removed and the rest stretched to the full range. Sticks go from `-1` to `1`, with positive y pointing down. Triggers go from `0` to `1`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.throttle = input.gamepadAxis('rightTrigger') - input.gamepadAxis('leftTrigger')
    end,
})
```

#### input.gamepadStick(side, index)

Returns the position of the `'left'` or `'right'` stick as two numbers. The dead zone applies to the distance from the center, which keeps diagonals smooth, and the length never passes `1`. Another side raises a bad argument error with `unknown value '<side>'`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    x = 0,
    y = 0,
    update = function(self, dt)
        local sx, sy = input.gamepadStick('left')
        self.x = self.x + sx * 200 * dt
        self.y = self.y + sy * 200 * dt
    end,
})
```

#### input.gamepadAxisCaptured(axis, index)

Returns `true` while the current lean of an axis past the press threshold belongs to the UI. An example is the left stick that moves the focus between the controls of a menu. Meanwhile the `axis:` and `stick:` bindings of that axis read it as `0`. The argument `axis` is one of `'leftX'`, `'leftY'`, `'rightX'`, `'rightY'`, `'leftTrigger'` or `'rightTrigger'`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if math.abs(input.gamepadAxis('leftX')) > 0.5 and not input.gamepadAxisCaptured('leftX') then
            print('The stick steers the game.')
        end
    end,
})
```

#### input.setGamepadDeadZone(deadzone)

Sets the dead zone of every axis and stick, from `0` to below `1`. It is `0.2` by default. Movement inside the dead zone reads as `0` and does not make the gamepad the last device used. Another value raises `The gamepad dead zone must be at least 0 and below 1.` and keeps the current dead zone.

```lua
local input = require('haylen.input')

input.setGamepadDeadZone(0.12)
```

#### input.gamepadDeadZone()

Returns the dead zone of every axis and stick that acts now, as `input.setGamepadDeadZone` or [`input.addSettings`](#inputaddsettingssettings-options) set it.

```lua
local input = require('haylen.input')

input.setGamepadDeadZone(input.gamepadDeadZone() + 0.05)
```

#### input.findGamepadPress(button)

Returns the lowest index of a gamepad that pressed `button` in this frame, or `nil` when none did. When `button` is `nil`, any button counts. A screen where players join gives the player who pressed a button an [`ActionMap`](#actionmap) that reads that gamepad.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local players = {}

scene.push({
    update = function(self, dt)
        local pad = input.findGamepadPress('start')
        if pad and not players[pad] then
            players[pad] = input.newActionMap({keyboard = false, mouse = false, virtual = false, gamepad = pad, actions = 'input.json'})
        end
    end,
})
```

#### input.addGamepad(options)

Adds a virtual gamepad and returns a [`VirtualGamepad`](#virtualgamepad). From the next frame on, the app reads it as any other gamepad, with every function of this section, the action map, the users and the focus of the UI. It takes the first free index, so it never moves a gamepad of the platform that is connected. The app writes its whole state once in every frame that it changes, such as from the messages of a phone that serves as a remote control or from the moves of a tutorial. The table `options` is optional and takes these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | `'Virtual Gamepad'` | The name that [`input.gamepadName`](#inputgamepadnameindex) returns. |
| `labels` | string | `'unknown'` | How its face buttons are labeled, one of the names of [`input.gamepadLabels`](#inputgamepadlabelsindex). |
| `onRumble` | function | none | Hears `onRumble(rumble)` for every rumble that the app sends the gamepad, with the table `{low, high, duration}`, whose values are all `0` when the engine stops it. Without it, the gamepad does not rumble. |
| `owner` | table or userdata | the default owner | The owner whose end removes the gamepad, as [owners](events.md#owners) describe. |

```lua
local input = require('haylen.input')

local Remote = {gamepad = input.addGamepad({name = 'Phone Remote'})}

-- The network code of the app hands it each message of the phone, with the buttons it holds and the lean of its stick.
function Remote.receive(message)
    Remote.gamepad:write({buttons = {south = message.jump}, axes = {leftX = message.x, leftY = message.y}})
end

return Remote
```

### Gamepad motion

Some gamepads carry motion sensors: the accelerometer, the gyroscope and, on Apple platforms, the attitude that the system fuses from them, such as the Siri Remote of the Apple TV and the DualSense, DualShock 4 and Switch Pro controllers. Some also carry touchpads. The sensors spend battery, so they stay off until the app starts them with [`input.startGamepadMotion`](#inputstartgamepadmotionoptions). Gamepads need no permission, so the sensors run at once. The motion sensors of the device itself, of phones and tablets, belong to the `motion-sensors` plugin. The [input guide](../input/input.md#gamepad-motion) explains the tilt and what each platform reads.

Every reading follows the face of a gamepad that lies flat in the hands: x points to the right, y away from the person and z out of the face. The readings are `0` while the sensor does not run.

| Sensor | Reading | Unit |
| --- | --- | --- |
| `'accelerometer'` | The acceleration with gravity, the push that holds the gamepad up, so a gamepad that lies still on a table reads about `9.81` on z. | Meters per second squared. |
| `'gyroscope'` | The rotation rate around each axis, counterclockwise as seen from the end of the axis. | Radians per second. |
| `'attitude'` | The unit quaternion `x, y, z, w` that turns the axes of the gamepad into a frame whose z points up. | None. |

| Platform | Gamepads |
| --- | --- |
| iOS, iPadOS and visionOS | The motion of controllers through GameController. |
| tvOS | The motion of the Siri Remote and of controllers through GameController. |
| Mac Catalyst and macOS | The motion of controllers through GameController on Mac Catalyst and through SDL on macOS. |
| Windows and Linux | The motion of controllers through SDL, such as DualSense, DualShock 4 and Switch Pro controllers. |
| Android | None. Android hands apps the motion of a controller only through the sensor manager of its input device, which the engine does not read. |
| Web | None, since the Gamepad API of browsers reports no motion. |

#### input.startGamepadMotion(options)

Starts the motion sensors of every gamepad that has them, also of those that connect later, and returns a [`GamepadMotionRequest`](#gamepadmotionrequest) that runs at once. The sensors run while a request wants them and the app is in the foreground. They stop in the background and start again when the app comes back, and they stop when the last request ends. The table `options` is optional and holds these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sensors` | list | `{'accelerometer'}` | The names of the sensors to run, from `'accelerometer'`, `'gyroscope'` and `'attitude'`. |
| `owner` | table or userdata | the default owner | The owner whose end stops the request, as [`haylen.scene`](scene.md) describes for everything a scene creates. |

An empty `sensors` list raises `The motion of gamepads needs at least one sensor, such as "accelerometer".`. A gamepad that lacks a sensor of the list reads `0` for it, and [`input.gamepadSensors`](#inputgamepadsensorsindex) lists what each gamepad has.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        input.startGamepadMotion({sensors = {'accelerometer', 'gyroscope'}, owner = self})
    end,
    update = function(self, dt)
        local x = input.gamepadTilt(1)
        self.speedX = (self.speedX or 0) + x * 400 * dt
    end,
})
```

#### input.gamepadSensors(index)

Returns the list of the motion sensors that the gamepad has, such as `{'accelerometer', 'gyroscope'}`, or an empty list. They report readings only while a request of [`input.startGamepadMotion`](#inputstartgamepadmotionoptions) runs them.

```lua
local input = require('haylen.input')

if #input.gamepadSensors(1) > 0 then
    print('Tilt the gamepad to steer.')
end
```

#### input.gamepadAcceleration(index)

Returns the `x`, `y` and `z` of the acceleration of the gamepad with gravity, in meters per second squared.

```lua
local input = require('haylen.input')

local x, y, z = input.gamepadAcceleration(1)
if math.sqrt(x * x + y * y + z * z) > 25 then
    print('The player shook the gamepad.')
end
```

#### input.gamepadRotationRate(index)

Returns how fast the gamepad turns around its `x`, `y` and `z` axes, in radians per second, which aims a crosshair with small turns of the hands.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local x, _, z = input.gamepadRotationRate(1)
        self.aimX = (self.aimX or 0) - z * 300 * dt
        self.aimY = (self.aimY or 0) - x * 300 * dt
    end,
})
```

#### input.gamepadAttitude(index)

Returns the `x`, `y`, `z` and `w` of the attitude of the gamepad, on the controllers of Apple platforms that report it, and `0, 0, 0, 1` elsewhere.

```lua
local input = require('haylen.input')

local x, y, z, w = input.gamepadAttitude(1)
local heading = math.atan(2 * (w * z + x * y), 1 - 2 * (y * y + z * z))
print('Heading in radians: ' .. heading)
```

#### input.gamepadTilt(index)

Returns how far the gamepad leans from lying flat, as the `x` and `y` of a vector up to `1` that follows design space like a stick: `x` grows as its right side goes down, and `y` as its near side goes down. A ball that rolls on the screen accelerates by the vector times gravity. The tilt is `0, 0` while the accelerometer of the gamepad does not run. The binding `stick:tilt` reads it in the action map, as [Bindings](#bindings) shows.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local x, y = input.gamepadTilt(1)
        self.velocityX = (self.velocityX or 0) + x * 900 * dt
        self.velocityY = (self.velocityY or 0) + y * 900 * dt
    end,
})
```

#### input.gamepadTouches(index)

Returns the fingers on the touchpads of a gamepad as a list of `{finger, touchpad, x, y, pressure}` tables, where `finger` and `touchpad` count from `1`, `x` and `y` run from `0` to `1` from the top left corner of the touchpad, and `pressure` runs from `0` to `1`. The fingers go with the gamepad when it disconnects. Touchpads need no request. SDL reads the touchpads of controllers such as the DualSense and the DualShock 4 on Windows, macOS and Linux, and GameController the touchpads it exposes on iOS, iPadOS, tvOS and Mac Catalyst. Android and browsers report none.

```lua
local input = require('haylen.input')

for _, finger in ipairs(input.gamepadTouches(1)) do
    print(finger.finger, finger.x, finger.y)
end
```

### Devices

#### input.lastDevice()

Returns the kind of device that the player used last: `'keyboardMouse'`, `'touch'` or `'gamepad'`. Use it to show matching button prompts or on-screen controls.

- A key press or a mouse button press picks `'keyboardMouse'`.
- A touch picks `'touch'`.
- A gamepad button going down, or an axis leaving the dead zone, picks `'gamepad'`.

Only a new press counts. Key repeats never take over from the device that the player used last. Neither does a gamepad button or stick that stays held, nor a key of the plain on-screen keyboard that `window.setKeyboardVisible` opens.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local prompts = {keyboardMouse = 'Press Space', touch = 'Tap the screen', gamepad = 'Press A'}

scene.push({
    update = function(self, dt)
        self.prompt = prompts[input.lastDevice()]
    end,
})
```

#### input.glyph(binding, options)

Returns the path of the image asset of the glyph of a control, the picture that a prompt shows for it, or `nil` when no set of glyphs has one. The `binding` names the control in the forms of [Bindings](#bindings), such as `'button:south'`, `'key:space'` or `'<wheel>/horn'`. The option `gamepad`, from `1` and `1` by default, names the gamepad whose labels and name the sets read. The sets answer from the one added last, so a set of the app covers the glyphs of a plugin. A binding in another form raises the error of a bad binding of the action map, an unknown key raises `Unknown option "<key>".`, and another gamepad raises a bad argument error with `gamepad index out of range`.

```lua
local assets = require('haylen.assets')
local input = require('haylen.input')

local path = input.glyph(input.actionDefinition('jump').bindings[1])
local picture = path and assets.texture(path)
```

#### input.addGlyphSet(fn, options)

Adds a set of glyphs of the app and returns a [`Connection`](signal.md#connection) of `haylen.signal` that removes it. The function `fn(request)` returns the path of the image asset of the glyph of a control, or `nil` when the set has none. The table `request` holds the `binding` of the control, the `gamepad` that the prompt names, its `labels`, one of the values of [`input.gamepadLabels`](#inputgamepadlabelsindex), and its `gamepadName`. The table `options` is optional and takes the key `owner`, which ends the set with its owner. Plugins add their sets through `haylen.input.GlyphSets` of the contract.

```lua
local input = require('haylen.input')

input.addGlyphSet(function(request)
    local button = request.binding:match('^button:(%a+)$')
    if button and request.labels ~= 'unknown' then
        return 'prompts/' .. request.labels .. '/' .. button .. '.png'
    end
end)
```

#### input.setMouseAsTouch(enabled)

Makes the mouse act as a finger, so an app made for touch screens runs with a mouse. A desktop build that tests touch controls is the usual use. The key `input.mouseAsTouch` of `haylen.json` sets it at start.

- The left button becomes a touch with an `id` that no real finger has. The touch begins, moves while the button is held, and ends.
- The function `input.lastDevice` reports `'touch'`, so controls with `touchOnly` show.
- Moves without a button disappear, since touch screens have no hover. The right and middle buttons and the wheel stay mouse input.
- The UI, gestures, touch controls and the app all see the finger.
- A press keeps the device it started as until it ends. So turning this on or off while the button is held never leaves a finger or a button down.

```lua
local input = require('haylen.input')

input.setMouseAsTouch(true)
print(input.mouseAsTouch()) -- true
```

#### input.mouseAsTouch()

Returns `true` while the mouse acts as a finger, as `input.setMouseAsTouch` or [`input.addSettings`](#inputaddsettingssettings-options) set it.

```lua
local input = require('haylen.input')

if input.mouseAsTouch() then
    print('The mouse is a finger.')
end
```

#### input.setTouchAsMouse(enabled)

Makes a finger act as the mouse too, so an app that reads the mouse runs on a touch screen. The key `input.touchAsMouse` of `haylen.json` sets it at start. The UI keeps following the finger itself, so a drag of the finger still scrolls the area under it.

- The first finger of the app down drives the left button and the mouse position until it lifts. The mouse leaves the window with it, and the next finger down takes over. A finger that lands on a touch control never drives the mouse.
- A finger that drives the mouse keeps driving it until it lifts, even when this turns off meanwhile.
- The touches still arrive as touches, so touch controls and gestures keep working, and `input.lastDevice` stays `'touch'`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.setTouchAsMouse(true)
scene.push({
    update = function(self, dt)
        if input.mousePressed('left') then
            local x, y = input.mousePosition()
            print('Pressed at ' .. x .. ', ' .. y .. '.')
        end
    end,
})
```

#### input.touchAsMouse()

Returns `true` while a finger acts as the mouse, as `input.setTouchAsMouse` or [`input.addSettings`](#inputaddsettingssettings-options) set it.

```lua
local input = require('haylen.input')

print(input.touchAsMouse())
```

#### input.setTouchResampling(enabled)

Sets whether each frame reads the fingers where they are at its own time. It is `true` by default, and the key `input.touchResampling` of `haylen.json` sets it at start. It changes something only on Android, whose screens hand the touches over between the frames, at times of their own. On the other platforms every touch reaches the app as it comes.

- A move waits for the frame that shows it. The frame then shows the finger 5 ms before its refresh, between the two touches around that moment or a little ahead of the last one, so a steady finger moves by equal steps. The [path of a touch](../input/input.md#the-path-of-a-touch) explains it.
- The `touchMoved` event of such a place holds `resampled = true`, and the touches of the screen itself come before it, each with `resampled = false`.
- The places where a finger lands and lifts stay exact, and every touch of the screen that still waits comes before the lift.
- Everything that follows a finger reads this place: the UI, the touch controls, the gestures, `input.touches`, the mouse of `input.setTouchAsMouse` and the apps that run inside the app.

Turn it off for a screen that wants each touch at once, such as one for drawing. A drawing screen may also keep it on and leave out the events with `resampled`.

```lua
local input = require('haylen.input')

local canvas = {processMode = 'always', points = {}}
input.addSettings({touchResampling = false}, {owner = canvas})
input.on('touchMoved', function(event)
    for _, touch in ipairs(event.touches) do
        canvas.points[#canvas.points + 1] = {touch.x, touch.y}
    end
end, {owner = canvas})
```

#### input.touchResampling()

Returns `true` while each frame reads the fingers where they are at its own time, as `input.setTouchResampling` or [`input.addSettings`](#inputaddsettingssettings-options) set it.

```lua
local input = require('haylen.input')

print(input.touchResampling()) -- true
```

#### input.addSettings(settings, options)

Changes settings of the input for a while, such as for one scene, and returns a [`Connection`](signal.md#connection) of `haylen.signal` whose `disconnect()` ends the change. Only the keys that `settings` holds change.

| Key | Type | Description |
| --- | --- | --- |
| `gamepadDeadZone` | number | The dead zone of every axis and stick, as [`input.setGamepadDeadZone`](#inputsetgamepaddeadzonedeadzone) takes it. |
| `scrollSpeed` | number | The speed of every scroll, as [`input.setScrollSpeed`](#inputsetscrollspeedspeed) takes it. |
| `mouseAsTouch` | boolean | Whether the mouse acts as a finger, as [`input.setMouseAsTouch`](#inputsetmouseastouchenabled) takes it. |
| `touchAsMouse` | boolean | Whether a finger acts as the mouse, as [`input.setTouchAsMouse`](#inputsettouchasmouseenabled) takes it. |
| `touchResampling` | boolean | Whether each frame reads the fingers where they are at its own time, as [`input.setTouchResampling`](#inputsettouchresamplingenabled) takes it. |
| `gestures` | table | The limits of the gestures, with the keys of [`input.setGestureSettings`](#inputsetgesturesettingssettings). |

The table `options` is optional and takes the key `owner`, whose end ends the change, as [owners](events.md#owners) describe.

- For each setting, the change added last that lasts decides, whether a script or a plugin added it. The one before it decides again once it ends.
- The value of the app decides while no change lasts. The functions `input.setScrollSpeed`, `input.setGamepadDeadZone`, `input.setMouseAsTouch`, `input.setTouchAsMouse`, `input.setTouchResampling` and `input.setGestureSettings` set the value of the app, also while a change covers it.
- The functions that read a setting, such as `input.scrollSpeed`, always return the value that acts now.

An unknown key raises `Unknown option "<key>".`, a number out of range raises the error of the function that sets it, and then nothing changes. The key `gestures` needs the plugin `haylen.input.gestures`, as `input.setGestureSettings` does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

-- A drawing scene takes a small movement for a stroke and a short hold for a long press, and gives both back as it unloads.
scene.push({
    enter = function(self)
        input.addSettings({touchAsMouse = true, gestures = {tapMaxMovement = 8, longPressDuration = 0.25}}, {owner = self})
    end,
})
```

### Users

A user is one player of a local multiplayer app, paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Each user reads its devices through an action map of its own. A user whose gamepad disconnects is lost until a gamepad connects at the same index again, and the events `userDeviceLost` and `userDeviceRegained` of [`haylen.events`](events.md#engine-events) tell of both. The [local multiplayer guide](../input/input.md#local-multiplayer) shows a whole join screen.

#### input.addUser(options)

Adds a user that holds only the devices that `options` names and returns its [`User`](#user). The table `options` takes the keys of [`input.newActionMap`](#inputnewactionmapoptions) with other defaults, and `owner`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `keyboard` | boolean | `false` | Whether the user holds the keyboard. |
| `mouse` | boolean | `false` | Whether the user holds the mouse. |
| `gamepad` | integer or `false` | `false` | The index of the gamepad that the user holds, from `1` to `8`, or `false` for none. |
| `virtual` | boolean | `false` | Whether the actions of the user read the virtual controls. |
| `virtualPrefix` | string | `''` | Text that goes in front of the name of every virtual binding of the user, which no other user that reads the virtual controls has. |
| `actions` | table or string | none | A document table, or the path of a JSON file, that the action map of the user loads. |
| `owner` | table or userdata | the default owner | The owner whose end removes the user, as [owners](events.md#owners) describe. |

A device that another user holds raises `The gamepad <n> is paired with user <id> already.`, `The keyboard is paired with user <id> already.` or `The mouse is paired with user <id> already.`, and the virtual controls of another user raise `The virtual controls with the prefix "<prefix>" are paired with user <id> already. Give each user a "virtualPrefix" of its own.`.

```lua
local input = require('haylen.input')

local first = input.addUser({gamepad = 1, actions = 'input/fight.json'})
local second = input.addUser({gamepad = 2, actions = 'input/fight.json'})
```

#### input.users()

Returns the list of the users, in the order they were added.

```lua
local input = require('haylen.input')

for _, user in ipairs(input.users()) do
    if user.actions:pressed('attack') then
        print('User ' .. user.id .. ' attacks.')
    end
end
```

#### input.gamepadUser(index)

Returns the user that holds the gamepad of `index`, from `1` to `8`, or `nil` while no user holds it.

```lua
local input = require('haylen.input')

local pad = input.findGamepadPress('start')
if pad and not input.gamepadUser(pad) then
    input.addUser({gamepad = pad, actions = 'input/fight.json'})
end
```

### Devices of plugins

Plugins add input devices that the engine does not know, such as a racing wheel or a pair of pedals, each under a layout, a word that names its kind, such as `wheel`. A path names one control of a layout, the layout in angle brackets and the name of the control, such as `<wheel>/steer`, and reads every device of that layout as one, with the value of the device that moves the control the most. A device that a plugin adds or writes to reaches these functions from the next frame on. The [input guide](../input/input.md#devices-of-plugins) explains how a plugin adds a device. A path that is not in this form raises `The path "<path>" names no control. Write a path as "<layout>/control", such as "<wheel>/steer".`.

#### input.devices()

Returns the list of the devices that plugins added, in the order they arrived. Each item is a table with these fields.

| Field | Type | Description |
| --- | --- | --- |
| `id` | integer | The id of the device, which `input.rumbleDevice` takes. |
| `layout` | string | The layout of the device, such as `'wheel'`. |
| `name` | string | The name that people read, such as `'Racing Wheel'`. |
| `controls` | list | The controls of the device, each a table with its `name` and its `kind`: `'button'`, `'axis'`, `'vector2'` or `'vector3'`. |

```lua
local input = require('haylen.input')

for _, device in ipairs(input.devices()) do
    print(device.name .. ' has ' .. #device.controls .. ' controls.')
end
```

#### input.control(path)

Returns the value of a control as numbers by its kind: one for a `button` or an `axis`, two for a `vector2` and three for a `vector3`. It returns `nil` while no device of the layout has the control.

```lua
local input = require('haylen.input')

local steer = input.control('<wheel>/steer') or 0
local x, y = input.control('<wheel>/shifter')
```

#### input.controlDown(path)

Returns `true` while the control is down, which is while the length of its value is at least `0.5`. A button is down while it is held, and an axis once it passes half its travel.

#### input.controlPressed(path)

Returns `true` in the frame in which the control went down.

#### input.controlReleased(path)

Returns `true` in the frame in which the control went up.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.controlPressed('<wheel>/horn') then
            self.honks = (self.honks or 0) + 1
        end
    end,
})
```

#### input.rumbleDevice(id, options)

Runs the motors of a device that a plugin added, through that plugin. The table `options` takes the keys `low`, `high` and `duration` of [`input.rumble`](#inputrumbleindex-options) with the same defaults and ranges. A device without motors raises the error of its plugin, and a device that left raises `The device <id> was removed or its owner ended.`.

```lua
local input = require('haylen.input')

for _, device in ipairs(input.devices()) do
    if device.layout == 'wheel' then
        input.rumbleDevice(device.id, {low = 0.6, duration = 0.3})
    end
end
```

#### input.addActionSource(action, layouts, options)

Adds a source of an action of the app for a system that keeps bindings of its own and returns it as an [`ActionSource`](#actionsource). While the source is there, every action map reads the action from it in place of the bindings of the action to the controls of the layouts that the list `layouts` names, as the [input guide](../input/input.md#sources-of-actions) describes. The table `options` takes `owner`, whose end removes the source. A layout that is not a name raises `The layouts of a source of an action are names of layouts of devices, and entry <n> is not one.`.

```lua
local input = require('haylen.input')

local source = input.addActionSource('jump', {'xrLeftHand', 'xrRightHand'}, {owner = self})
source:update(1)
```

### Text fields of the app

A GUI that the app draws itself, such as one written in Lua over `haylen.graphics2d`, can edit text through the native text input of the platform. It works as the text fields of `haylen.ui` do, and it gets the on-screen keyboard, autocorrection and the input methods that compose Japanese, Chinese or Korean text. The app keeps the text and draws it. The platform reports every edit as a `textEdited` event with the field id `4294967296`, and its actions as a `textAction` event. Windows and Linux have no native field, so there the engine edits the text itself from what the person types, with the keys and the clipboard of the system, and sends the same events. The keys that the field takes reach the app as these events alone, never as `keyDown`, `keyUp` or `character`, and the action map leaves the keyboard to the field while it edits. One field edits at a time, and a text field of `haylen.ui` that takes the focus takes the keyboard over. The [text input guide](../ui/text-input.md) describes what each platform does.

#### input.editText(options)

Starts editing the text field of the app, or follows it when it changes or moves. Call it again every frame, or whenever the text, the selection or the place change. The native field takes the text and the selection only when they differ from what the user typed last. So an app that shows the typed text back keeps a composition going.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | string | required | The text of the field. |
| `selectionStart`, `selectionEnd` | integer | the other end, or the end of the text | The selection in code points. When both are equal, it is the caret. With one end given, the caret is there. |
| `selectionBackward` | boolean | `false` | Tells the native field that the person extended the selection from its end, so its start is the end that the next key with Shift moves. UIKit takes no direction of a selection. Without it, a selection that the person extended keeps its direction. |
| `x`, `y`, `width`, `height` | number | `0` | The place of the field in design coordinates. The platform shows its input method windows there and keeps it above the on-screen keyboard. |
| `keyboard` | string | `'text'` | `'text'`, `'multiline'`, `'number'`, `'decimal'`, `'phone'`, `'email'`, `'url'`, `'search'` or `'password'`. |
| `returnKey` | string | `'default'` | `'default'`, `'done'`, `'go'`, `'next'`, `'search'` or `'send'`. |
| `autocapitalize` | string | `'sentences'` | `'none'`, `'sentences'`, `'words'` or `'characters'`. |
| `autocorrect` | boolean | `false` | Lets the on-screen keyboard correct words and offer suggestions in its bar. |
| `maxLength` | integer | `0` | The most code points the field takes, or `0` for no limit. |
| `contentType` | string | `'none'` | What the field holds, so the password and autofill services of the system offer to fill it: `'none'`, `'username'`, `'password'`, `'newPassword'`, `'oneTimeCode'`, `'email'`, `'phone'`, `'name'`, `'givenName'`, `'familyName'`, `'streetAddress'`, `'postalCode'`, `'city'`, `'country'`, `'creditCardNumber'`, `'creditCardExpiration'`, `'creditCardSecurityCode'` or `'url'`. |
| `choosing` | boolean | `false` | Tells the native field that the app shows a list of choices at the caret, such as the suggestions of a field that completes words. The field then reports the arrow keys up and down as the actions `'previousChoice'` and `'nextChoice'` and the return and tab keys as `'choose'`, instead of acting on them, so the app moves through its list and takes a choice. |
| `rowMoves` | boolean | `false` | Tells the native field that the app moves the caret between the rows that it draws, since the hidden native field wraps the text at other places. The field then reports the keys that move by rows and pages as the actions `'moveRowUp'`, `'moveRowDown'`, `'moveRowLeft'`, `'moveRowRight'`, `'moveRowStart'`, `'moveRowEnd'`, `'movePageUp'` and `'movePageDown'`, or the same names with `extend` in place of `move` while Shift is down, and the app publishes the new selection. The [text input guide](../ui/text-input.md#moving-between-the-rows) lists the keys of each system. |
| `canUndo`, `canRedo` | boolean | none | For an app that keeps the history of its field itself. They tell the system whether the app has an edit to take back or to bring back, which its menus and gestures offer, and the undo and the redo of the person reach the app as the actions `'undo'` and `'redo'`. Without both options the engine keeps the history. |

The engine keeps the history of what the person types into the field, so undo and redo work without any code. A step reaches the app as a `textEdited` event with the text and the selection to show, like any other edit. A text that the app changed itself, such as the one of another field or an empty one after a message was sent, starts a new history, and so does a call after `input.finishText()`. An app that gives `canUndo` or `canRedo`, also with `false`, keeps its own history instead, and gives them in every call.

A missing text raises `A text field needs its "text" as a string.`. A bad selection raises `The selection of a text field must run from 0 to the length of its text, with "selectionStart" not past "selectionEnd".`. An unknown name raises `The option "<option>" of a text field must be <names>.`, and an unknown key raises `Unknown option "<key>".`.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local field = {text = '', caret = 0}

scene.push({
    enter = function(self)
        input.editText({text = field.text, x = 200, y = 300, width = 600, height = 64, returnKey = 'done'})
        input.on('textEdited', function(event)
            if event.field == 4294967296 then
                field.text, field.caret, field.composing = event.text, event.selectionStart, event.compositionStart
                input.editText({text = field.text, selectionStart = field.caret, x = 200, y = 300, width = 600, height = 64, returnKey = 'done'})
            end
        end, {owner = self})
        input.on('textAction', function(event)
            if event.field == 4294967296 then
                input.finishText()
            end
        end, {owner = self})
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRectOutline({x = 200, y = 300, width = 600, height = 64}, 2, '#FFFFFFFF')
    end,
})
```

#### input.finishText()

Ends editing the text field of the app and hides the on-screen keyboard.

```lua
local input = require('haylen.input')

input.finishText()
```

#### input.editingText()

Returns `true` while the text field of the app edits.

```lua
local input = require('haylen.input')

print(input.editingText())
```

### Action map

The action map gives names to gameplay actions and binds each one to any number of keys, mouse buttons, gamepad controls and virtual controls. The functions of this section read and change the default map. Each player of a local multiplayer game can have a map of their own, an [`ActionMap`](#actionmap), with the same functions as methods. The [input guide](../input/input.md#the-action-map) explains how to design actions.

#### Action types

| Type | Binding lists | What it reports |
| --- | --- | --- |
| `'button'` | `bindings` | The `value` is the strongest binding, from `0` to `1`. The action is down while the value is at least the press threshold, `0.5` by default. |
| `'axis'` | `positive` and `negative` | The `value` is the strongest positive binding minus the strongest negative binding, from `-1` to `1`. The action is down while the size of the value is at least the press threshold. |
| `'vector'` | `up`, `down`, `left`, `right`, and sticks in `bindings` | The `vector` is right minus left and down minus up, plus every stick binding, cut to a length of `1`. The `value` is that length, and the action is down while it is at least the press threshold. |

An action takes only the binding lists of its type. So a `positive` list on a button raises `The button action "<name>" does not read "positive".`. The `bindings` of a vector action hold only `stick:` and `virtualStick:` bindings, so a key there raises `The vector action "<name>" takes only sticks in "bindings", not "key:w".`.

#### Bindings

Each binding is a string with a source and a name.

| Binding | Meaning | Examples |
| --- | --- | --- |
| `key:<key>` | A key from [Key names](#key-names). | `key:space`, `key:leftShift`, `key:w` |
| `mouse:<button>` | A mouse button. | `mouse:left`, `mouse:right` |
| `button:<button>` | A gamepad button from [Gamepad names](#gamepad-names). | `button:south`, `button:dpadUp`, `button:start` |
| `axis:<axis>+` or `axis:<axis>-` | One direction of a gamepad axis, from `0` to `1`. | `axis:rightTrigger+`, and `axis:leftY-` for the left stick pushed up |
| `stick:left` or `stick:right` | A whole gamepad stick, for vector actions. | `stick:left` |
| `tilt:x+`, `tilt:x-`, `tilt:y+` or `tilt:y-` | One direction of the [tilt](#inputgamepadtiltindex) of a gamepad, from `0` to `1`. | `tilt:x+` for the right side down, `tilt:y-` for the far side down |
| `stick:tilt` | The whole tilt, for vector actions. | `stick:tilt` |
| `virtual:<name>` | A virtual button that `input.setVirtualButton` or a `touchButton` of the UI sets. | `virtual:attack` |
| `virtualStick:<name>` | A virtual stick that `input.setVirtualStick` or a `touchStick` of the UI sets, for vector actions. | `virtualStick:move` |
| `rotary:clockwise` or `rotary:counterClockwise` | One direction of the [rotary input](#inputrotary) of this frame, from `0` to `1`. | `rotary:clockwise` for the next page |
| `<layout>/<control>` | A control of a [device of a plugin](#devices-of-plugins): the length of its value, or its first two numbers as a stick for vector actions. | `<wheel>/horn`, `<wheel>/shifter` |
| `<layout>/<control>+` or `<layout>/<control>-` | One direction of the first number of a control of a device of a plugin, from `0` to `1`. | `<wheel>/steer+`, `<pedals>/brake+` |

Digital bindings count as `0` or `1`. Analog bindings, such as triggers and stick axes, count by how far they are pushed.

- Gamepad bindings read every connected gamepad and take the strongest one, unless the [`devices`](#mapdevices) of the map pick one gamepad or none.
- Tilt bindings read the gamepads of the map, and take the one that leans the most. They read `0` until [`input.startGamepadMotion`](#inputstartgamepadmotionoptions) runs the accelerometer.
- Mouse bindings read as released for a press that the UI took, as [`input.pointerCaptured`](#inputpointercaptured) explains.
- Key, gamepad button and axis bindings read as up for a press that the UI answers itself, as [`input.keyCaptured`](#inputkeycapturedkey) explains.
- While a scene change holds input back, with the option `blockInput` of [`haylen.scene`](scene.md), every action reads as up and `0`. An action whose bindings are still held when the input comes back stays up until they are released.
- An action name that was never defined reads as up and `0`.

A binding with modifiers is a table with the binding in `binding` and these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `deadZone` | number | `0` | A value from `0` to `0.99`. What the binding reads under it counts as `0`, and what passes it stretches back to the whole range, so the binding still reaches `1`. A stick measures its length. |
| `outerDeadZone` | number | `0` | A value from `0` to `0.99`. A push that comes this near to the end of the range already counts as the whole push, since many sticks never reach their end. It must stay below `1` together with the `deadZone`. |
| `angularDeadZone` | number | `0` | An angle in radians from `0` to `0.78`. A push that points this close to straight up, down, left or right counts as a push along that axis, and the directions between two axes stretch over the rest, so every direction stays in reach and nothing jumps. The length of the push stays. Only a stick takes it. |
| `curve` | number | `1` | The power from `0.1` to `10` that the push is raised to. Above `1` the binding is fine around its middle and still reaches `1` at its end, and below `1` it reacts sooner. |
| `scale` | number | `1` | A number from `-100` to `100` that multiplies what the binding reads. |
| `invertX` | boolean | `false` | Turns the sign of the `x` axis of a stick. Only a stick takes it. |
| `invertY` | boolean | `false` | Turns the sign of the `y` axis of a stick, such as for a look that pulls down to look up. Only a stick takes it. |

```lua
local input = require('haylen.input')

input.defineAction({name = 'walk', type = 'vector', bindings = {{binding = 'stick:left', outerDeadZone = 0.05, angularDeadZone = 0.26}}})
input.defineAction({name = 'look', type = 'vector', bindings = {{binding = 'stick:right', curve = 1.8, invertY = true}}})
input.defineAction({name = 'steer', type = 'axis', positive = {'<wheel>/steer+'}, negative = {'<wheel>/steer-'}})
```

#### Triggers

A button action is down while its bindings are down, unless its `trigger` changes when it goes down. A trigger is a table with a `type` and the keys that its type takes. Only a button action takes a trigger. An action with a trigger other than `'press'` reads `0` while it is up.

| Type | Keys | When the action is down |
| --- | --- | --- |
| `'press'` | None | While the bindings are down. It is the default. |
| `'release'` | None | For one frame, in the frame the bindings let go. |
| `'hold'` | `seconds` | Once the bindings stayed down for `seconds`, until they let go. |
| `'tap'` | `seconds` | For one frame, when the bindings let go within `seconds` of going down. |
| `'doubleTap'` | `seconds` | When the bindings go down a second time within `seconds` of the first time, until they let go. |
| `'chord'` | `actions` | While the bindings are down and every action of the list is down too, such as a modifier. |
| `'sequence'` | `actions`, `seconds` and `priority` | For one fixed step, when the actions of the list were pressed in that order within `seconds`, as the [sequences](#sequences) explain. |

The `seconds` are a number above `0`, or from `0` for a sequence. The `actions` of a chord name other actions of the map, and the map updates every chord after the actions without one, so a chord reads the actions of the same frame.

A plugin adds triggers of its own through `haylen.input.Triggers` of the contract, each named after the id of the plugin and a word, such as `'fighting.charge'`. An action takes one by its name as its `type`, with optional `seconds` from `0` that the trigger reads, and reads `1` while the trigger says it is down. Scripts add no triggers, since a trigger runs for every action that names it in every update. An action whose trigger no plugin adds anymore fails at its next update with `The action "<action>" takes the trigger "<trigger>", which no plugin adds now. Keep the plugin that adds it, or give the action another trigger.`.

```lua
local input = require('haylen.input')

input.defineAction({name = 'interact', type = 'button', bindings = {'key:e', 'button:west'}})
input.defineAction({name = 'drop', type = 'button', bindings = {'key:e', 'button:west'}, trigger = {type = 'hold', seconds = 0.6}})
input.defineAction({name = 'modifier', type = 'button', bindings = {'key:leftControl'}})
input.defineAction({name = 'quickSave', type = 'button', bindings = {'key:s'}, trigger = {type = 'chord', actions = {'modifier'}}})
```

#### Sequences

A sequence action has no bindings. The map presses it in its step state alone, on the fixed step where the actions of its list were pressed in that order, the first and the last of them within its `seconds` of steps, with no other action that a sequence names pressed between them. A sequence of `seconds = 0` needs every press on one step, as a jump attack does. The action is down for that one step, released on the next one, and its press waits for [`consumePress`](#inputconsumepressaction) through its `buffer`. Read it with [`input.stepPressed`](#inputsteppressedaction) or `consumePress` in `fixedUpdate`, since it never goes down in a frame.

- Of the sequences that complete on one step, the one of the highest `priority` presses, a whole number that is `0` by default, and the one defined first wins a tie.
- The sequence that presses takes the buffered presses of the actions it names, so the attack that ends a special acts no more.
- The [`directions`](#mapdirections) of a map name its back and forward actions, which the sequences read the other way round while the [`facing`](#mapfacing) is negative.
- A [`frozen`](#mapfrozen) map keeps the age of its buffered presses, and a recording [plays](#mapplayplayback-options) into a map to replay its sequences.

```lua
local input = require('haylen.input')

local fighter = input.newActionMap({gamepad = 1, actions = {
    actions = {
        {name = 'left', type = 'button', bindings = {'button:dpadLeft'}},
        {name = 'right', type = 'button', bindings = {'button:dpadRight'}},
        {name = 'defend', type = 'button', bindings = {'button:east'}},
        {name = 'attack', type = 'button', bindings = {'button:west'}, buffer = 0.1},
        {name = 'dash', type = 'button', trigger = {type = 'sequence', actions = {'right', 'right'}, seconds = 0.2, priority = 1}},
        {name = 'special', type = 'button', buffer = 0.1, trigger = {type = 'sequence', actions = {'defend', 'right', 'attack'}, seconds = 0.4, priority = 3}},
    },
    directions = {back = 'left', forward = 'right'},
}})
```

#### Contexts

A context is a named group of actions with a `priority`, a whole number that is `0` by default, and an `enabled` flag, `true` by default. An action joins a context through its `context` key, and the map must have the context first. An action without a context has the priority `0` and is always enabled.

- The actions of a context that is not enabled read as up and `0`.
- A binding reads nothing while an action of an enabled context of a higher priority binds the same control. The same control is the same key, mouse button, gamepad button, virtual control or control of a device, and a stick shares its axes.
- When a context turns on or off, or a control changes hands, the actions that it changes read as up until their bindings let go, so a key held across the change presses nothing.

```lua
local input = require('haylen.input')

input.setContext('vehicle', {priority = 10, enabled = false})
input.defineAction({name = 'jump', type = 'button', bindings = {'key:space', 'button:south'}})
input.defineAction({name = 'handbrake', type = 'button', bindings = {'key:space', 'button:south'}, context = 'vehicle'})

local function enterVehicle()
    input.setContext('vehicle', {priority = 10, enabled = true})
end
```

#### Documents

An action map document is a table, or a JSON file, with an `actions` list, an optional `contexts` list and optional [`directions`](#mapdirections). Each action has a `name`, a `type`, the binding lists of its type, an optional [`trigger`](#triggers), an optional [`context`](#contexts), and an optional `buffer` in seconds, `0` by default. Each context has a `name` and an optional `priority` and `enabled`. The buffer keeps a press ready for [`input.consumePress`](#inputconsumepressaction) that long after the first fixed step that saw it. A buffer that is not a number from `0` raises `The buffer of an action must be a number of seconds from 0.`.

```json
{
    "contexts": [{"name": "menu", "priority": 10, "enabled": false}],
    "actions": [
        {"name": "jump", "type": "button", "bindings": ["key:space", "key:w", "button:south", "virtual:jump"], "buffer": 0.12},
        {"name": "confirm", "type": "button", "bindings": ["key:space", "button:south"], "context": "menu"},
        {"name": "throttle", "type": "axis", "positive": ["key:up", "axis:rightTrigger+"], "negative": ["key:down", "axis:leftTrigger+"]},
        {"name": "move", "type": "vector", "up": ["key:w"], "down": ["key:s"], "left": ["key:a", "key:left"], "right": ["key:d", "key:right"], "bindings": ["stick:left", "virtualStick:move"]}
    ]
}
```

#### input.loadActions(document)

Replaces the default map with a document, given as a table or as the path of a JSON file in the `content` folder. Nothing changes when the document is not valid. An empty Lua table counts as an empty list. These errors can happen:

- A document that is not a table with string keys raises `Expected the action map to be a JSON object.`, and an action that is not one raises `Expected an action to be a JSON object.`.
- An unknown key raises `Unknown key "<key>" in the action map.` or `Unknown key "<key>" in an action.`.
- A document without its list raises `The action map needs a list of actions.`.
- An action without a name or a type raises `An action needs a name and a type.`.
- An unknown type raises `The type of an action must be "button", "axis" or "vector", not "<type>".`.
- A binding list that is not a list raises `The "<list>" of an action must be a list of bindings.`.
- A bad binding raises `The input binding "<binding>" is invalid. Use a binding such as "key:space", "mouse:left", "button:south", "axis:leftX+", "stick:left", "tilt:x+", "rotary:clockwise" or "<wheel>/steer".`.
- A name that two actions use raises `The action name "<name>" is used by more than one action.`.

```lua
local input = require('haylen.input')

input.loadActions('input.json')

input.loadActions({actions = {
    {name = 'fire', type = 'button', bindings = {'mouse:left', 'axis:rightTrigger+'}},
    {name = 'aim', type = 'vector', bindings = {'stick:right'}},
}})
```

#### input.saveActions()

Returns the default map as a document table, in the format that `input.loadActions` takes. Keep remapped controls with it, or let `preferences.capture()` of [`haylen.preferences`](preferences.md) store it under `input.actions`.

```lua
local input = require('haylen.input')
local preferences = require('haylen.preferences')

preferences.set('controls', input.saveActions())
preferences.save()
input.loadActions(preferences.get('controls'))
```

#### input.actionNames()

Returns the names of the actions of the default map, in the order they were defined.

```lua
local input = require('haylen.input')

for _, name in ipairs(input.actionNames()) do
    print(name, input.down(name))
end
```

#### input.defineAction(action)

Adds one action, given as a table in the format of an action of a document. An action with the same name is replaced in its place, so the order stays. It raises the errors of `input.loadActions`, and nothing changes when the action is not valid.

```lua
local input = require('haylen.input')

input.defineAction({name = 'dash', type = 'button', bindings = {'key:leftShift', 'button:east'}})
```

#### input.actionDefinition(name)

Returns the action with that name as a table in the format of a document, or `nil` when there is none. Empty binding lists are left out. A remapping screen reads an action, swaps one binding and defines it again.

```lua
local input = require('haylen.input')

local jump = input.actionDefinition('jump')
if jump then
    jump.bindings[1] = 'key:w'
    input.defineAction(jump)
end
```

#### input.removeAction(name)

Removes the action with that name. A name that was never defined changes nothing.

```lua
local input = require('haylen.input')

input.removeAction('dash')
```

#### input.clearActions()

Removes every action of the default map, with its contexts and its directions.

```lua
local input = require('haylen.input')

input.clearActions()
input.loadActions('input.json')
```

#### input.setPressThreshold(threshold)

Sets the value at which every action of the default map counts as down, above `0` and at most `1`. It is `0.5` by default. A lower threshold lets light trigger pulls and small stick moves press actions. Another value raises `The press threshold must be above 0 and at most 1.` and keeps the current threshold.

```lua
local input = require('haylen.input')

input.setPressThreshold(0.3)
```

#### input.setContext(name, options)

Adds a [context](#contexts) to the default map, or changes the context with that name. The options are `priority`, a whole number that is `0` by default, and `enabled`, `true` by default, and a key left out takes its default. An empty name raises `A context of the action map needs a name.`.

```lua
local input = require('haylen.input')

input.setContext('menu', {priority = 10})
input.setContext('menu', {priority = 10, enabled = false})
```

#### input.removeContext(name)

Removes the context with that name from the default map. A name that the map does not have changes nothing. A context that an action still joins raises `The context "<name>" still holds the action "<action>". Remove its actions first.`.

```lua
local input = require('haylen.input')

input.removeAction('confirm')
input.removeContext('menu')
```

#### input.contexts()

Returns the contexts of the default map as a list of tables with `name`, `priority` and `enabled`, in the order they were added.

```lua
local input = require('haylen.input')

for _, context in ipairs(input.contexts()) do
    print(context.name, context.priority, context.enabled)
end
```

#### input.down(action)

Returns `true` while the action is down.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        self.firing = input.down('fire')
    end,
})
```

#### input.pressed(action)

Returns `true` in the frame the action went down, also when it went down again after it was let go within the frame.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.pressed('jump') then
            print('Jump.')
        end
    end,
})
```

#### input.released(action)

Returns `true` in the frame the action went up, also when it is down again already.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.released('jump') then
            print('Cut the jump short.')
        end
    end,
})
```

#### input.value(action)

Returns the value of the action, as [Action types](#action-types) describes.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    speed = 0,
    update = function(self, dt)
        self.speed = self.speed + input.value('throttle') * 300 * dt
    end,
})
```

#### input.vector(action)

Returns the direction of a vector action as two numbers, with a length of at most `1`. Other types return `0, 0`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    x = 0,
    y = 0,
    update = function(self, dt)
        local dx, dy = input.vector('move')
        self.x = self.x + dx * 180 * dt
        self.y = self.y + dy * 180 * dt
    end,
})
```

#### input.stepPressed(action)

Returns `true` in the first fixed step after the action went down. Every press reaches exactly one step, also when its frame runs no step or several steps. So a simulation in `fixedUpdate` never misses a press or sees it twice. A press and a release that both arrive before the same step count as a press in that step and a release in the next one.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    attacks = 0,
    fixedUpdate = function(self, step)
        if input.stepPressed('attack') then
            self.attacks = self.attacks + 1
        end
    end,
})
```

#### input.stepReleased(action)

Returns `true` in the first fixed step after the action went up.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    velocity = -400,
    fixedUpdate = function(self, step)
        if input.stepReleased('jump') and self.velocity < 0 then
            self.velocity = self.velocity * 0.5
        end
    end,
})
```

#### input.stepDown(action)

Returns `true` while the action is down in the current fixed step. It is also `true` in the step after a press that was released before any step saw it. So a tap shorter than a step still holds the action for one step.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    charge = 0,
    fixedUpdate = function(self, step)
        self.charge = input.stepDown('fire') and self.charge + step or 0
    end,
})
```

#### input.consumePress(action)

Returns `true` once for each press of the action, and takes the press. The next call returns `false` until the action goes down again. A press stays ready from its frame to the end of the first fixed step after it. The `buffer` of the action keeps it ready that much longer, counted in fixed steps. That is the usual jump buffer: a jump pressed just before landing still jumps. It works in `update` and in `fixedUpdate`. Input that a scene change holds back drops the press.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.defineAction({name = 'jump', type = 'button', bindings = {'key:space', 'button:south'}, buffer = 0.12})

scene.push({
    grounded = true,
    fixedUpdate = function(self, step)
        if self.grounded and input.consumePress('jump') then
            self.velocity = -520
        end
    end,
})
```

### Recordings

A recording keeps the buttons of every player on every fixed step of a run. The buttons of one player on one step are a mask, an integer whose bit `n - 1` holds the button `n`. A recording also keeps the identifier and the fixed rate of the app, and a string of the app, such as the states of its random generators. A playback hands the steps back in place of the devices. That makes replays, ghosts, attract modes, automated playtests on the headless player and the reproduction of bug reports. Steps that repeat the same masks cost one entry, so a minute of play takes a few hundred bytes. The [input guide](../input/input.md#recording-and-replay) explains how a run replays exactly.

An [`InputRecording`](#inputrecording) writes and stores the steps, and an [`InputPlayback`](#inputplayback) plays them back.

### Virtual controls

Virtual buttons and sticks are named inputs that code or on-screen controls set, and that the action map reads through `virtual:` and `virtualStick:` bindings. The `touchButton` and `touchStick` controls of [`haylen.ui`](ui.md#touch-controls) set them from their `action` property. An app can also set them itself for controls of its own. A value set during a frame reaches the actions at the start of the next frame.

#### input.setVirtualButton(name, down)

Presses or releases a virtual button. It stays as it was set until it is set again. A button that goes down and up again before the next frame is down for that frame, and one that is let go and pressed again presses its actions once more, as with a [key](../input/input.md).

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {{name = 'jump', type = 'button', bindings = {'key:space', 'virtual:jump'}}}})

-- A finger on the right part of the screen holds the jump.
scene.push({
    update = function(self, dt)
        local down = false
        for _, touch in ipairs(input.touches()) do
            if touch.x > 1000 and touch.phase ~= 'ended' and touch.phase ~= 'cancelled' then
                down = true
            end
        end
        input.setVirtualButton('jump', down)
    end,
})
```

#### input.setVirtualStick(name, x, y)

Sets the position of a virtual stick. A vector longer than `1` is cut to a length of `1`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {{name = 'move', type = 'vector', bindings = {'stick:left', 'virtualStick:move'}}}})

-- A finger that drags on the left part of the screen steers.
scene.push({
    update = function(self, dt)
        local x, y = 0, 0
        for _, touch in ipairs(input.touches()) do
            if touch.startX < 400 then
                x = (touch.x - touch.startX) / 80
                y = (touch.y - touch.startY) / 80
            end
        end
        input.setVirtualStick('move', x, y)
    end,
})
```

#### input.clearVirtual()

Releases every virtual button and centers every virtual stick.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    exit = function(self)
        input.clearVirtual()
    end,
})
```

### Key names

| Group | Names |
| --- | --- |
| Letters | `a` to `z` |
| Digits | `digit0` to `digit9` |
| Function keys | `f1` to `f25` |
| Keypad | `keypad0` to `keypad9`, `keypadDecimal`, `keypadDivide`, `keypadMultiply`, `keypadSubtract`, `keypadAdd`, `keypadEnter`, `keypadEqual` |
| Symbols | `space`, `apostrophe`, `comma`, `minus`, `period`, `slash`, `semicolon`, `equal`, `leftBracket`, `backslash`, `rightBracket`, `graveAccent`, `world1`, `world2` |
| Editing and navigation | `escape`, `enter`, `tab`, `backspace`, `insert`, `delete`, `right`, `left`, `down`, `up`, `pageUp`, `pageDown`, `home`, `end` |
| Locks and system | `capsLock`, `scrollLock`, `numLock`, `printScreen`, `pause`, `menu` |
| Modifiers | `leftShift`, `leftControl`, `leftAlt`, `leftSuper`, `rightShift`, `rightControl`, `rightAlt`, `rightSuper` |

### Gamepad names

The face buttons are named by their place, so `south` is the bottom button whatever its label says.

| Kind | Names |
| --- | --- |
| Face buttons | `south`, `east`, `west`, `north` |
| Shoulders and sticks | `leftShoulder`, `rightShoulder`, `leftStick`, `rightStick` |
| Menu buttons | `back`, `start`, `guide` |
| Directional pad | `dpadUp`, `dpadDown`, `dpadLeft`, `dpadRight` |
| Axes | `leftX`, `leftY`, `rightX`, `rightY`, `leftTrigger`, `rightTrigger` |

## ActionSource

An `ActionSource`, named `haylen.ActionSource` in messages, is a source of an action that [`input.addActionSource`](#inputaddactionsourceaction-layouts-options) added.

### source:update(value, vector)

Sets what the source reads from the next frame on: `value` for a button or an axis, and the `vector` for a vector action, `(0, 0)` when it is missing. A source that is removed keeps nothing.

```lua
local input = require('haylen.input')

local source = input.addActionSource('move', {'xrLeftHand'})
source:update(0, {0.5, 0})
```

### source:remove()

Removes the source, so the action reads its bindings again.

```lua
local input = require('haylen.input')

local source = input.addActionSource('jump', {'xrRightHand'})
source:remove()
print(source.removed) -- true
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `action` | string | The name of the action that the source reads. Read-only. |
| `layouts` | list | The layouts of the devices that the source stands in for. Read-only. |
| `removed` | boolean | Whether the source is gone, removed or ended with its owner. Read-only. |

## GamepadMotionRequest

A `GamepadMotionRequest`, named `haylen.GamepadMotionRequest` in messages, is a request of [`input.startGamepadMotion`](#inputstartgamepadmotionoptions).

### request:stop()

Ends the request. The sensors stop once no other request wants them.

```lua
local input = require('haylen.input')

local request = input.startGamepadMotion({sensors = {'gyroscope'}})
request:stop()
print(request.running) -- false
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `running` | boolean | Whether the request runs, until it stops or its owner ends. Read-only. |
| `sensors` | list | The names of the sensors it asked for. Read-only. |

## User

A `User`, named `haylen.User` in messages, is a user that [`input.addUser`](#inputadduseroptions) added. Every property but `id` raises `The user <id> was removed or its owner ended.` once the user is gone.

### user:remove()

Removes the user, which lets go of its devices.

```lua
local input = require('haylen.input')

local user = input.addUser({gamepad = 1})
user:remove()
print(#input.users()) -- 0
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `id` | integer | The number of the user, which the events of its gamepad carry. Read-only. |
| `actions` | `ActionMap` | The action map of the user, which reads only its devices. Read-only. |
| `devices` | table | The devices that the user holds, as the keys of `input.addUser` give them. Setting it pairs the user with the devices of the table, which replace every device it held, and raises the errors of `input.addUser` for a device that another user holds. |
| `lost` | boolean | Whether the gamepad of the user is disconnected. Read-only. |

```lua
local input = require('haylen.input')

local user = input.addUser({gamepad = 1})
user.devices = {keyboard = true, mouse = true}
print(user.devices.keyboard, user.lost) -- true false
```

## VirtualGamepad

A `VirtualGamepad`, named `haylen.VirtualGamepad` in messages, is a gamepad that [`input.addGamepad`](#inputaddgamepadoptions) added. Once it is removed or its owner ended, its methods and properties raise `The virtual gamepad was removed or its owner ended.`.

### gamepad:write(state)

Sets the whole state of the gamepad, which the app reads from the start of the next frame. The table `state` takes the keys `buttons`, a table of the buttons by their [names](#gamepad-names) that are `true` while they are down, and `axes`, a table of the axes by their names. Every button and axis that the state leaves out is up or at `0`. Sticks run from `-1` to `1` and triggers from `0` to `1`. The engine reads the state written last at the start of each frame, so a state that does not change needs no new write.

```lua
local input = require('haylen.input')

local pad = input.addGamepad()
pad:write({buttons = {south = true, dpadLeft = true}, axes = {leftX = -1, rightTrigger = 0.5}})
```

### gamepad:remove()

Removes the gamepad, which the app hears leave at the next frame as a gamepad that disconnects.

```lua
local input = require('haylen.input')

local pad = input.addGamepad()
pad:remove()
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `index` | integer or `nil` | The index of the gamepad, from `1` to `8`, or `nil` before the next frame and while all eight indices are taken. Read-only. |

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.remote = input.addGamepad({owner = self})
    end,
    update = function(self, dt)
        if self.remote.index and input.gamepadPressed('start', self.remote.index) then
            print('The remote pressed start.')
        end
    end,
})
```

## ActionMap

An `ActionMap`, named `haylen.ActionMap` in messages, is an action map that reads only the devices it names. Each player of a local multiplayer game gets one, so each player reads their own gamepad or touch layout. Make one with [`input.newActionMap`](#inputnewactionmapoptions). The default map, which the functions of the [action map](#action-map) section read, is an `ActionMap` too, and [`input.actions`](#inputactions) returns it.

Every map loads the same documents as the default map, with the same errors. It updates at the start of every frame and every fixed step. It loses the presses that the UI takes, like the default map. It leaves the engine once Lua lets go of it. Two values of the same map compare equal with `==`.

### input.newActionMap(options)

Makes an action map that reads the devices of `options`, every device by default.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `keyboard` | boolean | `true` | Whether `key:` bindings read the keyboard. |
| `mouse` | boolean | `true` | Whether `mouse:` bindings read the mouse. |
| `gamepad` | integer or `false` | every gamepad | The index of the one gamepad that `button:`, `axis:`, `stick:` and `tilt:` bindings read, from `1` to `8`, or `false` for none. |
| `virtual` | boolean | `true` | Whether `virtual:` and `virtualStick:` bindings read the virtual controls. |
| `virtualPrefix` | string | `''` | Text that goes in front of the name of every virtual binding. With the prefix `p2.`, the binding `virtual:jump` reads the virtual button `p2.jump`. So two touch layouts on one screen drive two players. |
| `actions` | table or string | none | A document table, or the path of a JSON file, to load as `map:load` does. |

A bad `gamepad` raises `The "gamepad" of an action map must be an index from 1 to 8, or false for none.`, and an unknown key raises `Unknown option "<key>".`.

```lua
local input = require('haylen.input')

local keyboardPlayer = input.newActionMap({gamepad = false, actions = 'input.json'})
local padPlayer = input.newActionMap({keyboard = false, mouse = false, gamepad = 1, actions = 'input.json'})
local touchPlayer = input.newActionMap({keyboard = false, mouse = false, gamepad = false, virtualPrefix = 'p2.', actions = 'input.json'})
```

### input.actions()

Returns the default map, which the functions of the module read and change. Two calls return values that compare equal.

```lua
local input = require('haylen.input')

local default = input.actions()
default.devices = {gamepad = 1}
print(default == input.actions()) -- true
```

### map:load(document)

Replaces the actions of the map with a document, given as a table or as the path of a JSON file, as [`input.loadActions`](#inputloadactionsdocument) does.

```lua
local input = require('haylen.input')

local player = input.newActionMap({gamepad = 2})
player:load('input.json')
```

### map:save()

Returns the actions of the map as a document table, as [`input.saveActions`](#inputsaveactions) does.

```lua
local input = require('haylen.input')

local player = input.newActionMap({gamepad = 2, actions = 'input.json'})
local document = player:save()
print(#document.actions)
```

### map:names()

Returns the names of the actions of the map in the order they were defined, as [`input.actionNames`](#inputactionnames) does.

```lua
local input = require('haylen.input')

local player = input.newActionMap({actions = 'input.json'})
print(table.concat(player:names(), ', '))
```

### map:define(action)

Adds one action to the map, or replaces the action with the same name in its place, as [`input.defineAction`](#inputdefineactionaction) does.

```lua
local input = require('haylen.input')

local player = input.newActionMap({gamepad = 2})
player:define({name = 'taunt', type = 'button', bindings = {'button:north'}})
```

### map:definition(name)

Returns one action of the map as a table, or `nil`, as [`input.actionDefinition`](#inputactiondefinitionname) does.

```lua
local input = require('haylen.input')

local player = input.newActionMap({gamepad = 2})
player:define({name = 'taunt', type = 'button', bindings = {'button:north'}})
print(player:definition('taunt').bindings[1]) -- button:north
```

### map:remove(name)

Removes one action of the map, as [`input.removeAction`](#inputremoveactionname) does.

```lua
local input = require('haylen.input')

local player = input.newActionMap({actions = 'input.json'})
player:remove('taunt')
```

### map:clear()

Removes every action of the map, with its contexts and its directions.

```lua
local input = require('haylen.input')

local player = input.newActionMap({actions = 'input.json'})
player:clear()
```

### map:down(action)

Returns `true` while the action of the map is down, as [`input.down`](#inputdownaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 2, actions = 'input.json'})

scene.push({
    update = function(self, dt)
        self.blocking = player:down('defend')
    end,
})
```

### map:pressed(action)

Returns `true` in the frame the action of the map went down, as [`input.pressed`](#inputpressedaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 2, actions = 'input.json'})

scene.push({
    update = function(self, dt)
        if player:pressed('jump') then
            print('Player 2 jumps.')
        end
    end,
})
```

### map:released(action)

Returns `true` in the frame the action of the map went up, as [`input.released`](#inputreleasedaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 2, actions = 'input.json'})

scene.push({
    update = function(self, dt)
        if player:released('fire') then
            print('Player 2 lets the arrow go.')
        end
    end,
})
```

### map:on(event, listener, options)

Calls `listener(edge)` for every action of the map that goes down or up in a frame, and returns a [`Connection`](signal.md#connection). The event `'pressed'` tells the actions that `map:pressed` returns `true` for in the frame, and `'released'` those of `map:released`. The default map is `input.actions()`, so `input.actions():on('pressed', ...)` hears the actions that the functions of the module read. The table `edge` holds what the action read in that frame.

| Field | Description |
| --- | --- |
| `action` | The name of the action. |
| `value` | The value of the action, as `map:value` returns it, whose sign tells the side of an axis. A release reads what is left of it, `0` for a button. |
| `x`, `y` | The vector of the action, as `map:vector` returns it, `0` for a button and an axis. |

The table `options` is optional and takes one key.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner of the listener, whose end ends it, as [owners](events.md#owners) describe. |

The listeners run at the start of the frame, once every action map updated and before the scenes update, in the order of the actions of the map. So a listener may define actions, turn a context off or load another document. The owner decides when the listener hears, as with [`input.on`](#inputontype-fn-options): a scene hears its actions only while it is the top scene and takes input.

- An action that is down while its context turns off, while the input of a scene change is blocked or while the window loses the focus goes up in the next update, which `'released'` tells like any other release. A scene that another scene covers meanwhile hears no release, so it lets go of what it held in its `pause` hook.
- An action that is replaced or removed while it is down tells no release.
- A press that a [filter](#inputaddfilterfn-options) or the UI takes is no event.
- [Sequences](#sequences) and the actions that a [recording plays](#mapplayplayback-options) press in fixed steps alone, so read them with `map:stepPressed` or `map:consumePress`.

Another event raises `The action map has no event "<event>". Its events are "pressed" and "released".`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        input.actions():on('pressed', function(edge)
            if edge.action == 'menu' then
                print('Opens the menu.')
            elseif edge.action == 'navigate' then
                print('Moves by ' .. edge.x .. ', ' .. edge.y .. '.')
            end
        end, {owner = self})
        input.actions():on('released', function(edge) print('Let go of ' .. edge.action .. '.') end, {owner = self})
    end,
})
```

### map:value(action)

Returns the value of the action of the map, as [`input.value`](#inputvalueaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 2, actions = 'input.json'})

scene.push({
    update = function(self, dt)
        self.gas = player:value('throttle')
    end,
})
```

### map:vector(action)

Returns the direction of a vector action of the map, as [`input.vector`](#inputvectoraction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 2, actions = 'input.json'})

scene.push({
    x = 0,
    update = function(self, dt)
        local dx = player:vector('move')
        self.x = self.x + dx * 200 * dt
    end,
})
```

### map:stepDown(action)

Returns `true` while the action of the map is down in the current fixed step, as [`input.stepDown`](#inputstepdownaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 1, actions = 'input.json'})

scene.push({
    charge = 0,
    fixedUpdate = function(self, step)
        self.charge = player:stepDown('fire') and self.charge + step or 0
    end,
})
```

### map:stepPressed(action)

Returns `true` in the first fixed step after the action of the map went down, as [`input.stepPressed`](#inputsteppressedaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 1, actions = 'input.json'})

scene.push({
    fixedUpdate = function(self, step)
        if player:stepPressed('attack') then
            print('Attack.')
        end
    end,
})
```

### map:stepReleased(action)

Returns `true` in the first fixed step after the action of the map went up, as [`input.stepReleased`](#inputstepreleasedaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 1, actions = 'input.json'})

scene.push({
    fixedUpdate = function(self, step)
        if player:stepReleased('defend') then
            print('The guard drops.')
        end
    end,
})
```

### map:consumePress(action)

Returns `true` once for each press of the action of the map, and takes the press, as [`input.consumePress`](#inputconsumepressaction) does.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local player = input.newActionMap({gamepad = 1, actions = 'input.json'})

scene.push({
    grounded = true,
    fixedUpdate = function(self, step)
        if self.grounded and player:consumePress('jump') then
            self.velocity = -520
        end
    end,
})
```

### map:stepButtons(list)

Returns one integer for the current fixed step. Its bit `n - 1` is set when the action `list[n]` is down in the step, as `map:stepDown` tells. Recordings and bots keep this one number per player and step. The list holds at most 32 action names, and a name that the map does not define reads as up. A longer list raises a bad argument error with `at most 32 actions fit in the buttons of a step`, and an entry that is not a string raises `The list of the buttons of a step holds action names, and entry <n> is not one.`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local buttons = {'up', 'down', 'left', 'right', 'attack', 'jump', 'defend'}
local player = input.newActionMap({gamepad = 1, actions = 'input.json'})

scene.push({
    fixedUpdate = function(self, step)
        local mask = player:stepButtons(buttons)
        if mask & (1 << 4) ~= 0 then
            print('Attack is down.')
        end
    end,
})
```

### map:setContext(name, options)

Adds a context to the map, or changes the context with that name, as [`input.setContext`](#inputsetcontextname-options) does for the default map.

### map:removeContext(name)

Removes the context with that name from the map, as [`input.removeContext`](#inputremovecontextname) does for the default map.

### map:contexts()

Returns the contexts of the map, as [`input.contexts`](#inputcontexts) does for the default map.

```lua
local input = require('haylen.input')

local player = input.newActionMap({gamepad = 1})
player:setContext('vehicle', {priority = 10, enabled = false})
player:define({name = 'handbrake', type = 'button', bindings = {'button:south'}, context = 'vehicle'})
print(#player:contexts())
```

### Properties

#### map.devices

The devices that the map reads, as a table with the keys of the options of `input.newActionMap` except `actions`. The key `gamepad` is left out while the map reads every gamepad. Assigning a table replaces every device setting, and the keys it leaves out take their defaults. It raises the errors of `input.newActionMap`.

```lua
local input = require('haylen.input')

local player = input.newActionMap()
player.devices = {keyboard = false, mouse = false, gamepad = 3}
print(player.devices.gamepad, player.devices.keyboard) -- 3 false
```

#### map.pressThreshold

The value at which every action of the map counts as down, above `0` and at most `1`, `0.5` by default. Another value raises `The press threshold must be above 0 and at most 1.`.

```lua
local input = require('haylen.input')

local player = input.newActionMap({gamepad = 1})
player.pressThreshold = 0.3
```

#### map.directions

The back and the forward actions of a character that faces right, as a table `{back, forward}` with their names, or `nil` for none. The [sequences](#sequences) read the two the other way round while [`facing`](#mapfacing) is negative. Directions without both names, or with the same name twice, raise `The directions of the action map name two different actions, the back and the forward one.`.

```lua
local input = require('haylen.input')

local fighter = input.newActionMap({gamepad = 1})
fighter.directions = {back = 'left', forward = 'right'}
print(fighter.directions.forward) -- right
```

#### map.facing

The side that the character faces, `1` for right and `-1` for left. Assigning a negative number turns it left and any other number turns it right, so the [sequences](#sequences) that name the forward action read the back one.

```lua
local input = require('haylen.input')

local fighter = input.newActionMap({gamepad = 1})
fighter.facing = -1
```

#### map.frozen

Whether the buffered presses of the map keep their age, as the hit stop of a fighting game does, `false` by default. The press of an action without a `buffer` still lasts its one step.

```lua
local input = require('haylen.input')

local fighter = input.newActionMap({gamepad = 1})
fighter.frozen = true
```

### map:play(playback, options)

Plays a player of an [`InputPlayback`](#inputplayback) in place of the bindings of the actions named like the buttons of its recording. The option `player` counts from `1` and is `1` when it is left out. Each fixed step reads the mask of the current step of the playback, so the step state, the buffered presses and the [sequences](#sequences) of those actions replay exactly, and their bindings read as up. The app advances the playback in `fixedUpdate`, after the map read its step. A player that the recording does not have raises `The input recording has no player <n>.`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local function replay(bytes)
    local playback = input.newPlayback(input.decodeRecording(bytes))
    local fighter = input.newActionMap({gamepad = false, actions = 'input/fight.json'})
    fighter:play(playback, {player = 1})
    scene.push({
        fixedUpdate = function(self, step)
            if fighter:consumePress('special') then
                print('The replay does the special.')
            end
            playback:advance()
        end,
    })
end

return replay
```

### map:stop()

Stops the playback of the map. The played actions read their bindings again, and a binding held meanwhile reads as up until it lets go.

```lua
local input = require('haylen.input')

local fighter = input.newActionMap({actions = 'input/fight.json'})
fighter:stop()
```

## InputRecording

An `InputRecording`, named `haylen.InputRecording` in messages, holds the masks of a run. Make one with [`input.newRecording`](#inputnewrecordingoptions) to record, or with [`input.decodeRecording`](#inputdecoderecordingbytes) to read saved bytes.

### input.newRecording(options)

Makes an empty recording for this app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `buttons` | list of strings | required | The names of the buttons, from 1 to 32. Each name has at most 255 bytes. |
| `players` | integer | `1` | The number of players, from 1 to 16. |
| `data` | string | `''` | A string of the app, such as the state of a random generator, at most 1048576 bytes. |

These options raise `An input recording needs from 1 to 32 buttons.`, `An input recording needs from 1 to 16 players.`, `The names of an input recording have at most 255 bytes.`, `The data of an input recording has at most 1048576 bytes.` and `Unknown option "<key>".`.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')

local random = m.random(42)
local recording = input.newRecording({buttons = {'left', 'right', 'jump'}, players = 1, data = random:save()})

scene.push({
    fixedUpdate = function(self, step)
        recording:write(1, input.actions())
        recording:advance()
    end,
})
```

### input.decodeRecording(bytes)

Reads the bytes of `recording:encode()` back into a recording. Bytes that are not a whole recording, or whose steps press a button that the recording does not name, raise `The input recording is malformed: <reason>.`. A recording of another app raises `The recording belongs to another app.`. A recording made at another fixed rate raises `The recording was made at <rate> fixed steps a second, and the app runs at <rate>.`, since its steps would mean other times.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}})
recording:advance()
local copy = input.decodeRecording(recording:encode())
print(copy.steps, copy.players, copy.buttons[1], copy.data)
```

### recording:write(player, maskOrMap)

Sets the buttons of a player, from `1`, for the step that the next `advance` closes. The buttons are an integer mask, or an action map whose actions named like the buttons give their step state. A player outside the recording raises `The input recording has players from 1 to <n>.`. A mask outside 32 bits raises a bad argument error with `the buttons of a step are an integer of 32 bits`, and a mask with a bit for a button past the last one of the recording raises `The mask of a step presses a button that the input recording does not have.`.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'left', 'right'}, players = 2})
recording:write(1, 0x1)
recording:write(2, input.actions())
recording:advance()
```

### recording:advance(hash)

Closes the step with the masks written for it, and `0` for a player without one. The optional `hash` is an integer of 32 bits that sums up the state of the app, such as `world:stateHash()` of a physics world. A playback compares it to find the first step where a replay goes another way. A hash outside 32 bits raises a bad argument error with `a step hash is an integer of 32 bits`. A recording holds at most 67108864 steps, and a step past that raises `An input recording holds at most 67108864 steps.`.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}})
recording:write(1, 1)
recording:advance(12345)
print(recording.steps) -- 1
```

### recording:encode()

Returns the recording as a string of bytes. Keep it in a file under [`storage.root()`](storage.md), in a save, or send it to a server.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}})
recording:advance()
print(#recording:encode() .. ' bytes.')
```

### Properties

Every property of a recording is read-only.

| Property | Type | Meaning |
| --- | --- | --- |
| `steps` | integer | The number of steps. |
| `players` | integer | The number of players. |
| `buttons` | list of strings | The names of the buttons. |
| `data` | string | The string of the app. |

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'left', 'right'}, players = 2, data = 'level 3'})
print(recording.steps, recording.players, #recording.buttons, recording.data) -- 0 2 2 level 3
```

## InputPlayback

An `InputPlayback`, named `haylen.InputPlayback` in messages, hands the steps of a recording back one at a time. Make one with [`input.newPlayback`](#inputnewplaybackrecording).

### input.newPlayback(recording)

Makes a playback of an [`InputRecording`](#inputrecording), standing before its first step.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')

local function replay(bytes)
    local playback = input.newPlayback(input.decodeRecording(bytes))
    local random = m.random(0)
    random:restore(playback.data)
    scene.push({
        fixedUpdate = function(self, step)
            if playback.finished then
                return
            end
            self.jumping = playback:mask(1) & 0x4 ~= 0
            playback:advance()
        end,
    })
end

return replay
```

### playback:mask(player)

Returns the buttons of a player, from `1`, on the current step, or `0` once the playback finished. A player outside the recording raises `The input recording has players from 1 to <n>.`.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}})
recording:write(1, 1)
recording:advance()
local playback = input.newPlayback(recording)
print(playback:mask(1)) -- 1
```

### playback:hash()

Returns the hash of the current step, or `nil` when the step has none or the playback finished.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}})
recording:advance(777)
local playback = input.newPlayback(recording)
print(playback:hash()) -- 777
```

### playback:advance()

Moves to the next step. It does nothing once the playback finished.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}})
recording:advance()
local playback = input.newPlayback(recording)
playback:advance()
print(playback.finished) -- true
```

### playback:seek(step)

Moves to a step, from `0` to the number of steps. Another step raises `The playback has steps from 0 to <n>.`.

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}})
for step = 1, 3 do
    recording:write(1, step % 2)
    recording:advance(step)
end
local playback = input.newPlayback(recording)
playback:seek(2)
print(playback:mask(1), playback:hash()) -- 1 3
```

### Properties

Every property of a playback is read-only.

| Property | Type | Meaning |
| --- | --- | --- |
| `step` | integer | The steps played so far. |
| `steps` | integer | The number of steps of the recording. |
| `finished` | boolean | Whether every step was played. |
| `data` | string | The string of the app that the recording keeps. |

```lua
local input = require('haylen.input')

local recording = input.newRecording({buttons = {'jump'}, data = 'seed 9'})
recording:advance()
local playback = input.newPlayback(recording)
playback:advance()
print(playback.step, playback.steps, playback.finished, playback.data) -- 1 1 true seed 9
```

## Events

The listeners of [`input.on`](#inputontype-fn-options) receive every input of the player as a table, at the start of the frame after it arrived. The changes of the window and the system, such as the app going to the background, reach the listeners of [`haylen.events`](events.md#engine-events) instead. The field `type` names the kind of the input, and the other fields depend on the kind. Positions and movements are in design coordinates. An input of a display that a plugin provides, such as the car display of CarPlay, carries the id of that display in `display`, with its positions in the points of that display, as the [input guide](../input/input.md#input-of-other-displays) explains. Key, character, mouse and touch inputs also carry `modifiers`, a table with the booleans `shift`, `control`, `alt` and `super` for the modifier keys held when the input happened.

| Type | Fields |
| --- | --- |
| `'keyDown'`, `'keyUp'` | The field `key` is the key name, or `'unknown'` for a key without one. The field `repeat` is `true` for the repeats of a held key. While a field of [`input.editText`](#inputedittextoptions) edits, the keys that type into it or edit it bring no such events. |
| `'character'` | The field `character` is the typed character as a UTF-8 string. |
| `'mouseDown'`, `'mouseUp'` | The field `button` is the mouse button name, and `x` and `y` are the position of the mouse. |
| `'mouseMove'` | The fields `x` and `y` are the position of the mouse. The fields `deltaX` and `deltaY` are the movement of this event, which keeps coming while the mouse is locked. A pen that hovers above the screen moves the mouse with the field `pen`. |
| `'mouseScroll'` | The fields `scrollX` and `scrollY` are the scroll, positive to the left and up. They are in points of the screen when `precise` is `true`, as a trackpad reports them, and in steps of a wheel otherwise. |
| `'rotary'` | The field `rotation` is how far the crown or the bezel of a watch turned, in steps of the device, positive clockwise. |
| `'touchBegan'`, `'touchMoved'`, `'touchEnded'`, `'touchCancelled'` | The field `touches` is a list of every finger with `id`, `x`, `y` and `changed`, which is `true` for the fingers that this event is about. A pen that touches the screen is a finger with the field `pen`. The field `resampled` is `true` for a move whose places the engine worked out for the frame, as [`input.setTouchResampling`](#inputsettouchresamplingenabled) describes. |
| `'textEdited'` | The field `field` is the id of the text field, a field of the UI or the one of [`input.editText`](#inputedittextoptions). The field `text` is what its native field holds, `selectionStart` and `selectionEnd` are the selection in code points, and `compositionStart` and `compositionEnd` are the text that an input method still composes, present only while it composes. |
| `'textAction'` | The field `field` is the id of the text field, and `action` is `'submit'`, `'next'`, `'previous'`, `'cancel'`, `'dismissed'`, or `'previousChoice'`, `'nextChoice'` and `'choose'` while the field of the app is `choosing`, or a move such as `'moveRowUp'` or `'extendRowUp'` while the field has [`rowMoves`](#inputedittextoptions), or `'undo'` and `'redo'` for the history that the UI keeps, or that the app keeps once it gives [`canUndo` or `canRedo`](#inputedittextoptions). |
| `'textCommand'` | The field `field` is the id of the text field, and `command` is the command that the person picked in the edit menu of the system: `'cut'`, `'copy'`, `'paste'` or `'selectAll'`. |
| `'textAutofilled'` | The field `field` is the id of the text field, and `text` is the whole value that the system filled into it from what it keeps, such as a saved password. The field may not be editing. |
| `'mouseEnter'`, `'mouseLeave'` | No other fields, but the field `pen` for a pen that comes near the screen or leaves it. |

The field `pen` is a table with the numbers `pressure`, `tiltX`, `tiltY` and `rotation`, which the [input guide](../input/input.md#pens) explains with what each platform reports.

The name `repeat` is a word of Lua, so read it as `e['repeat']`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        input.on('keyDown', function(e)
            if not e['repeat'] then
                print('Key ' .. e.key .. '.')
            end
        end, {owner = self})
        input.on('character', function(e) print('Typed ' .. e.character .. '.') end, {owner = self})
        input.on('mouseDown', function(e)
            if e.modifiers.shift then
                print('Shift click with ' .. e.button .. ' at ' .. e.x .. ', ' .. e.y .. '.')
            end
        end, {owner = self})
        input.on('mouseLeave', function() print('The mouse left the window.') end, {owner = self})
    end,
})
```

## Errors

| Message | Cause |
| --- | --- |
| `unknown value '<name>'` | A key, mouse button, gamepad button, gamepad axis, stick or motion sensor name does not exist. It comes inside a bad argument error. |
| `gamepad index out of range` | A gamepad index is outside `1` to `8`. It comes inside a bad argument error. |
| `Unknown option "<key>".` | An options table has a key that the function does not take, such as the options of `input.newActionMap`, `map.devices`, `input.setGestureSettings`, `input.addUser`, `input.rumble`, `input.rumbleDevice`, `input.emit`, `input.addGamepad`, `gamepad:write`, `input.startGamepadMotion`, `input.editText`, `input.emitGesture`, `input.glyph`, `input.addGamepadMapping`, `input.addSettings`, `input.setContext`, `map:setContext`, `map:play`, `map.directions` and `input.newRecording`. |
| `The gamepad dead zone must be at least 0 and below 1.` | The function `input.setGamepadDeadZone` or the `gamepadDeadZone` of `input.addSettings` got a value out of range. |
| `The gesture setting "<key>" must be a finite number from 0.` | The function `input.setGestureSettings` or the `gestures` of `input.addSettings` got a distance or a time that is negative or not finite. |
| `The settings of the gestures belong to the plugin "haylen.input.gestures", which the app removes. Keep that plugin in the "engine" section of "haylen.json".` | The function `input.setGestureSettings`, `input.gestureSettings` or `input.addSettings` with `gestures` ran in an app without the plugin `haylen.input.gestures`. |
| `A gamepad mapping needs the USB vendor id of the maker from 1 to 0xFFFF, not <vendor>.` | The `vendor` of `input.addGamepadMapping` is missing or out of range. The `product` raises the same kind of sentence. |
| `The scroll speed must be a positive number.` | The function `input.setScrollSpeed` or the `scrollSpeed` of `input.addSettings` got `0` or less. |
| `The motors of a rumble run from 0 to 1.` | The `low` or `high` of `input.rumble` or `input.rumbleDevice` is out of range. |
| `The virtual controls with the prefix "<prefix>" are paired with user <id> already. Give each user a "virtualPrefix" of its own.` | Two users read the virtual controls with one prefix, so the touch controls of one would drive the other. |
| `The gamepad <n> is paired with user <id> already.` | The function `input.addUser` or the property `user.devices` named a gamepad that another user holds. The keyboard and the mouse raise the same sentence with their names. |
| `The user <id> was removed or its owner ended.` | A property of a `User` was read after the user was removed. |
| `The input <n> of "input.emit" is no table. Post each input as a table, such as {type = 'keyDown', key = 'space'}.` | An entry of the list of `input.emit` is not a table. |
| `Every input of "input.emit" names its "type", such as "keyDown", "mouseMove" or "touchBegan".` | An input of `input.emit` has no `type` string. |
| `An app posts the inputs "keyDown", "keyUp", ... and the type of an input names none of them.` | The `type` of an input of `input.emit` is no input of the player. |
| `The input "<type>" takes no field "<field>".` | An input of `input.emit` has a field of another type, such as `x` on a key. |
| `The input "<type>" names its "<field>", ...` | An input of `input.emit` lacks its `key` or its `touches`, or a `character` input lacks its `character`. |
| `The input "<type>" names "x" and "y" together, and "deltaX" and "deltaY" together.` | An input of `input.emit` has only one of a pair. |
| `The places, moves, scrolls and turns of the input "<type>" are finite numbers.` | A place, move, scroll or turn of `input.emit` is not finite. |
| `An input of fingers holds from 1 to 10 fingers.` | The `touches` of an input of `input.emit` are empty or hold more than 10 fingers. |
| `The field "character" of an input is a text of one character, such as "a" or "é".` | The `character` of an input of `input.emit` is not one character. |
| `A gamepad has no button "<name>". ...` | The `buttons` of `gamepad:write` name a button that does not exist. The axes raise the same sentence with `axis`. |
| `The axis "<name>" of a virtual gamepad runs from <lowest> to 1.` | An axis of `gamepad:write` is out of range. |
| `The virtual gamepad was removed or its owner ended.` | A method or property of a `VirtualGamepad` ran after it was removed. |
| `A rumble lasts a positive number of seconds.` | The `duration` of `input.rumble` or `input.rumbleDevice` is not positive. |
| `The path "<path>" names no control. Write a path as "<layout>/control", such as "<wheel>/steer".` | A path of `input.control`, `input.controlDown`, `input.controlPressed` or `input.controlReleased` is not a layout in angle brackets and a control. |
| `The device <id> was removed or its owner ended.` | The device of `input.rumbleDevice` left. |
| `A source of an action needs the name of the action.` | The `action` of `input.addActionSource` is empty. |
| `A source of an action needs the layouts of the devices that it stands in for.` | The `layouts` of `input.addActionSource` are empty. |
| `The layouts of a source of an action are names of layouts of devices, and entry <n> is not one.` | An entry of the `layouts` of `input.addActionSource` is not a string. |
| `A text field needs its "text" as a string.` | The function `input.editText` got no `text` string. |
| `The selection of a text field must run from 0 to the length of its text, with "selectionStart" not past "selectionEnd".` | The function `input.editText` got a bad selection. |
| `The option "<option>" of a text field must be <names>.` | The `keyboard`, `returnKey` or `autocapitalize` of `input.editText` names an unknown value. |
| `The option "sensors" of the motion of gamepads must be a list of sensor names, such as {'accelerometer', 'gyroscope'}.` | The `sensors` of `input.startGamepadMotion` is not a list. |
| `The motion of gamepads needs at least one sensor, such as "accelerometer".` | The `sensors` of `input.startGamepadMotion` is empty. |
| `The type of a gesture must be a word in camel case, such as "circle", not "<type>".` | A type of `input.addRecognizer` is not a word in camel case. |
| `The gesture type "<type>" belongs to another recognizer already.` | A type of `input.addRecognizer` is a type of the engine or of another recognizer. |
| `A recognizer names at least one type of gesture that it emits.` | The types of `input.addRecognizer` are empty. |
| `The types of a recognizer are the names of its gestures, and entry <n> is not one.` | The types of `input.addRecognizer` hold something other than a string. |
| `No recognizer emits gestures of the type "<type>". Add a recognizer that names it first.` | The function `input.emitGesture` got a type that no recognizer names. |
| `The press threshold must be above 0 and at most 1.` | The function `input.setPressThreshold` or the property `map.pressThreshold` got a value out of range. |
| `Expected the action map to be a JSON object.` | An action map document is not a table with string keys. |
| `Expected an action to be a JSON object.` | An entry of the `actions` list is not a table with string keys. |
| `Unknown key "<key>" in the action map.` | An action map document has a key other than `actions` and `contexts`. |
| `Unknown key "<key>" in an action.` | An action has a key other than `name`, `type`, `buffer`, `trigger`, `context` and the binding lists. |
| `The action map needs a list of actions.` | An action map document has no `actions` list. |
| `An action needs a name and a type.` | An action lacks a string `name` or `type`. |
| `The type of an action must be "button", "axis" or "vector", not "<type>".` | An action has another type. |
| `The "<list>" of an action must be a list of bindings.` | A binding list is not a list. |
| `The input binding "<binding>" is invalid. Use a binding such as "key:space", "mouse:left", "button:south", "axis:leftX+", "stick:left", "tilt:x+", "rotary:clockwise" or "<wheel>/steer".` | A binding is not a string in one of the forms of [Bindings](#bindings). |
| `Unknown key "<key>" in an input binding.` | A binding table has a key other than `binding`, `deadZone`, `outerDeadZone`, `angularDeadZone`, `curve`, `scale`, `invertX` and `invertY`. |
| `The "<key>" of an input binding must be a number from <lowest> to <highest>.` | The `deadZone`, the `outerDeadZone`, the `angularDeadZone`, the `curve` or the `scale` of a binding is out of its range. |
| `The "deadZone" and the "outerDeadZone" of the input binding "<binding>" must add up to less than 1.` | The two dead zones of a binding leave no range between them. |
| `Only a stick has a direction, so the input binding "<binding>" takes no "angularDeadZone".` | A binding other than a stick has an `angularDeadZone`. |
| `The "<key>" of the input binding "<binding>" must be true or false.` | The `invertX` or `invertY` of a binding is no boolean. |
| `Only a stick turns the sign of an axis, so the input binding "<binding>" takes no "<key>".` | A binding that is no stick has `invertX` or `invertY`. |
| `The <type> action "<name>" does not read "<list>".` | An action has a binding list that its type never reads. |
| `The vector action "<name>" takes only sticks in "bindings", not "<binding>".` | The `bindings` of a vector action hold something other than a stick. |
| `The action name "<name>" is used by more than one action.` | Two actions of a document have the same name. |
| `The buffer of an action must be a number of seconds from 0.` | The `buffer` of an action is not a number, or is negative. |
| `The trigger of an action must be an object, such as {"type": "hold", "seconds": 0.5}.` | The `trigger` of an action is not a table with string keys. |
| `Unknown key "<key>" in the trigger of an action.` | A trigger has a key other than `type`, `seconds`, `actions` and `priority`. |
| `The type of a trigger must be "press", "release", "hold", "tap", "doubleTap", "chord", "sequence" or the name of a trigger that a plugin adds, such as "fighting.charge".` | A trigger has no type or another type. |
| `The trigger "<trigger>" of a plugin takes no "actions" and no "priority".` | A trigger of a plugin has `actions` or a `priority`. |
| `The "seconds" of the trigger "<trigger>" must be a number from 0.` | The `seconds` of a trigger of a plugin are negative or not a number. |
| `A "<type>" trigger needs "seconds", a number above 0.` | A `'hold'`, `'tap'` or `'doubleTap'` trigger lacks its seconds, or they are not above `0`. |
| `A "<type>" trigger takes no "seconds".` | A trigger of another type has `seconds`. |
| `A "sequence" trigger needs "seconds", a number from 0 that its presses fit in.` | A sequence lacks its seconds, or they are negative. |
| `Only a "chord" and a "sequence" trigger take "actions".` | A trigger of another type has `actions`. |
| `A "chord" trigger needs "actions", a list of the names of the actions that are down with it.` | A chord lacks its actions, or they are not a list of names. |
| `A "sequence" trigger needs "actions", a list of the names of the actions that it presses in order.` | A sequence lacks its actions, or they are not a list of names. |
| `Only a "sequence" trigger takes "priority".` | A trigger of another type has a `priority`. |
| `The priority of a "sequence" trigger must be a whole number.` | The `priority` of a sequence is not a whole number. |
| `The sequence action "<name>" takes no bindings, since the actions it names press it.` | A sequence action has `bindings`. |
| `The sequence of the action "<name>" names the action itself. Name the actions that it presses in order.` | The `actions` of a sequence hold its own name. |
| `The trigger of the action "<name>" names more than 16 actions.` | A chord or a sequence names more than 16 actions. |
| `The directions of the action map name the "back" and the "forward" actions, such as {"back": "left", "forward": "right"}.` | The `directions` of an action map document are not a table with exactly `back` and `forward`. |
| `The directions of the action map name two different actions, the back and the forward one.` | The [`directions`](#mapdirections) of a map lack a name or name one action twice. |
| `The input recording has no player <n>.` | The `player` of [`map:play`](#mapplayplayback-options) is past the players of the recording. |
| `Only a button action takes a trigger, so the <type> action "<name>" takes none.` | An axis or a vector action has a trigger. |
| `The chord of the action "<name>" names the action itself. Name the other actions that are down with it.` | A chord names its own action. |
| `The context of an action must be the name of a context of the map.` | The `context` of an action is not a name. |
| `The action "<name>" belongs to the context "<context>", which the action map does not have. Add it with "setContext" first.` | The function `input.defineAction` or the method `map:define` got an action of a context that the map does not have. |
| `The action "<name>" belongs to the context "<context>", which the action map does not declare in "contexts".` | An action of a document joins a context that its `contexts` list lacks. |
| `The contexts of the action map must be a list, such as [{"name": "driving", "priority": 10}].` | The `contexts` of a document are not a list. |
| `Expected a context of the action map to be a JSON object.` | An entry of the `contexts` list is not a table with string keys. |
| `Unknown key "<key>" in a context of the action map.` | A context has a key other than `name`, `priority` and `enabled`. |
| `A context of the action map needs a name.` | A context of a document, of `input.setContext` or of `map:setContext` has no name or an empty one. |
| `The priority of the context "<name>" must be a whole number.` | The `priority` of a context is not a whole number. |
| `The "enabled" of the context "<name>" must be true or false.` | The `enabled` of a context is no boolean. |
| `The context name "<name>" is used by more than one context.` | Two contexts of a document have the same name. |
| `The context "<name>" still holds the action "<action>". Remove its actions first.` | The function `input.removeContext` or the method `map:removeContext` named a context that an action joins. |
| `The action map has no event "<event>". Its events are "pressed" and "released".` | The method `map:on` names an event that an action map lacks. |
| `The "gamepad" of an action map must be an index from 1 to 8, or false for none.` | The `gamepad` of `input.newActionMap` or of `map.devices` is not a gamepad index or `false`. |
| `The list of the buttons of a step holds action names, and entry <n> is not one.` | The list of `map:stepButtons` holds something other than a string. |
| `at most 32 actions fit in the buttons of a step` | The list of `map:stepButtons` is longer than 32. It comes inside a bad argument error. |
| `the buttons of a step are an integer of 32 bits` | The mask of `recording:write` is negative or does not fit in 32 bits. It comes inside a bad argument error. |
| `An input recording needs from 1 to 32 buttons.` | The `buttons` of `input.newRecording` are empty or more than 32. |
| `An input recording needs from 1 to 16 players.` | The `players` of `input.newRecording` are out of range. |
| `The names of an input recording have at most 255 bytes.` | A button name of `input.newRecording` is longer. |
| `The data of an input recording has at most 1048576 bytes.` | The `data` of `input.newRecording` is longer. |
| `The input recording has players from 1 to <n>.` | The method `recording:write` or `playback:mask` got another player. |
| `a step hash is an integer of 32 bits` | The hash of `recording:advance` is negative or does not fit in 32 bits. It comes inside a bad argument error. |
| `The mask of a step presses a button that the input recording does not have.` | The mask of `recording:write` has a bit for a button past the last one of the recording. |
| `An input recording holds at most 67108864 steps.` | The method `recording:advance` would close one step too many. |
| `The input recording is malformed: <reason>.` | The bytes of `input.decodeRecording` are not a whole recording, or a step presses a button that the recording does not name. |
| `The recording belongs to another app.` | The function `input.decodeRecording` got a recording of another app. |
| `The recording was made at <rate> fixed steps a second, and the app runs at <rate>.` | The function `input.decodeRecording` got a recording made at another fixed rate. |
| `The playback has steps from 0 to <n>.` | The method `playback:seek` got another step. |
| `The field "touches" of an input is a list of fingers, such as {{id = 1, x = 100, y = 200}}.` | The `touches` of an input of `input.emit` are not a list. |
| `The finger <n> of an input is no table. Name each finger as {id = 1, x = 100, y = 200}.` | The `touches` of an input of `input.emit` hold another value. |
| `The place of the finger <n> of an input is a pair of finite numbers.` | The `x` or the `y` of a finger of `input.emit` is not finite. |
| `The field "modifiers" of an input is a table of the modifier keys it holds, such as {shift = true}.` | The `modifiers` of an input of `input.emit` are not a table. |
| `The button "<name>" of a virtual gamepad is true while it is down and false while it is up.` | A button of `gamepad:write` is not a boolean. |
| `The axis "<name>" of a virtual gamepad is a number.` | An axis of `gamepad:write` is not a number. |
