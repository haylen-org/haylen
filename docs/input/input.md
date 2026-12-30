# 🎮 Input

This guide explains how a Haylen app reads its players. It covers the action map that gameplay reads and the timing of presses. It covers every device the engine supports: keyboards, mice, touch screens, gamepads with their motion sensors and touchpads, and TV remotes. It also covers on-screen controls, how the game and the UI share the same devices, local multiplayer, sequences of moves and recorded replays. Read it before you write the controls of a game or a screen that players drive with a gamepad or a remote. The [`haylen.input` reference](../lua-api/input.md) lists every function, binding, event and error.

## Two levels of input

The module [`haylen.input`](../lua-api/input.md) gives an app two levels of input.

- The **devices** level reports each device as it is: which key is down, where the mouse is, which fingers touch the screen, how far a stick leans.
- The **action map** sits on top. It gives names to gameplay actions, such as `move` or `attack`, and binds each one to any number of keys, mouse buttons, gamepad controls and on-screen controls.

All gameplay input goes through the action map. Gameplay code reads `input.pressed('attack')` and never asks which device pressed it, so it works with every device and every platform without extra code. The UI reads the devices through its own focus navigation, which works with every device too. Menus, tools and text entry read the devices directly when they need them.

This app moves a circle with every device and flashes it at each attack. Make an app with `haylen app new my-game`, put this in its `source/main.lua` in the place of what is there and start it with `haylen app run my-game`:

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

-- One action for every device: keys, a gamepad, a TV remote and an on-screen stick.
input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left', 'virtualStick:move'}},
    {name = 'attack', type = 'button', bindings = {'key:space', 'mouse:left', 'button:south', 'virtual:attack'}},
}})

scene.push({
    x = 960,
    y = 540,
    flash = 0,
    update = function(self, dt)
        local dx, dy = input.vector('move')
        self.x = self.x + dx * 400 * dt
        self.y = self.y + dy * 400 * dt
        self.flash = math.max(0, self.flash - dt)
        if input.pressed('attack') then
            self.flash = 0.15
        end
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawCircle(self.x, self.y, 60, self.flash > 0 and '#FFFFFFFF' or '#FFF2B23A')
    end,
})
```

The arrows, WASD, a stick and the directional pad of a gamepad move the circle, and Space, a click or the bottom button of the gamepad makes it flash. The names that start with `virtual` belong to controls on the screen, which [touch controls](#touch-controls-and-virtual-inputs) add for phones.

A few words come back on this page:

- A **binding** ties an action to one control of a device, such as `key:space`.
- A **press** is the moment a control goes down, and a **release** the moment it comes up. Both are frame edges, which are true in one frame alone. That a control is **down** is a state, which stays true while it is held.
- The **focus** is the place that the keyboard, a gamepad or a remote acts on, such as one button of a menu.
- A **fixed step** is an update of the same length each time, 60 in a second by default, in which physics and other simulations advance.

For a first game, read [the action map](#the-action-map) up to loading and reading actions, then [touch controls](#touch-controls-and-virtual-inputs) if it runs on phones, and [UI and gameplay input](#ui-and-gameplay-input) once it has a menu. The section on [every device](#every-device) is there to look things up.

## Frame timing

The engine reads the events that arrived since the last frame once, at the start of every frame. Then it updates the devices, the gamepads, the gestures and the action map. A frame edge, such as `input.keyPressed`, `input.mouseReleased`, `input.gamepadPressed` or the action state `input.pressed`, stays true for that whole frame, in every scene callback. On the next frame it is false again.

- Read frame edges in `update`. The hook `fixedUpdate` can run zero times or several times in one frame, so it could miss an edge or see it twice.
- In `fixedUpdate`, read actions with `input.stepPressed`, `input.stepReleased` and `input.stepDown`. At the start of every fixed step, the engine moves the edges that arrived since the step before into the state of the step. So each press reaches exactly one step, the first one after it, whatever the frame rate. A tap shorter than a step still holds its action for one step. What a step sees never depends on the frame rate, which simulations, replays and games exact to the step need.
- The function `input.consumePress(action)` returns `true` once per press, in `update` or in `fixedUpdate`. The `buffer` of an action keeps a press ready for that many seconds of fixed steps. This is the usual jump buffer: a jump pressed just before landing still jumps.
- When the window loses the focus or the app is suspended, the keys, modifier keys and mouse buttons that are held are released in that frame. Touches and gestures in progress are cancelled, without taps or swipes. So a player never comes back to a stuck key.
- A press never gets lost between two frames, also when a slow device draws few of them. A key or a button that goes down and up again within one frame is down for that frame. One that is let go and pressed again within one frame tells both edges in that frame, `input.released` and `input.pressed`, while its action stays down, and the listeners and the fixed steps hear the release before the press.
- Positions are in design coordinates, the space that `design` of `haylen.json` sets. The [rendering guide](../graphics/rendering.md) shows how design coordinates map to the screen.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'jump', type = 'button', bindings = {'key:space', 'button:south'}, buffer = 0.12},
    {name = 'move', type = 'vector', left = {'key:left'}, right = {'key:right'}, bindings = {'stick:left'}},
}})

scene.push({
    x = 0,
    velocity = 0,
    grounded = true,
    -- The simulation runs in fixed steps, so it reads the step state of the actions.
    fixedUpdate = function(self, step)
        local dx = input.vector('move')
        self.x = self.x + dx * 240 * step
        if self.grounded and input.consumePress('jump') then
            self.velocity = -520
            self.grounded = false
        end
        if input.stepReleased('jump') and self.velocity < 0 then
            self.velocity = self.velocity * 0.5
        end
    end,
})
```

### The time of an input

Every input carries the moment when the system took it, not the moment when the engine read it. In C++ this is `platform::Event::time`, in nanoseconds of `platform::InputClock`, the steady clock that times the input of every platform. The UI measures the speed of a finger from these times, so a fling never depends on the frame rate or on a late frame.

| Platform | Source of the time |
| --- | --- |
| macOS, Windows, Linux, iOS, iPadOS, Mac Catalyst, tvOS and visionOS | The timestamp of the event of SDL. |
| Android | The time of the motion event, with each sample that the system batched since the last frame as an input of its own. |
| Web | The `timeStamp` of the event of the browser, with each sample that the browser joined into one event as an input of its own where it reports them. |

An input without a time, such as one that a plugin or an app sends, counts as taken when the engine receives it. C++ code that hands the engine an input stamps it with the clock:

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/InputClock.hpp"

namespace app {

class Knock final {
  public:
    // Presses the screen at a place in pixels, as a device that the system read `age` nanoseconds ago.
    static void press(haylen::core::Engine& engine, haylen::math::Vec2 place, std::int64_t age) {
        haylen::platform::Event event;
        event.type = haylen::platform::Event::Type::TouchBegan;
        event.time = haylen::platform::InputClock::ago(age);
        event.touchCount = 1;
        event.touches[0] = {.id = 1, .position = place, .changed = true};
        engine.handleEvent(event);
    }
};

} // namespace app
```

### The path of a touch

A finger moves over the glass, and a moment later a list moves under it. This section follows one touch from the system to the display on phones and tablets.

| Step | iOS and iPadOS | Android |
| --- | --- | --- |
| The system hands the touch over | UIKit [delivers touches at about 60 times a second](https://developer.apple.com/documentation/uikit/getting-high-fidelity-input-with-coalesced-touches) on the main thread, which also plays the frames. | Android [batches the samples](https://developer.android.com/reference/android/view/MotionEvent) of a moving finger for its own views. The engine asks for each one as it comes, with [`requestUnbufferedDispatch`](https://developer.android.com/reference/android/view/View#requestUnbufferedDispatch(android.view.MotionEvent)), from the press until the finger lifts. |
| Samples between two frames | A screen that reads the finger more often joins the extra samples into one touch that holds the last place. The engine takes that place. | Each sample is an input of its own with its own time, also where Android still batched some. |
| The frame that takes it | The first frame that starts after the touch arrived. A frame starts at a refresh of the display and takes every touch that waits. | The same. |
| The place that the frame shows | The newest one. | The place of the finger 5 ms before the refresh of the frame, between the two samples around that moment. When the newest sample is older, the engine goes on in the same direction, by half the time between the last two samples and never by more than 8 ms. A finger whose next sample is overdue rests at its last one. So a steady finger moves by equal steps, although the screen and the display keep different times. |
| The distance before a list moves | 10 points, as `system.info().touchSlop` tells. The lists of the system left out the same 10 points in our films. | The distance that the system tells, [`getScaledTouchSlop`](https://developer.android.com/reference/android/view/ViewConfiguration#getScaledTouchSlop()). |
| Pictures between the frame and the display | The layer of the window keeps three drawables, [the default of the system](https://developer.apple.com/documentation/quartzcore/cametallayer/maximumdrawablecount): one shows, and the others wait or are being drawn. | A Vulkan window has four images, and the Android Frame Pacing library decides at which refresh each one shows, as [paced frames on Android](../graphics/rhi.md#paced-frames-on-android) explains. |

The place of the frame holds for everything that a finger moves, since the input of the engine works it out before anything reads it: a list, a slider, a sheet, a touch stick, a pinch, a camera, the fingers of `input.touches` and an app that runs inside the app. The two fingers of a pinch show at the same moment. The places where a finger lands and lifts stay exact, and the speed of a fling reads the samples of the screen alone. Android does the same itself for the windows of [outputs](../platform/displays.md) on other displays. On iPhones, iPads, the web, Windows and Linux, no refresh tells the engine the time of the frame, so the frame shows the newest place. An app turns this off with [`input.setTouchResampling`](../lua-api/input.md#inputsettouchresamplingenabled) or the key `input.touchResampling` of `haylen.json`, such as for drawing, and then hears every touch at once.

The distance before a list moves comes off once. After it, the list keeps the same distance to the finger until the finger lifts, as [scroll areas](../ui/ui.md#scrolling-with-wheels-and-trackpads) describes.

These are our measurements, all on displays of 60 refreshes a second. One refresh lasts 16.7 ms.

| Device | Measured | Haylen | List of the system |
| --- | --- | --- | --- |
| iPhone 13 | The age of the input on the screen, `frame.inputAge`, with little work in each frame | 36 to 37 ms | No number, since the system tells none. |
| iPad 6 | The same | 31 to 33 ms | No number, since the system tells none. |
| iPhone 13 and iPad 6 | How far the list stays behind the finger in a film of both lists, at 150 and 400 points a second | 0 pictures | 0 pictures |
| Phone with an Adreno 610 and Android 10 | The time from the touch to the picture that shows it, at 600 pixels a second | 54 ms | 38 ms |

The touches of these measurements came from a program that hands them to the system, at the same speed each time. So the numbers leave out the time that the glass itself takes. On that Android phone, a finished picture waits one refresh longer than one of the system, since the library plans each picture two refreshes ahead for frames that take the processor and the GPU more than about 11 ms together.

What an app can do about it:

- Keep the work of a frame short. A frame that ends after its refresh shows its touch one refresh later, and [a late frame on Metal](../graphics/rhi.md#a-late-frame-on-metal) can keep the frames after it late too. The function [`debug.stats`](../lua-api/debug.md#debugstats) tells the time of the frames.
- Leave `window.frameRate` out while the person drags. An app that asks for 30 frames a second takes a touch up to 33 ms after it came, instead of up to 17 ms.
- Read `frame.inputAge` of `debug.stats` on your own device. It counts from the moment when the frame read its input until the display showed it.

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')

timer.every(1, function()
    local frame = debug.stats().frame
    if frame.inputAge then
        print(string.format('Frame %.1f ms, input on the screen after %.1f ms.', frame.average * 1000, frame.inputAge * 1000))
    end
end)
```

## The action map

The action map names the gameplay actions and binds each one to any number of inputs. The engine updates the actions once at the start of every frame, in the order they were defined, so every scene of that frame sees the same state.

### Kinds of actions

An action has one of three types. Each type mixes its bindings into a value in its own way.

- A **button** action, such as `jump`, takes the strongest of its bindings, from `0` to `1`. It is down while that value is at least the press threshold, `0.5` by default.
- An **axis** action, such as `throttle`, has `positive` and `negative` bindings. Its value is the strongest positive binding minus the strongest negative binding, from `-1` to `1`.
- A **vector** action, such as `move`, has `up`, `down`, `left` and `right` bindings, and sticks in `bindings`. Its direction is right minus left and down minus up, plus every stick, cut to a length of `1`.

Digital bindings, such as keys and buttons, count as `0` or `1`. Analog bindings, such as triggers and stick axes, count by how far they are pushed. A vector action bound to keys moves at full speed in straight lines and at the same speed on diagonals, because the sum is cut to a length of `1`. A stick bound to a button action counts by how far it leans. The reference lists the [action types](../lua-api/input.md#action-types) with their binding lists.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'jump', type = 'button', bindings = {'key:space', 'button:south', 'virtual:jump'}},
    {name = 'throttle', type = 'axis', positive = {'key:up', 'axis:rightTrigger+'}, negative = {'key:down', 'axis:leftTrigger+'}},
    {name = 'move', type = 'vector', left = {'key:a'}, right = {'key:d'}, up = {'key:w'}, down = {'key:s'}, bindings = {'stick:left', 'virtualStick:move'}},
}})

scene.push({
    update = function(self, dt)
        print(input.down('jump'), input.value('throttle'), input.vector('move'))
    end,
})
```

### Bindings

A binding is a string with a source and a name, such as `key:space`, `mouse:left`, `button:south`, `axis:rightTrigger+`, `stick:left`, `virtual:attack` or `virtualStick:move`, or the path of a control of a [device of a plugin](#devices-of-plugins), such as `<wheel>/steer+`. A binding may carry modifiers, such as dead zones, a curve, a scale and the inversion of the axes of a stick, which shape what it reads before the action takes it, as [sticks](#sticks) explains. Gamepad buttons have names by their place, so `button:south` is the bottom face button whatever its label says. Gamepad bindings read every connected gamepad and take the strongest, unless the action map of a [player](#local-multiplayer) picks one gamepad or none. The reference lists every [binding form](../lua-api/input.md#bindings), every [key name](../lua-api/input.md#key-names) and every [gamepad name](../lua-api/input.md#gamepad-names).

Many keyboards cannot report every set of keys held at once. A third or fourth key pressed together with some others never arrives, which players call ghosting. So keep the keys that one player holds together apart in the default bindings, such as WASD with the space bar, or the arrows with the right Control key. Let players pick keys their keyboard reports, as [remapping](#remapping) shows. The test `INP-001` of the test project shows every key that the keyboard reports, which tells whether a set of keys reaches the app.

### Sticks

A thumb never pushes a stick exactly forward. The push is off by some degrees, and it trembles. A character that takes every push as it is walks a little to the side, and the player corrects without end. Four modifiers of a binding make a stick calm, and none of them acts unless the binding asks for it.

- The `angularDeadZone` takes a push close to an axis as a push along that axis. With `0.26`, about 15 degrees, a push that is nearly forward goes straight forward. Give it to every stick that walks, drives or turns a view.
- The `outerDeadZone` takes the last part of the way as the whole push, for sticks that do not reach their end.
- The `curve` makes a stick fine around its middle. Give a curve near `2` to a stick that turns a view or aims.
- The `deadZone` adds to the dead zone of the gamepad, which already drops the small lean of a stick at rest.

```lua
input.loadActions({actions = {
    {name = 'move', type = 'vector', bindings = {
        {binding = 'stick:left', outerDeadZone = 0.05, angularDeadZone = 0.26},
        {binding = 'virtualStick:move', angularDeadZone = 0.26},
    }},
    {name = 'look', type = 'vector', bindings = {{binding = 'stick:right', angularDeadZone = 0.17, curve = 1.8}}},
}})
```

Leave the `angularDeadZone` out where the direction itself is the aim, such as the heading of a plane or the aim of a weapon with a stick.

A third-person camera that turns by itself needs care too. The walk goes where the camera looks, so a camera that turns with every push to the side bends the walk, and the walk turns the camera again, until the player runs in a circle. Turn the camera by itself only while the push goes clearly to the side, slowly, and never while the player walks ahead or along a diagonal.

### Loading actions

An action map document is a table, or a JSON file, with an `actions` list. Each action has a `name`, a `type` and the binding lists of its type. Keep the actions of an app in a file of its `content` folder, and load it with `input.loadActions(path)` before the first scene. The function also takes a table. It replaces the whole map, and it changes nothing when the document is not valid. Mistakes raise errors that name the problem, such as a binding with a misspelled key, and the [errors of `haylen.input`](../lua-api/input.md#errors) list every message.

```json
{
    "actions": [
        {"name": "jump", "type": "button", "bindings": ["key:space", "button:south", "virtual:jump"], "buffer": 0.12},
        {"name": "move", "type": "vector", "left": ["key:a", "key:left"], "right": ["key:d", "key:right"], "bindings": ["stick:left", "virtualStick:move"]}
    ]
}
```

```lua
local input = require('haylen.input')

input.loadActions('input/actions.json')
print(table.concat(input.actionNames(), ', '))
```

Single actions change at run time too. The function `input.defineAction(action)` adds an action, or replaces the action with the same name in its place. The functions `input.removeAction(name)` and `input.clearActions()` remove actions, and `input.saveActions()` returns the whole map as a document. The function `input.setPressThreshold(value)` changes the value at which every action counts as down.

### Reading actions

Read actions in `update` with five functions:

- `input.down(action)` is `true` while the action is down.
- `input.pressed(action)` is `true` in the frame the action went down, also when it went down again after it was let go within the frame.
- `input.released(action)` is `true` in the frame the action went up, also when it is down again already.
- `input.value(action)` is the value of the action.
- `input.vector(action)` is the direction of a vector action, as two numbers.

An action name that was never defined reads as up and `0`. So code can read optional actions without checks.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    charge = 0,
    update = function(self, dt)
        if input.down('fire') then
            self.charge = math.min(1, self.charge + dt)
        end
        if input.released('fire') then
            print('Shot with a charge of ' .. self.charge .. '.')
            self.charge = 0
        end
    end,
})
```

### Hearing actions

Gameplay asks for its actions in every frame, which reads well next to the movement that they drive. A menu, a tutorial or a prompt cares for the moment alone, so it listens instead. The method [`map:on(event, listener, {owner})`](../lua-api/input.md#maponevent-listener-options) calls a function for every action of a map that goes down, `'pressed'`, or up, `'released'`, with the name of the action and what it read. The default map is `input.actions()`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        input.actions():on('pressed', function(edge)
            if edge.action == 'attack' then
                print('The tutorial goes on.')
            end
        end, {owner = self})
    end,
})
```

The listeners run once every map updated, before the scenes update, so a listener may change the maps, such as turning on the context of a car as the player enters it. An action that is down when its context turns off, or when the window loses the focus, goes up, and the listeners hear that release as any other. A press that the UI takes is no event. Sequences and played recordings press in fixed steps alone, so a game reads those with `consumePress` or `stepPressed`.

### Triggers and contexts

One key often does more than one thing. A tap of `E` opens a door and holding it drops the item in hand, or `Control` and `S` together save while `S` alone walks back. A trigger says how the bindings of a button action press it: as they go down, as they let go, after a hold, on a quick tap, on a double tap, only together with other actions, a chord, or after a sequence of other actions on fixed steps. So the code reads `input.pressed('drop')` and never counts seconds itself. The reference lists every [trigger](../lua-api/input.md#triggers) with its keys.

A plugin adds triggers of its own through the registry `haylen.input.Triggers` of the contract, such as a charge of a fighting game that presses once the button let go after it stayed down long enough. Each one has a name of the id of its plugin and a word, such as `fighting.charge`, which an action names as the `type` of its `trigger`, with optional `seconds` that the trigger reads. In every update the map hands the trigger what the bindings of the action did, whether they are down, the seconds they stayed down, the seconds of the frame and of the action, and one number that it keeps for the action between the updates, and the trigger answers whether the action is down and the number to keep. Triggers stay native, since they run for every action that names them in every update, so scripts read the presses of their actions. In C++, `input::Input::getTriggers()` holds them and `input::Triggers::add` takes the name, a function and a `core::Lifetime`.

```cpp
input::Input& input = engine.getService<input::Input>();
input.getTriggers().add("fighting.charge", [](const input::Triggers::Frame& frame) {
    const bool charged = frame.memory >= frame.seconds;
    return input::Triggers::Press{.down = !frame.bound && charged, .memory = frame.bound ? frame.boundSeconds : 0.0};
}, getLifetime());
```

Contexts let one control mean different things in different moments, such as the south button that jumps on foot and brakes in a car. Each context has a priority and can turn on and off. An enabled context of a higher priority takes the controls that its actions bind from the actions of lower priorities, and the actions of a disabled context read as up. A control held while a context changes presses nothing until the player lets it go, so the button that entered the car never brakes it. The reference explains [contexts](../lua-api/input.md#contexts) in full.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({
    contexts = {{name = 'car', priority = 10, enabled = false}},
    actions = {
        {name = 'jump', type = 'button', bindings = {'key:space', 'button:south'}},
        {name = 'brake', type = 'button', bindings = {'key:space', 'button:south'}, context = 'car'},
        {name = 'use', type = 'button', bindings = {'key:e', 'button:west'}, trigger = {type = 'tap', seconds = 0.25}},
        {name = 'drop', type = 'button', bindings = {'key:e', 'button:west'}, trigger = {type = 'hold', seconds = 0.6}},
    },
})

scene.push({
    driving = false,
    update = function(self, dt)
        if input.pressed('use') then
            self.driving = not self.driving
            input.setContext('car', {priority = 10, enabled = self.driving})
        end
        if input.pressed('drop') then
            print('Dropped the item.')
        end
    end,
})
```

### Remapping

A controls screen lets the player pick their own bindings. Read an action with `input.actionDefinition(name)`, swap one binding and define it again with `input.defineAction`. The [`keyCapture`](../lua-api/ui.md#uikeycaptureproperties) control of the UI listens for the next key, mouse button, gamepad button or axis and reports it as a binding string. The module [`haylen.preferences`](../lua-api/preferences.md) keeps a remapped map across launches. The function `preferences.capture()` stores it under `input.actions`, and `preferences.apply()` loads it back. So an app loads its default actions first, and calls `preferences.apply()` afterwards.

```lua
local input = require('haylen.input')
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

input.loadActions('input/actions.json')
preferences.apply()

ui.mount(ui.settingsRow{
    label = 'Jump',
    ui.keyCapture{value = input.actionDefinition('jump').bindings[1], onChange = function(event)
        local jump = input.actionDefinition('jump')
        jump.bindings[1] = event.value
        input.defineAction(jump)
        preferences.capture()
        preferences.save()
    end},
})
```

### Sources of actions

Some systems keep bindings of their own and let the person move an action to another button in their own screens, such as the action set of OpenXR that an [XR session](../xr/input.md#actions-of-the-app) makes from the action map, whose runtime shows the actions of the app by name. Such a system adds a source of the action with `input.addActionSource(action, layouts, {owner})`, which names the layouts of the devices that it stands in for, and sets what it reads in every frame with `source:update(value, vector)`. While the source is there, every action map reads the action from the source in place of its bindings to the controls of those layouts, so a button that the person moved away no longer presses it, while its other bindings, such as keys, still read. A source ends with its owner or with `source:remove()`, and the action reads its bindings again. In C++, `input::Input::getActionSources()` holds them, `input::ActionSources::add` takes the action, the layouts and a `core::Lifetime` that ends the source with the plugin that added it, and `update` and `remove` take the number that it returns. Plugins of any language add theirs through the registry `haylen.input.ActionSources` of the contract, whose sources the input reads in every frame just before the action maps.

```lua
local input = require('haylen.input')

local source = input.addActionSource('brake', {'pedals'}, {owner = self})

function self:update(dt)
    source:update(self.system:read('brake'))
end
```

### Action maps from plugins

The engine part of a plugin, in C or any language that calls C, works with the action maps through the service `haylen.input.ActionMaps`. It reads and hears the actions of the app, and it makes maps of its own, such as the controls of a photo mode that a camera plugin brings.

Every function takes the handle of a map. The handle `0` is the default map of the app, which `input.actions()` returns to scripts. The function `create` makes a map with the devices that it reads, `fromUser` shares the map of a user of `haylen.input.Users`, and `fromInstance` takes a map that a script hands to the plugin. A plugin hands a map of its own to a script with `getInstance`, which the script then uses like any map of `input.newActionMap`. A handle lives until `release` or until its owner ends, and a call with one that is gone fails with `stale`.

The actions have the form of the [documents](#loading-actions). The function `define` takes one action as a map of values, `load` a whole document and `loadFile` a JSON file of the package. This function of C makes a map for the keyboard and the gamepads and loads its actions from a file of the plugin.

```c
#include <string.h>

#include "haylen/contract/c/HaylenInput.h"

// Makes the map of the photo mode, which the player drives with the keyboard and every gamepad.
static HaylenResult makePhotoControls(HaylenObject actions, HaylenOwner owner, HaylenHandle* map, HaylenError* error) {
    static const HaylenString file = {"@photo-mode/controls.json", 25};
    const HaylenInputActionMapsTable* maps = (const HaylenInputActionMapsTable*)actions.table;
    HaylenInputActionMapsDevices devices;
    memset(&devices, 0, sizeof devices);
    devices.header.type = HAYLEN_INPUT_ACTION_MAPS_DEVICES_TYPE;
    devices.keyboard = true;
    devices.gamepads = HAYLEN_INPUT_ACTION_MAPS_GAMEPADS_EVERY;
    HaylenResult result = maps->create(actions.self, owner, &devices, map, error);
    return result == HAYLEN_RESULT_OK ? maps->loadFile(actions.self, *map, file, error) : result;
}
```

The function `getAction` reads one action, and `readActions` hands every action of a map to a sink in one call, which allocates nothing. The function `listen` calls a function of the plugin for every action that goes down or up, as [`map:on`](#hearing-actions) does for scripts, and [Actions of a plugin](../core/extending.md#actions-of-a-plugin) shows one. A plugin that works in the fixed steps, such as one that sends the input of each step to other players, reads `stepPressed`, `consumePress` or `readStepButtons`, which packs up to 32 actions into one number.

### When actions read as up

Some presses never reach the actions, so a press that meant something else never fires an action by mistake.

- While a scene change holds input back, every action reads as up and `0`. A key, button, stick or touch control still held when the input comes back keeps its actions up until it is released. So the press that opened a menu never reaches the menu as a second press. The navigation actions of the UI, such as `uiCancel`, follow the same rule.
- A press that the UI takes or answers itself reads as up for the whole press, as [UI and gameplay input](#ui-and-gameplay-input) explains.

## Every device

### Keyboard

The functions `input.keyDown(key)`, `input.keyPressed(key)` and `input.keyReleased(key)` take key names such as `'space'`, `'leftShift'`, `'a'` or `'f3'`. The repeats of a held key are not new presses. The function `input.anyKeyPressed()` suits title screens. The function `input.modifiers()` returns the `shift`, `control`, `alt` and `super` state of the latest key event.

Each event of the mouse, a finger, a pen or text carries the modifier keys that were held at its own moment, on every platform. So a quick click with Shift is a click with Shift, also in an app at a low frame rate whose one frame takes the press of the key, the click and the release of the key.

Text is not keys. The function `input.text()` returns the UTF-8 text typed in this frame, which follows the keyboard layout and the input methods of the platform. The [text fields of the UI](../ui/ui.md#text-entry) already handle typing, so most apps never read it. A GUI that the app draws itself edits text with the native text input through [`input.editText`](../lua-api/input.md#text-fields-of-the-app).

The text input of the system is on only while something takes text: a text field of the UI that edits, a field of [`input.editText`](../lua-api/input.md#text-fields-of-the-app), or the plain keyboard of [`window.setKeyboardVisible(true)`](../lua-api/window.md#windowsetkeyboardvisiblevisible). So `input.text()` and the `character` events stay empty in play, on every platform. Keys held in play never open the accent menu of macOS or a composition window of an input method, and a game reads keys alone. An app that reads typing itself, such as a typing game, opens the plain keyboard while it takes text.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.modifiers().control and input.keyPressed('z') then
            print('Undo.')
        elseif input.keyDown('leftShift') then
            print('Running.')
        end
    end,
})
```

Each platform delivers keys in its own way. The engine keeps one rule everywhere: a key whose press reached the app always reports its release to the app. So no key stays held.

- On Android, hardware keyboards report their keys with modifiers and repeats, and type characters. Keys that the app does not know, such as the volume keys, go on to the system. The Back button reaches the app as `escape` only while the app keeps back, as [TV remotes](#tv-remotes) explains, or while a text field edits. The first press of Back hides the keyboard on the screen, and the next one lets the field go with its text and reaches the app. A view over the app that has the focus, such as a field of a plugin, takes the keys it wants first. A key whose press went to such a view never reports its release to the app. A key whose press the app took reports its release to the app, even when a view took the focus in between. That view may be the hidden field of a text field that the press started editing.
- On macOS, the hidden field of a text field passes the release on to the view of the app.
- iOS, iPadOS, tvOS, visionOS and Mac Catalyst read the keys of a keyboard from the presses of UIKit, which carry the keys of every source, such as a hardware keyboard, Full Keyboard Access, Voice Control, Switch Control, remote control and UI tests. They report every key by its place on the keyboard, with its release, and without repeats. The view of the app takes them as the first responder. While a text field edits, its hidden field takes the keys instead and hands the keys it does not type on to UIKit, so the app hears no key meanwhile, as on macOS, and Tab and Escape become the next and cancel actions of the field. The field gives the first responder back to the view when the editing finishes. Typed characters and `input.text()` come from the native field of a text field there. So an app reads them while a text field, or the plain keyboard of `window.setKeyboardVisible()`, edits.
- The web page hands a release to the app whenever its press reached the app.

### Mouse

Mouse buttons are `'left'`, `'right'`, `'middle'` and, at the side of many mice, `'back'` and `'forward'`. Android also reads the back button of a mouse as its own back button, so an app there hears both. The function `input.mousePosition()` returns the position of the mouse in design coordinates. The function `input.mouseDelta()` returns the movement of this frame, which keeps working while [`haylen.window`](../lua-api/window.md) locks the mouse, and `input.mouseDelta({raw = true})` returns the counts of the device without the acceleration of the system, while a lock asked for them with the option `raw`, as a camera that turns by the hand of the player needs. The function `input.mouseScroll()` returns the scroll of the wheel or the trackpad, in steps of a wheel. On Android 14 and later the two-finger swipe of a touchpad scrolls the same way, as the trackpads of macOS do, and never reaches the app as a touch. The function `input.setScrollSpeed()` and the key `input.scrollSpeed` of `haylen.json` make every scroll faster or slower. A display that a plugin provides, such as the car display of CarPlay, keeps its own scroll, which `input.mouseScroll(display)` reads with the id of the display, as [input of other displays](#input-of-other-displays) explains. The function `input.mouseInside()` tells whether the mouse is over the window.

A camera turns a point in design coordinates, the space of the mouse, into a place in the world with `camera:screenToWorld`. It counts the viewport of the camera too.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        if input.mousePressed('left') then
            local worldX, worldY = self.camera:screenToWorld(input.mousePosition())
            print('Clicked the world at ' .. worldX .. ', ' .. worldY .. '.')
        end
        local _, scroll = input.mouseScroll()
        if scroll ~= 0 then
            self.camera:zoomAt(1 + scroll * 0.1, input.mousePosition())
        end
    end,
})
```

### Touch

The function `input.touches()` returns the fingers on the screen, with the fingers that lifted in this frame. Each finger has an `id` that stays the same while it is down. It also has its position `x` and `y`, and where it landed in `startX` and `startY`. The fields `deltaX` and `deltaY` hold its movement since the last frame, and `duration` how long it has been down. Its `phase` is `'began'`, `'moved'`, `'stationary'`, `'ended'` or `'cancelled'`. A finger is `'cancelled'` when the system takes it back, such as a palm that Android 13 and later recognize while other fingers or a pen stay, and it never counts as a tap. Fingers in the phase `'ended'` or `'cancelled'` leave the list on the next frame. The function `input.findTouch(id)` follows one finger. A finger that lands on a touch control of the UI, such as a virtual stick, belongs to that control until it lifts, so `input.touches()`, the gestures and the mouse that fingers drive never show it, and `input.controlTouches()` lists it instead.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

-- Drags an object with the first finger that lands on the screen.
scene.push({
    x = 400,
    y = 300,
    update = function(self, dt)
        local finger = self.finger and input.findTouch(self.finger)
        if not finger then
            local first = input.touches()[1]
            self.finger = first and first.phase == 'began' and first.id or nil
            return
        end
        self.x, self.y = self.x + finger.deltaX, self.y + finger.deltaY
        if finger.phase == 'ended' or finger.phase == 'cancelled' then
            self.finger = nil
        end
    end,
})
```

#### Drags while the window changes

A phone that turns while a finger drags moves the whole design under the finger, and the engine learns where the finger is only when it moves again. Until then the field `reported` of the finger is `false`, so a drag that follows `x` and `y` waits for the report and takes hold again from there:

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

-- Keeps the card under the first finger, at the distance at which the finger took it.
scene.push({
    x = 400,
    y = 300,
    update = function(self, dt)
        local finger = input.touches()[1]
        if not finger or not finger.reported then
            self.gripX, self.gripY = nil, nil
            return
        end
        self.gripX = self.gripX or self.x - finger.x
        self.gripY = self.gripY or self.y - finger.y
        self.x, self.y = finger.x + self.gripX, finger.y + self.gripY
    end,
})
```

A drag that adds `deltaX` and `deltaY`, as the one above, needs no check, since the first report after the change counts as no move. The function `input.mouseReported()` answers the same for the mouse, such as in a window that goes to full screen, and the [gizmos of 3D](../3d/gizmos.md#every-device) wait by themselves.

An app can treat one device as the other:

- With `input.setMouseAsTouch(true)`, or `"input": {"mouseAsTouch": true}` in `haylen.json`, the left mouse button becomes a finger for the whole engine. So touch controls, gestures and touch code run on a desktop as on a phone.
- With `input.setTouchAsMouse(true)`, or `"touchAsMouse": true`, the first finger down also drives the mouse. So code that reads `input.mousePressed` and `input.mousePosition` runs on a touch screen, while the touches keep working. That mouse reaches the app alone: the UI follows the finger, so a drag scrolls the area under it and a tap presses a button once.

### Pens

A pen that touches the screen is a finger of `input.touches()` to the engine, and a pen that hovers above the screen without touching it moves the mouse, enters and leaves. The [input events](../lua-api/input.md#events) of a pen carry what it reports in the field `pen`: `pressure` from `0` to `1`, `tiltX` and `tiltY`, how far the top of the pen leans from upright toward the right and toward the bottom of the screen, and `rotation`, how far its barrel turns clockwise from its rest, from `-pi` to `pi`, all in radians. A value that a platform or a pen does not report stays at `0`.

```lua
local input = require('haylen.input')

-- Draws a line that grows wider as the pen presses harder.
input.on('touchMoved', function(event)
    for _, point in ipairs(event.touches) do
        if point.changed and point.pen then
            print(string.format('Stroke at %.0f, %.0f, %.1f wide.', point.x, point.y, 1 + point.pen.pressure * 8))
        end
    end
end)
```

Each platform reports what its pens tell it:

- Windows, macOS and Linux, on X11 and Wayland, report the pressure, the tilts, the turn of the barrel and the hover of graphics tablets and pens of touch screens, as far as the pen measures them.
- iOS and iPadOS report the pressure and the tilts of the Apple Pencil, the turn of the barrel of the Apple Pencil Pro from iPadOS 17.5, and the hover of the pencils and iPads that detect it.
- Android reports the pressure, the tilts and the hover of a stylus, and has no turn of the barrel.
- The web reports what the pointer events of the browser give for a pen: its pressure, tilts, twist and hover.
- Mac Catalyst, tvOS and visionOS report no pens.

The nodes of the UI hear the same reading in their pointer events, with `device = 'pen'`, as [the events of every kind](../lua-api/ui.md#the-events-of-every-kind) list, and a pen that hovers above a node reports `move` with `hovering = true`. In the UI a pen that touches the screen scrolls the areas as a finger does, and an area whose `penScrolls` is `false` makes it a precise pointer for drawing, as [pens in the UI](../lua-api/ui.md#pens-in-the-ui) describe.

A plugin of any language reads a pen through the [contract](../reference/contract.md) too. The input of a filter of `haylen.input.Filters` has `fromPen` and `pen`, and the pointer that a layer of `haylen.ui.Layers` or the control of a kind of nodes hears has the device `pen` with `hovering` and `pen`. The struct `pen` holds the `pressure`, the `tilt` as a vector and the `rotation`, with the values of the table above, and it is at rest for the mouse and a finger:

```c
static HaylenResult signatureFilter(void* self, const HaylenInputFilterInput* input, bool* result, HaylenError* error) {
    Signature* signature = (Signature*)self;
    if (input->fromPen && input->type == HAYLEN_INPUT_EVENT_TYPE_TOUCH_MOVED) {
        signatureAddPoint(signature, input->position, input->pen.pressure);
    }

    *result = false;
    return HAYLEN_RESULT_OK;
}
```

### Gestures

The function `input.gestures()` returns the gestures recognized in this frame: `'tap'`, `'doubleTap'`, `'longPress'`, `'swipe'` and `'pinch'`. Each gesture has a position. A swipe has its movement. A pinch has its scale, its rotation and the movement of its center, which zoom, turn and pan with two fingers. While no finger is down, the left mouse button acts as a finger, so gestures also work with a mouse. The function `input.setGestureSettings` changes the limits, such as `longPressDuration` or `swipeMinDistance`, and `mouse = false` stops the mouse from acting as a finger. Two clicks of the mouse pair within the time that the person set for a double click in the system, and two taps of a finger within `doubleTapInterval`. Recognizers of the app and of plugins add gestures of their own, such as a shake or a stroke, to the same list: `input.addRecognizer(types, fn)` runs `fn` in every frame, which emits gestures with `input.emitGesture`, and plugins add theirs through `haylen.input.Recognizers` of the contract with the fingers of each frame. A plugin hears every gesture, those of the engine included, through `listen` of the same service. The taps, swipes and pinches of the engine come from the built-in plugin `haylen.input.gestures`, which joins the same list. An app whose plugin recognizes those types in its own way removes it in the `engine` section of `haylen.json`, and the gestures of that plugin take their place.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
        self.baseZoom = 1
    end,
    update = function(self, dt)
        for _, gesture in ipairs(input.gestures()) do
            if gesture.type == 'pinch' then
                self.camera.zoom = {self.baseZoom * gesture.scale, self.baseZoom * gesture.scale}
            elseif gesture.type == 'doubleTap' then
                self.camera.zoom = {1, 1}
            end
        end
        if #input.touches() < 2 then
            self.baseZoom = self.camera.zoom.x
        end
    end,
})
```

### Gamepads

The engine tracks up to eight gamepads, with indices from `1` to `8`. Functions take `1` when the index is left out. The face buttons have names by their place: `south`, `east`, `west` and `north`. So `south` is the bottom face button whatever its label says. The other buttons are `leftShoulder`, `rightShoulder`, `leftStick`, `rightStick`, `back`, `start`, `guide` and the directional pad. The axes are `leftX`, `leftY`, `rightX`, `rightY`, `leftTrigger` and `rightTrigger`.

- The functions `input.gamepadDown`, `input.gamepadPressed` and `input.gamepadReleased` read buttons. The platforms count every press of a button, so `input.gamepadPressed` tells of a tap that began and ended between two frames too. A button that is already down when the app starts reads as up until it is pressed again, so a press that began before the app, such as Menu and Options held to leave an app that another app launched, never reaches it. The functions `input.gamepadConnected` and `input.gamepadName` describe the gamepad.
- The function `input.gamepadAxis(axis, index)` returns one axis with the dead zone removed and the rest stretched to the full range. Sticks go from `-1` to `1`, with positive y pointing down. Triggers go from `0` to `1`.
- The function `input.gamepadStick(side, index)` returns a whole stick, with the dead zone applied to its distance from the center, which keeps diagonals smooth.
- A trigger that is pulled and let go between two frames reads as far as it went for one frame, so a quick shot is never lost, and a trigger that is let go and pulled again between two frames reads its release for one frame. Browsers tell only where a trigger is at each refresh of the screen, so a shorter pull never reaches the app there.
- The dead zone is the small lean near the center that reads as `0`, since sticks rarely rest exactly at the center. The function `input.setGamepadDeadZone(value)` sets it for every axis and stick, from `0` to below `1`, and it is `0.2` by default.
- On macOS, Windows and Linux the engine knows hundreds of models of controllers by a list that players keep, besides those that the system maps itself, and lays each one out by the places of its buttons. A controller that no list holds gives no gamepad, and a person adds it with a mapping of SDL in the environment variable `SDL_GAMECONTROLLERCONFIG`, which wins over every list.
- Android names the buttons of a controller itself, and some models report theirs in other places than those names, such as the lower button as B, or their triggers on other axes. The same list holds such models by their USB ids with the keys and the axes that Android reports, and the engine lays them out by the places of their buttons. A controller that the list does not hold keeps the names of Android. A person cannot add a mapping there.
- The function `input.gamepadLabels(index)` tells how the gamepad labels its face buttons, so prompts show the label the player sees while bindings keep the names by place. The function `input.addGamepadMapping({vendor, product, labels})` names the labels of the gamepads of a maker, or of one product of it, by their USB ids, for a controller that the platform labels wrong or not at all, and `input.gamepadIds(index)` tells the ids of the gamepad that the player holds, so a settings screen lets the player pick the labels. Plugins add their mappings through `haylen.input.GamepadMappings` of the contract and read the ids in the slots of `haylen.platform.Gamepads`.
- The function `input.rumble(index, {low, high, duration})` runs the low and the high frequency motors of a gamepad. The engine stops every gamepad when the app loses the focus or stops. The [reference](../lua-api/input.md#inputrumbleindex-options) lists how each platform rumbles.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if not input.gamepadConnected(1) then
            return
        end
        local x, y = input.gamepadStick('left')
        self.aim = {x = x, y = y}
        if input.gamepadPressed('rightShoulder') then
            input.rumble(1, {low = 0.6, high = 0.2, duration = 0.15})
        end
    end,
})
```

Each platform reads gamepads through the API that knows its controllers best:

- macOS, Windows, Linux and the web use the gamepad API of SDL. It lays every controller it knows out as a gamepad with its face buttons by their place, from GameController and HID on macOS, from XInput, Windows.Gaming.Input, raw input and HID on Windows, from the event devices under `/dev/input` and HID on Linux, and from the Gamepad API of the browser on the web. On the desktops it names the labels of the face buttons of the controllers it knows, such as the shapes of a PlayStation controller. Its gamepads reach the app also while its window has no focus, such as a window above the taskbar that never takes it.
- iOS, iPadOS, tvOS, visionOS and Mac Catalyst use the GameController framework, which also reads the Siri Remote as a gamepad. SDL reads controllers through GameController there too, so it would add nothing. From iOS, iPadOS and Mac Catalyst 18 and visionOS 2, the view of the app holds a `GCEventInteraction` that takes the events of gamepads, so their buttons reach the app only through GameController and UIKit turns none of them into a key, such as B into the `escape` of a Menu press next to `east`. Older systems lack that interaction: iOS, iPadOS and Mac Catalyst before 18 hand UIKit no presses of controllers, and visionOS 1 turns the actions of a controller into pinches on the view that the person looks at, as Apple documents, which the app hears as touches.
- Android reads the input events of GameActivity, which reach the app wherever the focus is inside its window. Android sends the sticks and the triggers only to the window with the focus, such as a dialog over the app. So they come to rest when the window of the app loses the focus, and the next movement of a stick brings its position back. A controller whose triggers are plain buttons, such as one of a Nintendo Switch, reports them at `0` or `1`. Android lists every device with one button of a controller among the controllers, such as the fingerprint reader of a phone. So a device counts as a gamepad only when it also has a stick, a hat or a whole directional pad, and the keys of every other one stay plain keys.
- Browsers reveal a gamepad to the page only after one of its buttons is pressed. They send no event for a button, so the page looks at the buttons at every refresh of the screen, and a tap shorter than a refresh never reaches the app. A page inside a frame of another site gets gamepads only when the frame allows them with `allow="gamepad"`, and without it the app runs with no gamepad and the log says so. The browser names no layout of the face buttons, so the page labels them by the maker of the controller, which the browser writes into its `id`, as `Vendor: 054c` in Chromium and as the number before the first dash in Firefox and Safari. It reads the labels from the same table of makers as Android, and a controller that the browser names by XInput alone has letters. The page reads them so in both of its modes, on the page and in the worker of the Worker mode.

Browsers report as many gamepads as they expose, usually four. The other platforms fill all eight slots. Every platform keeps a gamepad at its slot for as long as it stays connected, and the app reads it at the index of its slot. So a gamepad that disconnects never moves the others, and a gamepad that connects takes the lowest free index. A [virtual gamepad](#virtual-gamepads) takes the lowest index that no gamepad holds, and a gamepad of the platform whose index a virtual one holds takes the lowest free index instead. An index that a gamepad leaves stays empty for one frame, so the app always hears a gamepad leave before another one takes its index.

### TV remotes

A TV remote is a small set of directions, a select button, a back button and a play and pause button. The engine turns them into keys and gamepad buttons, so the same actions and the same UI navigation work on a TV.

- The Siri Remote of the Apple TV is read as a gamepad. A swipe on its touch surface moves the left stick and, past half its travel, presses the directional pad. A click of the surface presses `south`, and play and pause presses `west`. The remote also presses `enter` with a click, the `pause` key with play and pause, `escape` with Menu and the arrow keys. These keys come from the presses of UIKit alone, on every page. GameController reports each press a second time, a few milliseconds before or after UIKit. The [guide of Apple](https://developer.apple.com/library/archive/documentation/ServicesDiscovery/Conceptual/GameControllerPG/ControllingInputontvOS/ControllingInputontvOS.html) says that a `GCEventViewController` keeps the remote from UIKit, but an Apple TV hands UIKit its buttons all the same. So a key made from both would act twice. The Menu button reports its press and its release at the same moment, so an app never sees it held. While the keyboard of the Apple TV leaves the screen, for about half a second, UIKit drops every press of the remote, as in every app.
- The remote of an Android TV presses the arrow keys with its directional pad, `enter` with select, and the `pause` key with play and pause.
- A text field that the remote opens has its caret after the text it holds, so a letter joins that text. Elsewhere a key or a gamepad opens a field with its text selected, as [text input](../ui/text-input.md) explains.
- The Menu button of the Apple TV remote and the Back button of Android are the back button of the platform. On the root screen of an app they leave the app, as Apple and Google ask. Android turns B and Circle of a gamepad into that back button only when an app leaves them unhandled, and the engine takes every gamepad button, so they stay buttons of the game. The Apple TV gives B and Menu of a gamepad to UIKit as its Menu press only while its game controllers reach UIKit, which the engine allows only while back leaves the app, at the root of an app that nothing launched and that does not take back. Everywhere else the controllers reach the app only through GameController, so B stays a button of the game there too. An app that another app launched never leaves through a single press, and hears the back button of the platform as the `escape` key. Elsewhere, [`window.setBackLeavesApp(false)`](../lua-api/window.md#windowsetbackleavesappenabled) keeps them in the app, where they reach it as the `escape` key, which the UI reads as `uiCancel`. An open popup or dialog always keeps them. On the Apple TV, the Escape key of a keyboard is the Menu button of the remote, so it goes back the way the remote does.

On a TV there is no pointer, so players drive every screen with the focus of the UI, as [the play area](#the-play-area) shows.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local window = require('haylen.window')

-- The directional pad and the swipes of a remote steer, and select or a click jumps.
input.loadActions({actions = {
    {name = 'move', type = 'vector', left = {'key:left', 'button:dpadLeft'}, right = {'key:right', 'button:dpadRight'}, up = {'key:up', 'button:dpadUp'}, down = {'key:down', 'button:dpadDown'}, bindings = {'stick:left'}},
    {name = 'jump', type = 'button', bindings = {'key:enter', 'button:south'}},
    {name = 'pause', type = 'button', bindings = {'key:pause', 'key:escape', 'button:start'}},
}})

scene.push({
    enter = function(self)
        -- The back button of the remote pauses the run instead of leaving the app.
        window.setBackLeavesApp(false)
    end,
    update = function(self, dt)
        if input.pressed('pause') then
            print('Open the pause menu.')
        end
    end,
    exit = function(self)
        window.setBackLeavesApp(true)
    end,
})
```

### Rotary input

The crown and the bezel of a watch are rotary inputs. Each turn reaches the app in steps of the device, positive clockwise, and [`input.rotary()`](../lua-api/input.md#inputrotary) returns the steps of the frame. On Android, the engine reads every rotary encoder that the system reports. A device without one reads `0`.

- The bindings `rotary:clockwise` and `rotary:counterClockwise` give an action the steps of the frame in one direction, up to `1`. So a turn moves an axis action by how far it turns, and holds a button action down while it goes on.
- The UI scrolls with it the way it scrolls with the steps of a wheel. A watch has no pointer, so a turn goes to the innermost vertical area at the center of the window that nothing covers there. A clockwise turn moves the content forward, as the system lists of a watch do.
- The listeners of `input.on('rotary')` hear each turn with its `rotation`, and the error screen scrolls with it too.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

-- Each turn of the crown shows the next or the previous page of a workout.
input.loadActions({actions = {
    {name = 'nextPage', type = 'button', bindings = {'rotary:clockwise', 'key:right'}},
    {name = 'previousPage', type = 'button', bindings = {'rotary:counterClockwise', 'key:left'}},
}})

scene.push({
    enter = function(self)
        self.page = 1
    end,
    update = function(self, dt)
        if input.pressed('nextPage') then
            self.page = self.page + 1
        elseif input.pressed('previousPage') then
            self.page = math.max(1, self.page - 1)
        end
    end,
})
```

### Gamepad motion

Some gamepads carry motion sensors, such as the Siri Remote of the Apple TV and the DualSense, DualShock 4 and Switch Pro controllers. The accelerometer measures the push that holds the gamepad up, which tells which way gravity pulls, plus every shake. The gyroscope measures how fast the gamepad turns. The attitude is the orientation that the system fuses from both, on the controllers of Apple platforms. Games read them to roll a ball by tilting the remote, to steer by leaning the controller and to aim with small turns of the hands.

The sensors spend battery, so they stay off until the app starts them with `input.startGamepadMotion`. Gamepads ask the person for nothing, so the call returns a request that runs at once, and a gamepad that connects later runs the same sensors. A request belongs to its owner, so the sensors stop with the scene that started them. They also stop while the app is in the background and start again when it comes back, without code of the app.

- The readings follow the face of the gamepad as it lies flat in the hands, whatever way the screen turns.
- The function `input.gamepadTilt(index)` turns the gravity that the accelerometer of a gamepad measures into a vector up to `1` that follows design space like a stick. A ball accelerates by that vector times gravity, so it rolls toward the side that goes down.
- The bindings `tilt:x+`, `tilt:x-`, `tilt:y+`, `tilt:y-` and `stick:tilt` put the tilt in the action map next to keys and sticks, so gameplay reads one action whatever the player holds. They read the gamepads of the map, so a map of one player reads the tilt of that player's gamepad alone.
- The function `input.gamepadTouches` reads the fingers on the touchpads of controllers, which need no request.

The motion sensors of phones and tablets themselves are a capability of the device, so the `motion-sensors` plugin serves them with the permission `motion` that it owns. A game that rolls a ball by tilting the phone feeds the tilt of the plugin into a virtual stick, which the action map reads next to the tilt of gamepads.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'roll', type = 'vector', left = {'key:left'}, right = {'key:right'}, up = {'key:up'}, down = {'key:down'}, bindings = {'stick:left', 'stick:tilt'}},
}})

scene.push({
    enter = function(self)
        self.x, self.y, self.speedX, self.speedY = 0, 0, 0, 0
        input.startGamepadMotion({sensors = {'accelerometer'}, owner = self})
    end,
    update = function(self, dt)
        local x, y = input.vector('roll')
        self.speedX = self.speedX + x * 900 * dt
        self.speedY = self.speedY + y * 900 * dt
        self.x = self.x + self.speedX * dt
        self.y = self.y + self.speedY * dt
    end,
})
```

The arrow keys and the stick steer the same ball where no gamepad has sensors, which is how the desktop player tries a tilt game. The [reference](../lua-api/input.md#gamepad-motion) lists the axes and units of every reading and what each platform reads.

### Input events

The function `input.on` hears one kind of input of the player, such as `keyDown`, `mouseDown`, `touchBegan` or `textEdited`, as a table, at the start of the frame after it arrived. A screen that remaps keys uses it to take the next key the player presses, whatever the action map says. The owner of the listener decides when it hears: a scene only while it is on top and takes input, any other owner while its process mode runs, and the listener ends with its owner. To react when the app leaves the foreground, listen to the lifecycle events instead, such as `appBackground`, as the [lifecycle guide](../core/lifecycle.md#app-states) explains. The reference lists [every event](../lua-api/input.md#events) with its fields.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

-- Waits for the next key and binds it to the jump.
scene.push({
    enter = function(self)
        input.on('keyDown', function(e)
            if not e['repeat'] then
                input.defineAction({name = 'jump', type = 'button', bindings = {'key:' .. e.key, 'button:south'}})
                scene.pop()
            end
        end, {owner = self})
    end,
})
```

### Input of other displays

A display that a plugin provides, such as the car display of CarPlay or of Android Auto, hands its input to the input of the engine, tagged with the id of the display in the field `display` of the event, which is empty for the window of the app. The input reaches every part of the engine as the input of the window does: the listeners of `input::Input::on` and of `input.on` hear it with its tag. Its keys, such as the directions and the select of a knob, join the keyboard, so the action map and the focus of the UI follow them. Its pointer keeps the points of its display, so it never moves the pointer of the window, never reaches the GUIs of the window and adds its scroll up apart, which `input.mouseScroll(display)` reads. The [displays guide](../platform/displays.md#displays-from-plugins) explains how a plugin provides a display.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        input.on('mouseScroll', function(e)
            if e.display == 'rides-car.carplay' then
                self.panX, self.panY = (self.panX or 0) + e.scrollX, (self.panY or 0) + e.scrollY
            end
        end, {owner = self})
    end,
})
```

### Devices of plugins

A plugin adds an input device that the engine does not know, such as a racing wheel, a pair of pedals or a dance mat, through the service `haylen.input.Devices` of the [contract](../reference/contract.md). It describes the device with a layout, a short word in camel case that names its kind, such as `wheel`, a name that people read, and its controls, each with a name in camel case and a kind: `button` and `axis` hold one number, `vector2` two and `vector3` three. The service answers a handle, and the device stays until the plugin removes it or the owner of the device ends.

The plugin writes the values of the controls by their places in the description, from any thread, such as the thread of the driver of the device. The engine takes what was written last at the start of the next frame, so a frame always reads one whole state of the device and an app that redraws on change draws the frame. The app reads a control by its path, the layout in angle brackets and the name of the control, such as `<wheel>/steer`. A path reads every device of its layout as one, with the value of the device that moves the control the most. A control is down while the length of its value is at least `0.5`, so a button reads `1` when it is held and an axis is down once it passes half its travel. The app asks a device to rumble by its id, and the service hands the request to the object of the device, which answers `unsupported` when the device has no motors.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local steer = input.control('<wheel>/steer') or 0
        self.angle = (self.angle or 0) + steer * dt
        if input.controlPressed('<wheel>/horn') then
            for _, device in ipairs(input.devices()) do
                if device.layout == 'wheel' then
                    input.rumbleDevice(device.id, {low = 0.6, duration = 0.3})
                end
            end
        end
    end,
})
```

A plugin of C++ adds its device with the client of the service and an object of its own class, which derives from `haylen::input::DeviceProvider` and runs the rumble:

<!-- example
struct WheelDriver {
    void rumble(float low, float high, float duration);
};
-->
```cpp
#include <array>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/DeviceProvider.hpp"
#include "haylen/input/DevicesClient.hpp"

// A wheel whose driver reports the steering and the horn.
class Wheel final : public haylen::input::DeviceProvider {
  public:
    void rumble(const haylen::platform::Rumble& rumble) override {
        driver.rumble(rumble.low, rumble.high, rumble.duration);
    }

    WheelDriver driver;
};

HaylenHandle addWheel(haylen::core::Engine& engine, Wheel& wheel, HaylenOwner owner) {
    using haylen::input::ControlKind;
    using haylen::input::DevicesClient;

    const DevicesClient devices(engine.findObject(haylen::core::Names::intern(DevicesClient::kName)));
    const std::array<HaylenInputDevicesControl, 2> controls{
        DevicesClient::Control::toC({.name = "steer", .kind = ControlKind::Axis}),
        DevicesClient::Control::toC({.name = "horn", .kind = ControlKind::Button}),
    };
    return devices.add(wheel.getClient(), {.layout = "wheel", .name = "Racing Wheel", .controls = controls}, owner);
}

// Runs on the thread of the driver whenever the wheel reports.
void report(const haylen::input::DevicesClient& devices, HaylenHandle wheel, float steer, bool horn) {
    using haylen::input::DevicesClient;

    const std::array<HaylenInputDevicesValue, 2> values{
        DevicesClient::Value::toC({.control = 0, .value = {steer, 0.0F, 0.0F, 0.0F}}),
        DevicesClient::Value::toC({.control = 1, .value = {horn ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F}}),
    };
    devices.write(wheel, values);
}
```

A layout that is no word in camel case, a device without controls, a control named twice or a kind that the contract does not know fails `add` with `invalid`. A value of a control that the device does not have or a value that is not finite fails `write` with `invalid`, and a device that left fails every call with `stale`.

The controllers, the hands and the other sources of input of a session of XR are such devices, of the layouts `xrLeftHand`, `xrRightHand` and `xrPointer`, so `<xrRightHand>/trigger` binds the trigger of the right controller, as the [guide of the input of XR](../xr/input.md#sources-of-input) lists.

### Virtual gamepads

A virtual gamepad is a gamepad that code writes instead of a controller. The app reads it as any gamepad, so the action map, the users, the focus of the UI and every function of gamepads work with it unchanged. It suits a phone that serves as the controller of a game on a TV, a controller that arrives over the network, a tutorial or a demo that plays by itself and a playtest that runs on the headless player. Lua adds one with [`input.addGamepad`](../lua-api/input.md#inputaddgamepadoptions), and a plugin of any language through the service `haylen.input.VirtualGamepads` of the [contract](../reference/contract.md).

The writer sets the whole state of the gamepad at once, its buttons and its axes, from any thread. The engine takes the state written last at the start of each frame, so a frame always reads one whole state, and the writer sends a state only when it changes. A rumble that the app sends a virtual gamepad reaches the function or the object of its writer, which runs it on its device or sends it over the network. The engine stops it with the others when the app loses the focus.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

-- A demo that walks right and jumps every second, which the gameplay reads as player 1.
scene.push({
    enter = function(self)
        self.demo = input.addGamepad({name = 'Demo', owner = self})
        self.clock = 0
    end,
    update = function(self, dt)
        self.clock = self.clock + dt
        local jumping = self.clock % 1 < 0.1
        self.demo:write({buttons = {south = jumping}, axes = {leftX = 1}})
    end,
})
```

A plugin of C++ adds its gamepad with the client of the service and an object of its own class, which derives from `haylen::input::VirtualGamepadProvider` and runs the rumble:

<!-- example
struct PhoneConnection {
    void sendRumble(float low, float high, float duration);
};
-->
```cpp
#include <array>
#include <cstddef>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/input/VirtualGamepadProvider.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"

// A controller that a phone drives over the network.
class PhoneController final : public haylen::input::VirtualGamepadProvider {
  public:
    void rumble(const haylen::platform::Rumble& rumble) override {
        connection.sendRumble(rumble.low, rumble.high, rumble.duration);
    }

    PhoneConnection connection;
};

HaylenHandle addController(haylen::core::Engine& engine, PhoneController& controller, HaylenOwner owner) {
    using haylen::input::VirtualGamepadsClient;

    const VirtualGamepadsClient gamepads(engine.findObject(haylen::core::Names::intern(VirtualGamepadsClient::kName)));
    return gamepads.add(controller.getClient(), {.name = "Phone", .labels = haylen::platform::GamepadLabels::Letters}, owner);
}

// Runs on the thread of the connection with every message of the phone.
void report(const haylen::input::VirtualGamepadsClient& gamepads, HaylenHandle controller, bool jump, float x) {
    std::array<bool, 15> buttons{};
    buttons[static_cast<std::size_t>(haylen::input::GamepadButton::South)] = jump;
    const std::array<float, 6> axes{x, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F};
    gamepads.write(controller, {.buttons = buttons, .axes = axes});
}
```

A state with more buttons or axes than a gamepad has, or an axis out of its range, fails `write` with `invalid`, and a gamepad that left fails every call with `stale`. The function `getGamepad` of the service answers the index of the gamepad from `1`, or `0` before the next frame and while every index is taken.

### Input that the app emits

The app posts input of the player with [`input.emit`](../lua-api/input.md#inputemitinputs), a list of keys, characters, mouse inputs and touches with their places in design units. The engine handles the list at the start of the next frame in its order, exactly as the input of the platform, so the filters, the UI, the gestures, the listeners and the action map cannot tell them apart. A character that the app emits types into the field that has the focus, also while the native field of the platform edits it, as a keyboard on the screen of the app does. C++ posts each input with `Engine::postInput`, which marks it as posted.

```lua
local input = require('haylen.input')

-- A tour of the app that drags a card from the left to the right with a finger.
input.emit({
    {type = 'touchBegan', touches = {{id = 1, x = 300, y = 500}}},
    {type = 'touchMoved', touches = {{id = 1, x = 900, y = 500}}},
    {type = 'touchMoved', touches = {{id = 1, x = 1500, y = 500}}},
    {type = 'touchEnded', touches = {{id = 1, x = 1500, y = 500}}},
})
```

Input of the platform that the app posts in one frame arrives together in the next, as a burst. A drag that the gestures or the UI should follow as a person moves sends one input in each frame instead.

### Settings for a while

The dead zone of the gamepads, the speed of the scrolls, the limits of the gestures and whether the mouse and a finger stand in for each other are settings of the app, which the functions `input.setGamepadDeadZone`, `input.setScrollSpeed`, `input.setGestureSettings`, `input.setMouseAsTouch`, `input.setTouchAsMouse` and `input.setTouchResampling` set. A scene, a tool or a plugin that needs other values only while it shows adds them with `input.addSettings`, and they end with their owner. So nothing has to remember the old values and put them back.

Several owners may change one setting at a time. The change added last decides, the one before it decides again once it ends, and the value of the app decides while no change lasts. The app may set its own value meanwhile, such as from a settings screen, and it acts once the last change of that setting ends. The functions that read a setting, such as `input.gamepadDeadZone`, return the value that acts now.

```lua
local input = require('haylen.input')

local map = {}

-- While the map is open a finger pans it at once, and the sticks answer the smallest lean.
function map.open()
    map.settings = input.addSettings({gamepadDeadZone = 0.08, gestures = {tapMaxMovement = 10}})
end

function map.close()
    map.settings:disconnect()
end
```

C++ code calls `addSettings` of `haylen::input::Input` with a `haylen::input::Settings`, whose fields are optional, and the `core::Lifetime` of the owner. A plugin of any language calls `add` of `haylen.input.Settings` of the contract, whose struct says beside each setting whether it is set, and `getValues` tells the values that act now. This plugin of C shortens the long press and hears every gesture until its owner ends:

```c
HaylenInputSettingsValues values;
memset(&values, 0, sizeof values);
values.header.type = HAYLEN_INPUT_SETTINGS_VALUES_TYPE;
values.gestures.header.type = HAYLEN_INPUT_SETTINGS_GESTURES_TYPE;
values.gestures.hasLongPressDuration = true;
values.gestures.longPressDuration = 0.25F;

HaylenHandle added = 0;
HaylenResult result = settings->add(state->settings.self, &values, state->owner, &added, error);
if (result == HAYLEN_RESULT_OK) {
    const HaylenCallback heard = {hearGesture, state, NULL};
    result = recognizers->listen(state->recognizers.self, heard, state->owner, error);
}
```

## Touch controls and virtual inputs

A phone has no keys, so a touch game draws its controls on the screen. These controls write virtual inputs: named buttons and sticks that the action map reads through `virtual:` and `virtualStick:` bindings.

The usual writers are the [`touchButton` and `touchStick` controls](../ui/ui.md#touch-controls) of `haylen.ui`. A `touchButton` with `action = 'attack'` holds the virtual button `attack` down while a finger presses it. A `touchStick` with `action = 'move'` sets the virtual stick `move` to a vector of length `0` to `1`. Each control follows its own finger, so a stick and several buttons work at the same time. A control that stops drawing releases what it held.

A control with `touchOnly = true` shows only while the last input came from a touch screen. A keyboard or gamepad player never sees it, and it appears as soon as the player touches the screen. A hidden control releases its virtual input, so switching devices never leaves a button held.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.loadActions({actions = {
    {name = 'move', type = 'vector', left = {'key:a'}, right = {'key:d'}, up = {'key:w'}, down = {'key:s'}, bindings = {'stick:left', 'virtualStick:move'}},
    {name = 'attack', type = 'button', bindings = {'key:space', 'button:south', 'virtual:attack'}},
}})

scene.push({
    enter = function(self)
        self.gui = ui.mount(ui.row{
            align = 'end',
            ui.touchStick{action = 'move', mode = 'floating', touchOnly = true, width = 600, height = 400},
            ui.spacer{grow = 1},
            ui.touchButton{action = 'attack', text = 'A', size = 160, touchOnly = true},
        }, {owner = self})
    end,
    update = function(self, dt)
        local dx, dy = input.vector('move')
        if input.pressed('attack') then
            print('Attack toward ' .. dx .. ', ' .. dy .. '.')
        end
    end,
})
```

App code can write virtual inputs itself, for controls of its own, with `input.setVirtualButton(name, down)`, `input.setVirtualStick(name, x, y)` and `input.clearVirtual()`. Values written during a frame reach the actions at the start of the next frame, and that holds for touch controls too. A virtual input that app code wrote stays as it was until the code writes it again. So give the controls of the app names of their own, apart from the names of UI controls.

### System gestures at the edges

Phones and tablets keep some swipes from the edges of the screen for the system. On an iPhone or an iPad a swipe up from the bottom goes home, and on Android a swipe in from a side also goes back. A thumb that slides off a stick near an edge can leave the game by accident. The option `window.systemGestures` of `haylen.json`, and [`window.setSystemGestures`](../lua-api/window.md#windowsetsystemgesturesvalue) while the app runs, choose how those swipes answer.

- `'system'`, the default, lets the system act on the first swipe and shows the home indicator. It suits apps such as a shop, a reader or the menus of a game, where people expect to leave with one swipe.
- `'deferred'` lets the first swipe from an edge reach the app, and the system acts only on a second swipe. It suits games with touch controls, so a game sets it in `haylen.json` and keeps it during play.
- `'autoHideIndicator'` acts on the first swipe too, and hides the home indicator until the person touches the screen. It suits videos and cutscenes that nobody touches.

The buttons of a gamepad have such gestures too on iPhones, iPads, Mac Catalyst, the Apple TV and Apple Vision Pro. The system keeps a long press of a button such as Options for a screenshot, so by default it holds every press of that button back until it knows that the press is short. With `'deferred'` the engine asks the system to leave those buttons to the app, and each press arrives at once. The Menu button of a gamepad on the Apple TV stays with the system, which leaves the app with it from the root screen.

Android hides its navigation bar unless the app shows it with `window.navigationBar` of `haylen.json` or [`window.setNavigationBarVisible`](../lua-api/window.md#windowsetnavigationbarvisiblevisible). While the bar is hidden, a first swipe only shows the bars for a moment, whatever `window.systemGestures` says, and a second swipe goes home or back. An app whose people go back by gesture all the time may show the bar, so the first swipe acts. Android also limits how much of each side edge an app can keep from the back gesture, so `'deferred'` keeps the lowest 200 dp of each side, where the thumbs hold the controls of a game, and a swipe higher on the edge still goes back. Place controls that a thumb drags near a side edge in the lower part of the screen. The [reference](../lua-api/window.md#system-gestures) says what each platform does.

```lua
local events = require('haylen.events')
local window = require('haylen.window')

events.on('levelStarted', function() window.setSystemGestures('deferred') end)
events.on('cutsceneStarted', function() window.setSystemGestures('autoHideIndicator') end)
events.on('menuOpened', function() window.setSystemGestures('system') end)
```

## Input in a 3D view

A 3D view reads the same input as everything else, and the camera turns it into the world. The [camera guide](../3d/cameras.md) explains the cameras, and this section says which input does what.

### Turning the camera

A [camera control](../3d/cameras.md#camera-controls) reads the mouse, the fingers, the keys, the sticks and the remote by itself, so a viewer, a map or a free camera needs no action of the map. A first person holds the pointer instead: the mode `'locked'` of [`window.setMouseModeAsync`](../lua-api/window.md#windowsetmousemodeasyncmode-options) hides the mouse and keeps it in the window, and with `raw` the counts come from the device without the acceleration of the system. A platform without a pointer refuses the mode, and the touch controls and the sticks turn the camera there.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')
local window = require('haylen.window')

scene.push({
    enter = function(self)
        self.camera = graphics3d.newCamera({position = m.vec3(0, 1.7, 6)})
        self.look = graphics3d.newFlyControl(self.camera, {mode = 'firstPerson', rotateWithoutButton = true})
        async.spawn(function()
            local _, refusal = window.setMouseModeAsync('locked', {raw = true, owner = self}):await()
            if refusal then
                print('The pointer stays free.', refusal)
            end
        end)
    end,
    update = function(self, dt)
        self.look:update(dt)
    end,
})
```

### Finding what the pointer touches

A place on the screen is a ray in a 3D world. The method `camera:ray` makes it from design coordinates, the space of the mouse and of the fingers, and a cast finds what it meets first. Cast against the bodies of [3D physics](../3d/physics.md) for what the game knows, or against the [render world](../3d/render-worlds.md) for what the person sees. The mouse functions report every click, so ask [`ui.usingPointer`](#the-pointer) first, and a click on a button over the view picks nothing behind it.

```lua
local input = require('haylen.input')
local ui = require('haylen.ui')

local Board = {}

function Board.pick(camera, physics)
    if not input.mousePressed('left') or ui.usingPointer() then
        return nil
    end
    local hit = physics:raycast(camera:ray(input.mousePosition()))
    return hit and hit.body
end
```

### Controllers and hands of XR

In a [session of XR](../xr/xr.md) the controllers and the hands are devices of the same action map, so one action takes a key, a gamepad and the trigger of a controller. The [input of XR](../xr/input.md) lists their controls, their rays and their models. The pointer of a session is a ray that starts in the hand, so it needs no camera to become one, and the [panels of 3D worlds](../3d/world-guis.md#panels-in-a-headset) hand it to their GUIs.

## Prompts for the last device

The function `input.lastDevice()` returns the kind of device that the player used last: `'keyboardMouse'`, `'touch'` or `'gamepad'`. Use it to show matching prompts, such as "Press Space" or "Press A". Moving the mouse alone does not change it. Neither do key repeats or a gamepad button or stick that stays held. So a player who holds a trigger and then presses a key gets keyboard prompts. The function `input.gamepadLabels(index)` tells which letter or shape the bottom button shows. Sets of glyphs give the pictures of the controls: `input.glyph(binding)` returns the image of a control from the set added last that has one, `input.addGlyphSet(fn)` adds a set of the app, and plugins, such as the plugin of a console, add theirs through `haylen.input.GlyphSets` of the contract, whose `findGlyph` gives a plugin that draws prompts of its own the same picture. A plugin reads the last device with `getLastDevice` of `haylen.input.Settings`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local pads = {letters = 'Press A', swappedLetters = 'Press B', shapes = 'Press Cross', unknown = 'Press the bottom button'}

scene.push({
    update = function(self, dt)
        local device = input.lastDevice()
        if device == 'gamepad' then
            self.prompt = pads[input.gamepadLabels(1)]
        elseif device == 'touch' then
            self.prompt = 'Tap the screen'
        else
            self.prompt = 'Press Space'
        end
    end,
})
```

## UI and gameplay input

The same devices drive both the UI and the game. The mouse clicks buttons of the HUD and swings swords. The arrows, the gamepad and the remote move the focus of a menu and walk the hero. Two rules decide which side hears a press, so the two never fight over the same input. The pointer goes to what is under it. The keyboard, gamepads and remotes go to what has the focus.

### The order of the input

Every input of the player passes the same steps in a fixed order, and a press stays with the step that took it until it is released:

1. The platform reports the input, and the engine turns the mouse into fingers or the fingers into the mouse when the app asks for it.
2. The filters hear it as it arrives, in the order they were added. The first filter that takes an input keeps it from every later step.
3. The state of the devices takes what the filters left at once, and the listeners of `input.on` hear it at the start of the next frame, the UI first and then the app.
4. The UI answers the presses it captures, as the next sections explain.
5. The action map reads what is left once per frame.

A filter suits a plugin or an app that turns some input into something of its own before anything else sees it, such as the keys of a remote that drive a camera or a debug key that must never reach the game. The function `input.addFilter(fn, {owner})` adds one, which hears each key, character, movement of the mouse, scroll and finger as a table, with the fields of the [input events](../lua-api/input.md#events), and returns `true` to take it. A filter hears one finger at a time, so it can take one finger and leave the others to the app. A filter that takes a key, a mouse button or a finger as it goes down keeps that press: its repeats, the moves of the mouse while the button is held and its release reach that filter alone, even when the filter was removed in between. The edits of native text fields always reach their fields, and gamepads and the devices of plugins are state, so filters never hear them. A filter that fails lets the input pass and shows its error on the error screen. The filter ends with its owner or with the `Connection` it returns.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        -- F1 toggles the overlay of the app, and no scene, GUI or action ever sees it.
        input.addFilter(function(event)
            if event.key ~= 'f1' then
                return false
            end

            if event.type == 'keyDown' and not event['repeat'] then
                self.overlay = not self.overlay
            end

            return true
        end, {owner = self})
    end,
})
```

A plugin of any language adds a filter through the service `haylen.input.Filters` of the [contract](../reference/contract.md), with an object that answers `filter`. Its positions are in the units of the design of the app, or in the points of a display that a plugin provides. A plugin of C++ derives from `haylen::input::FilterProvider`:

<!-- example
void saveScreenshot();
-->
```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/FilterProvider.hpp"
#include "haylen/input/FiltersClient.hpp"

// Takes F12, which saves a picture of the screen, so the app never hears it.
class ScreenshotKey final : public haylen::input::FilterProvider {
  public:
    bool filter(const haylen::input::FilterClient::Input& input) override {
        if (input.key != "f12") {
            return false;
        }

        if (input.type == haylen::input::EventType::KeyDown && !input.repeat) {
            saveScreenshot();
        }

        return true;
    }
};

HaylenHandle addScreenshotKey(haylen::core::Engine& engine, ScreenshotKey& key, HaylenOwner owner) {
    using haylen::input::FiltersClient;

    const FiltersClient filters(engine.findObject(haylen::core::Names::intern(FiltersClient::kName)));
    return filters.add(key.getClient(), owner);
}
```

### The pointer

The action map reads `mouse:` bindings as released for a press that went down while the UI owned the pointer, until the button is released. So an action bound to `mouse:left` never goes down when the player clicks a HUD button. A drag that started in the game keeps its action down while it crosses the UI. The mouse functions of `haylen.input` still report every click.

The function `ui.usingPointer()` returns `true` while the mouse is over something the UI owns. The function `ui.usingPointer(id)` answers for the finger with that `id`: it is the UI's when it landed on a touch control or pressed on the UI, and every other finger is the app's, a finger on a play area among them, so a second finger on the world stays the app's while the thumb holds a touch stick. The function `ui.usingKeyboard()` returns `true` while a text field has the focus. Code that reads the devices directly checks them first, so a tap on a touch button never counts as a tap on the world.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    update = function(self, dt)
        if input.mousePressed('left') and not ui.usingPointer() then
            print('Select the unit at ' .. table.concat({input.mousePosition()}, ', ') .. '.')
        end
        for _, touch in ipairs(input.touches()) do
            if touch.phase == 'began' and not ui.usingPointer(touch.id) then
                print('Select the unit at ' .. touch.x .. ', ' .. touch.y .. '.')
            end
        end
        if input.keyPressed('h') and not ui.usingKeyboard() then
            print('Toggle the help.')
        end
    end,
})
```

### Who owns the keyboard and the gamepad

The keyboard, gamepads and TV remotes drive the UI through its navigation actions, and the game through the action map. The focus decides which side hears a press:

- **A control has the focus.** The UI owns the navigation input. The directions, accept, cancel, menu, Tab and `uiFocus` move and press its controls. The actions `uiPagePrevious`, `uiPageNext`, `uiFirst` and `uiLast` page through its collections. The action map reads their keys, buttons and the left stick as up.
- **A play area has the focus.** The game owns the directions, accept and menu. So the arrows, WASD, the directional pad, the left stick, Space, Enter and the south button reach the action map and never move the focus. Cancel, Tab and `uiFocus` still belong to the UI. So Escape, the east button and the Menu button of a TV remote reach the `onCancel` handler of the GUI. Tab and `uiFocus` move the focus to the controls of the GUI and back.
- **Nothing has the focus.** The action map reads every key. The UI takes only the presses it answers itself, such as the cancel that closes a popup.

A press stays with the side that took it until it is released. A key held in the game keeps moving the game after Tab moved the focus to a control, and the control never sees it repeat. A key held on a control stays with the UI after the focus moved to the play area.

### The play area

A [play area](../lua-api/ui.md#uiplayareaproperties) is the part of a GUI where the game shows, usually the space a screen leaves between its controls. It is a place the focus can go, which stands for the game.

- A click or a touch on it gives it the focus and still reaches the game, which reads `mouse:` bindings and touches as usual. A click on a control gives the focus to the control.
- The action `uiFocus` moves the focus from the play area to the control that had it last, or to the first control of the GUI, and back. It is the View button of gamepads by default. An app remaps it like any navigation action, such as to the `pause` key that the play and pause button of a TV remote sends.
- The command `gui:command(id, 'focus')` moves the focus from code, and `ui.focusOwner()` returns `'control'`, `'playArea'` or `'none'`.

This complete example shows a level next to a side panel. The hero walks with the arrows, WASD, the stick or the remote while the world has the focus. Tab, the View button or the play and pause button move the focus to the zoom slider, which then takes the arrows. A click on the world gives the focus back to the game.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:up', 'key:w', 'button:dpadUp'}, down = {'key:down', 'key:s', 'button:dpadDown'}, left = {'key:left', 'key:a', 'button:dpadLeft'}, right = {'key:right', 'key:d', 'button:dpadRight'}, bindings = {'stick:left', 'virtualStick:move'}},
    {name = 'jump', type = 'button', bindings = {'key:space', 'key:enter', 'button:south', 'virtual:jump'}},
    {name = 'uiFocus', type = 'button', bindings = {'button:back', 'key:pause'}},
}})

local Level = {}
Level.__index = Level

function Level:enter()
    self.x, self.y, self.zoom = 0, 0, 2
    self.gui = ui.mount(ui.row{
        onCancel = function()
            scene.pop()
        end,
        ui.playArea{id = 'world', grow = 1, autofocus = true},
        ui.column{
            width = 360,
            ui.slider{id = 'zoom', min = 1, max = 4, value = 2, onChange = function(event)
                self.zoom = event.value
            end},
            ui.touchButton{action = 'jump', text = 'Jump', touchOnly = true},
        },
    }, {owner = self})
end

function Level:update(dt)
    local dx, dy = input.vector('move')
    self.x = self.x + dx * 180 * dt
    self.y = self.y + dy * 180 * dt
    if input.pressed('jump') then
        print('Jump, with the focus on ' .. ui.focusOwner() .. '.')
    end
end

scene.push(setmetatable({}, Level))
```

### Going back

A screen goes back with the `onCancel` handler of its GUI root, not with an action of its own. The action `uiCancel` reaches the root only when no popup, combo list, dialog or edit answers it first. So the Escape that closes a combo list never leaves the screen, and the next Escape does. A game that pauses with Escape has two choices. It gives its screen a play area, whose GUI hears the cancel, or it leaves the focus empty, so that its `pause` action hears it.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Settings = {}
Settings.__index = Settings

function Settings:enter()
    self.gui = ui.mount(ui.column{
        onCancel = function()
            scene.pop()
        end,
        ui.combo{id = 'quality', autofocus = true, items = {{id = 'low', text = 'Low'}, {id = 'high', text = 'High'}}, selected = 'high'},
    })
end

function Settings:exit()
    self.gui:close()
end

scene.push(setmetatable({}, Settings))
```

### What the UI captures

A press that the UI answers itself never triggers an action, the same way the action map leaves alone a mouse button that went down over the UI. At the end of every frame, the UI captures for the next frame the keys, and the buttons and axes of the gamepads it hears, of the presses it will answer:

- The bindings of every navigation action and Tab, while a control has the focus.
- The bindings of `uiCancel` and Tab while a play area has the focus. By default `uiCancel` is Escape, the east button and the Menu button of a TV remote.
- The bindings of `uiCancel` while something waits for a cancel. That is an open popup, combo list, menu or dialog, a control being edited, a carried item, or the focus inside a window that closes.
- The bindings of `uiFocus` while a GUI has the focus or draws a play area.
- Every key while a text field edits. That includes iOS, iPadOS, tvOS and Mac Catalyst, where a hardware keyboard still reports keys while the native field edits.
- Every key and gamepad button while a `keyCapture` listens.

A key, button or axis pressed while it is captured belongs to the UI until it is released. An action bound to it reads as up for that whole press, even after the popup it closed is gone. A captured axis holds the stick it belongs to. The functions `input.keyCaptured(key)`, `input.gamepadButtonCaptured(button)` and `input.gamepadAxisCaptured(axis)` tell whether a press belongs to the UI, for apps that also read the keyboard directly, whose functions keep reporting every key.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        -- The Escape that closed a popup belongs to the UI, so it never quits the level.
        if input.keyPressed('escape') and not input.keyCaptured('escape') then
            print('Escape reached the game.')
        end
    end,
})
```

## Local multiplayer

In a local multiplayer game, each player gets an action map of their own. The function [`input.newActionMap(options)`](../lua-api/input.md#inputnewactionmapoptions) makes a map that reads only the devices its options name: the keyboard, the mouse, one gamepad or none, and the virtual controls. The option `virtualPrefix` goes in front of the names of `virtual:` bindings, so two touch layouts on one screen drive two players. Every map loads the same documents as the default map. It updates at the start of every frame and every fixed step, and it leaves the engine once Lua lets go of it. The functions of the module, such as `input.down`, read the default map, which `input.actions()` returns as a map too.

The UI hears the gamepads that the default map reads, every gamepad by default. A game whose menus belong to one player sets the devices of the default map to the gamepad of that player, such as `input.actions().devices = {gamepad = 1}`. Then only that gamepad moves the focus and presses the controls, and the UI captures no press of the other gamepads, which reach the maps of their players while a control has the focus.

A game whose players each hold their own devices pairs each player as a user with [`input.addUser(options)`](../lua-api/input.md#inputadduseroptions). A user holds the keyboard, the mouse or one gamepad, which no other user may hold, and reads them through an action map of its own, `user.actions`. A join screen finds the gamepad that pressed a button with `input.findGamepadPress('start')`, which returns the lowest index of a gamepad that pressed it in this frame, and `input.gamepadUser(index)` tells whether a user holds it already. When the gamepad of a user is removed, the user is lost, and the events `userDeviceLost` and `userDeviceRegained` of [`haylen.events`](../lua-api/events.md#engine-events) tell when it leaves and when a gamepad comes back at its index. So a game pauses while a player has no gamepad and resumes when it comes back. A user lasts until `user:remove()` or the end of its owner.

```lua
local events = require('haylen.events')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        -- The keyboard player joins at once and never reads a gamepad.
        input.addUser({keyboard = true, mouse = true, actions = 'input/fight.json', owner = self})
        events.on('userDeviceLost', function(info)
            haylen.setPaused(true)
        end, {owner = self})
        events.on('userDeviceRegained', function(info)
            haylen.setPaused(false)
        end, {owner = self})
    end,
    update = function(self, dt)
        -- A gamepad that presses Start joins as a new player.
        local pad = input.findGamepadPress('start')
        if pad and not input.gamepadUser(pad) and #input.users() < 4 then
            input.addUser({gamepad = pad, actions = 'input/fight.json', owner = self})
        end
        for _, user in ipairs(input.users()) do
            if user.actions:pressed('attack') then
                print('Player ' .. user.id .. ' attacks.')
            end
        end
    end,
})
```

In a fixed step, `map:stepButtons(list)` returns one integer per player, with a bit for each action of the list that is down in the step. Recordings and bots keep this one number per player and step.

## Sequences of moves

Action games read moves, not single buttons. A double tap runs. A jump and an attack on the same step make a jump attack. A sequence of defend, forward and attack makes a special. A press stays kept for a few steps, so it lands when the character can act. And the clock stops during hit stop, the short freeze when a blow lands.

The [`'sequence'` trigger](../lua-api/input.md#sequences) does this in the action map of each character, on fixed steps, so the same presses always make the same moves. A sequence action names the actions it presses in order and the seconds they fit in. Of the sequences that complete on one step, the one of the highest priority presses, and the one defined first wins a tie. It takes the buffered presses of its actions, so the attack that ends a special acts no more. The map names the back and forward actions of a character that faces right in its `directions`, and its `facing` turns them around. A `frozen` map keeps its buffered presses during hit stop. The `buffer` of each action keeps its press, in seconds of fixed steps, so a buffer of `0.15` keeps a move for 10 steps at 60 steps a second. The character reads its moves with `map:consumePress` in `fixedUpdate`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local fighter = input.newActionMap({gamepad = 1, actions = {
    actions = {
        {name = 'left', type = 'button', bindings = {'button:dpadLeft'}},
        {name = 'right', type = 'button', bindings = {'button:dpadRight'}},
        {name = 'jump', type = 'button', bindings = {'button:south'}, buffer = 0.13},
        {name = 'attack', type = 'button', bindings = {'button:west'}, buffer = 0.13},
        {name = 'defend', type = 'button', bindings = {'button:east'}, buffer = 0.13},
        {name = 'dash', type = 'button', buffer = 0.13, trigger = {type = 'sequence', actions = {'right', 'right'}, seconds = 0.16, priority = 1}},
        {name = 'special', type = 'button', buffer = 0.13, trigger = {type = 'sequence', actions = {'defend', 'right', 'attack'}, seconds = 0.33, priority = 3}},
    },
    directions = {back = 'left', forward = 'right'},
}})
local moves = {'special', 'dash', 'attack', 'jump'}

scene.push({
    facing = 1,
    hitStop = 0,
    fixedUpdate = function(self, step)
        self.hitStop = math.max(0, self.hitStop - step)
        fighter.frozen = self.hitStop > 0
        fighter.facing = self.facing
        if self.hitStop > 0 then
            return
        end
        for _, move in ipairs(moves) do
            if fighter:consumePress(move) then
                print('The fighter does ' .. move .. '.')
                break
            end
        end
    end,
})
```

## Recording and replay

A recording keeps the buttons of every player on every fixed step. The function [`input.newRecording({buttons, players, data})`](../lua-api/input.md#inputnewrecordingoptions) makes one. Each step writes the buttons as masks, or reads them from action maps. The recording also keeps the identifier and the fixed rate of the app, and a string of the app, such as `random:save()` of each seeded generator.

The methods `recording:encode()` and `input.decodeRecording(bytes)` move a recording through files, saves and servers. The function `input.newPlayback(recording)` hands the steps back, so a replay feeds `playback:mask(player)` wherever the game read the masks of the players. The method [`map:play(playback, {player})`](../lua-api/input.md#mapplayplayback-options) plays the masks of a player into an action map in place of its bindings, so its step state, its buffered presses and its [sequences](#sequences-of-moves) replay exactly.

A run replays exactly when the app follows three rules:

1. It reads input only through those masks, or through the step state of maps that play them.
2. It restores its generators with `random:restore(playback.data)`.
3. It steps its simulation in `fixedUpdate`.

The optional hash of each step finds the first step where a replay goes another way. Automated playtests run a recording on the headless player, which fails on any error. Physics steps to the same state on every platform and on any number of threads. The math functions of the C library, such as `math.sin`, may differ in their last bit between platforms, so a replay that crosses platforms takes its sines and powers from `haylen.math`, as [the same result on every platform](../core/math.md#the-same-result-on-every-platform) explains.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')

local buttons = {'left', 'right', 'jump'}
local random = m.random(7)
local recording = input.newRecording({buttons = buttons, data = random:save()})
local playback = nil

scene.push({
    fixedUpdate = function(self, step)
        local mask
        if playback then
            mask = playback:mask(1)
            playback:advance()
        else
            mask = input.actions():stepButtons(buttons)
            recording:write(1, mask)
            recording:advance()
        end
        self.jumping = mask & 0x4 ~= 0
    end,
    -- Replays the run from its first step with the same random numbers.
    replay = function(self)
        playback = input.newPlayback(input.decodeRecording(recording:encode()))
        random:restore(playback.data)
    end,
})
```

### Recordings of plugins

The engine part of a plugin records and replays the same way, such as a plugin that uploads the replay of a match. The service `haylen.input.Recordings` makes a recording, takes the buttons of each player on each step and turns it into bytes and back. The service `haylen.input.Playbacks` plays a recording step by step, and `play` of `haylen.input.ActionMaps` plays one of its players into an [action map](#action-maps-from-plugins). Players count from 1, and the bytes are the same that scripts read and write, so a script replays what a plugin recorded.

This function of C records one fixed step. The plugin calls it in its hook of the stage `haylen.stage.fixedUpdate`.

```c
#include <string.h>

#include "haylen/contract/c/HaylenInput.h"

// Records the actions "left", "right" and "jump" of the default map, in the order of the buttons of the recording.
static HaylenResult recordStep(HaylenObject actions, HaylenObject recordings, HaylenHandle recording, HaylenError* error) {
    static const HaylenString names[3] = {{"left", 4}, {"right", 5}, {"jump", 4}};
    const HaylenInputActionMapsTable* maps = (const HaylenInputActionMapsTable*)actions.table;
    const HaylenInputRecordingsTable* table = (const HaylenInputRecordingsTable*)recordings.table;
    HaylenInputRecordingsStep step;
    uint32_t buttons = 0;
    memset(&step, 0, sizeof step);
    step.header.type = HAYLEN_INPUT_RECORDINGS_STEP_TYPE;
    HaylenResult result = maps->readStepButtons(actions.self, 0, names, 3, &buttons, error);
    if (result == HAYLEN_RESULT_OK) {
        result = table->write(recordings.self, recording, 1, buttons, error);
    }

    return result == HAYLEN_RESULT_OK ? table->advance(recordings.self, recording, &step, error) : result;
}
```

## The Haylen Island actions

The sample Haylen Island defines five actions in `samples/games/tiny-island/content/input/actions.json`, and loads them in `source/main.lua` before the first scene.

```json
{
    "actions": [
        {
            "name": "move",
            "type": "vector",
            "up": ["key:w", "key:up", "button:dpadUp"],
            "down": ["key:s", "key:down", "button:dpadDown"],
            "left": ["key:a", "key:left", "button:dpadLeft"],
            "right": ["key:d", "key:right", "button:dpadRight"],
            "bindings": ["stick:left", "virtualStick:move"]
        },
        {"name": "attack", "type": "button", "bindings": ["key:space", "mouse:left", "button:south", "virtual:attack"]},
        {"name": "special", "type": "button", "bindings": ["key:leftShift", "mouse:right", "button:west", "virtual:special"]},
        {"name": "interact", "type": "button", "bindings": ["key:e", "button:east", "virtual:interact"]},
        {"name": "pause", "type": "button", "bindings": ["key:escape", "button:start"]}
    ]
}
```

| Action | Keyboard and mouse | Gamepad | Touch |
| --- | --- | --- | --- |
| `move` | WASD or the arrow keys | The left stick or the directional pad | A floating `touchStick` |
| `attack` | Space or a left click | South (A) | A `touchButton` |
| `special` | Left Shift or a right click | West (X) | A `touchButton` |
| `interact` | E | East (B) | A `touchButton` |
| `pause` | Escape | Start | The pause button of the HUD |

The action `move` mixes three kinds of input in one action: the directions of keys and of the directional pad, the left stick, and the virtual stick of the HUD. The player reads it once and never asks which device moved it.

```lua
local input = require('haylen.input')

local player = {}

function player:update(dt)
    local mx, my = input.vector('move')
    self.x, self.y = self.x + mx * self.speed * dt, self.y + my * self.speed * dt
    self.guarding = self.class.special == 'guard' and input.down('special')
    if input.pressed('attack') and self.cooldown <= 0 and not self.guarding then
        self:attack()
    elseif self.class.special ~= 'guard' and input.pressed('special') and self.specialCooldown <= 0 then
        self:special()
    end
end

return player
```

- One action can mean different things for each class. The warrior guards while `special` is held, so the game reads `input.down('special')`. The other classes fire their special once per press with `input.pressed('special')`.
- The game reads `interact` with `input.down`, which doubles the reach for feeding the fire while it is held.
- The gameplay scene reads `input.pressed('pause')`, so Escape and Start open the pause menu during a run. In the menu a button has the focus, so Escape belongs to the UI and closes the menu through the `onCancel` handler of its GUI root, while Start still reaches `input.pressed('pause')`.
- The settings and class selection screens go back with the `onCancel` handler of their GUI root. The `uiCancel` action of the UI fires it with Escape and the east button, as [going back](#going-back) describes.
- The HUD in `samples/games/tiny-island/source/ui/hud.lua` drives the virtual inputs with a floating `touchStick` for `move`, and `touchButton` controls for `attack`, `special` and `interact`, all with `touchOnly = true`. The pause button of the HUD is a plain icon button that opens the pause menu directly.
- When the pause menu covers the run, the gameplay scene hides the HUD and calls `input.clearVirtual()`, so nothing stays pressed while the game is paused.

## From C++

C++ code reaches the same input through these classes. The plugin `haylen.input` owns them and provides each one as a service, which `engine.getService<T>()` finds, as it provides `haylen::input::GamepadMotion`, `haylen::input::PointerEmulation` and `haylen::input::AppTextField`:

- The class `haylen::input::Input` of `haylen/input/Input.hpp`, which `engine.getService<haylen::input::Input>()` returns, holds the state of the devices. Its `getTouches()` holds the fingers of the app and `getControlTouches()` the fingers that landed on a touch control. The UI plugin hands it the areas of the touch controls of every frame it draws with `setControlAreas`, and a component of a plugin that draws a touch control of its own marks its area with `Context::addTouchControl`, as the built-in ones do.
- The class `haylen::input::ActionMap` of `haylen/input/ActionMap.hpp`, whose default map `getDefault()` of `ActionMaps` returns, loads the same JSON documents. It also defines and removes actions one by one in code, with `ActionMap::Action`, `ActionMap::Binding` and `ActionMap::Trigger`, and its contexts with `setContext` and `removeContext`, which take an `ActionMap::Context`. Its `on(event, listener, owner)` calls the listener with an `ActionMap::Edge` for each action that goes down or up, until the `core::Lifetime` ends.
- The class `haylen::input::ActionMaps` of `haylen/input/ActionMaps.hpp`, which `engine.getService<haylen::input::ActionMaps>()` returns, holds every map. The UI plugin hands the keys and buttons it captures to every map through it. Its method `create(devices)` makes the map of a player with its `ActionMap::Devices`.
- The sequences of an `ActionMap` read its `setDirections`, `setFacing` and `setFrozen`, and its `play(playback, player)` plays a player of an `input::Playback` of `haylen/input/Playback.hpp` into the map. The method `checkApp` of `input::Recording` refuses a recording of another app or of another fixed rate.
- The service `haylen::input::VirtualInput` holds what touch controls write, and the service `haylen::input::GestureRecognizer` recognizes the gestures.
- The class `haylen::input::Users` of `haylen/input/Users.hpp`, which `getUsers()` of `ActionMaps` returns, pairs the users with their devices. Its `add` takes an action map that `ActionMaps::create` made, a `Users::Pairing` and the owner of the user. A pairing starts with no device, as in Lua, so a user holds only what it names, such as `{.gamepad = 0}` for the first gamepad. A plugin reaches the map of a user with `fromUser` of `haylen.input.ActionMaps`. Plugins of every language reach the users through `haylen.input.Users` of the contract, whose events `UserDeviceLost` and `UserDeviceRegained` reach the bus.
- The class `haylen::input::Gamepads` of `haylen/input/Gamepads.hpp`, which `engine.getService<haylen::input::Gamepads>()` returns, places the gamepads of the platform and the virtual gamepads at the indices of the app and runs their rumbles with `rumble(index, {.low = low, .high = high, .duration = seconds})`. The service `haylen.input.VirtualGamepads` of the contract, whose client is `haylen::input::VirtualGamepadsClient` of `haylen/input/VirtualGamepadsClient.hpp`, adds virtual gamepads through it.
- The method `postInput` of `haylen::core::Engine` posts input of the player that the engine handles at the start of the next frame.
- The service `haylen.input.Devices` of the contract, whose client is `haylen::input::DevicesClient` of `haylen/input/DevicesClient.hpp`, adds the devices of plugins, and `Input` reads their controls with `findControl`, `isControlDown`, `isControlPressed` and `isControlReleased` by their paths and lists them with `getDevices`.
- The class `haylen::input::Controls` of `haylen/input/Controls.hpp` turns keys, mouse buttons, gamepad buttons and gamepad axes into the names that bindings and Lua use, and back.

The [architecture guide](../core/architecture.md) shows where the frame updates them, and the [Lua guide](../core/lua.md) covers the scripting side.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"

// Moves a hero with the action "move" of the default map, from any device.
void steer(haylen::core::Engine& engine, haylen::math::Vec2& hero, float dt) {
    const haylen::input::ActionMap& actions = *engine.getService<haylen::input::ActionMaps>().getDefault();
    hero += actions.getVector("move") * (200.0F * dt);
}
```
