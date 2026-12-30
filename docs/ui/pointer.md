# 👆 Pointer and gestures

This guide explains how a GUI decides which node a mouse, a finger or a pen reaches: the display list that every GUI records as it draws, the hit test that reads it, the gesture arena where the nodes under a pointer compete for it, and how touch controls, scroll areas and hovering pointers fit in. The [UI guide](ui.md#the-pointer) shows how gameplay shares the pointer with the interface, and the [`haylen.ui` reference](../lua-api/ui.md) lists every function and property.

## The display list

Every GUI records the nodes it draws in a frame into its display list, in the order it paints them. Each entry holds the rectangle where the node drew, after its translation, its transform offset and the scroll of the areas around it, the clip that cut it, how it takes the pointer and the node it lies in. The list is what the person saw, so a hit test always answers for the last frame on the screen. The GUI records into storage that the next frame reuses, so a frame that draws what the frame before it drew allocates nothing. A GUI that stops drawing, because it is hidden or its scene is covered, empties its list.

## Hit testing

A hit test walks the display list from the last node painted to the first and stops at the first node that takes the point. Each node takes the pointer in one of three ways:

- A control, such as a button, a slider or a touch control, takes the pointer where it covers. So does any node that answers a pointer over it: a node with a `tooltip`, a `cursor` or a handler of pointer events, such as `onHover`.
- A surface blocks the pointer over its whole box, so nothing under it hears the pointer. Cards, panels, scroll areas, lists, dialogs and windows block.
- A container, a label or an image lets the pointer pass through its empty space to what lies under it, while the nodes inside it still take it where they cover.

A node with `pointer = 'none'` lets the pointer through, with every node inside it, wherever it covers. Use it for a decoration that lies over a play area, such as a vignette or a glow, so the game still hears the fingers under it.

The nodes with a higher `zIndex` paint later and so take the pointer first where siblings overlap. A node cut by its parent with `overflow = 'clip'`, or by a scroll area, takes the pointer only inside the clip. A clip cuts only the window it was drawn in, so the menu of a combo box or a context menu inside a list, which shows in a window of its own above every GUI, takes the pointer on every row it shows, even where it hangs past the edge of the list. A scroll area keeps its offset itself and draws its content into the display list of its GUI, moved by that offset inside its clip, so the hit test finds a row of a scrolled list where it shows.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    enter = function(self)
        self.hud = ui.mount(ui.stack{
            ui.image{image = 'ui/vignette.png', pointer = 'none'},
            ui.button{id = 'map', text = 'Map', align = 'end'},
        }, {placement = 'screen', owner = self})
    end,
    update = function(self, dt)
        local x, y = input.mousePosition()
        local node = self.hud:hitTest(x, y)
        self.overMap = node ~= nil and node.id == 'map'
    end,
})
```

The GUIs of the app lie in the order they draw. The layer of the GUIs hit tests them from the top, skips a GUI that takes no input, such as one under a modal presentation, and skips a GUI where the point lies outside the clip it drew in, such as a screen that slides in.

## Touch targets

A finger is less precise than a mouse, so every system asks for a least size of what a finger presses. The UI gives a smaller control that size by itself. The control looks the same, and the mouse still presses only what shows.

| System | Least size |
| --- | --- |
| Android, with Wear OS | 48 points |
| Android Automotive OS | 76 points |
| Apple Vision Pro | 60 points |
| iPhone and iPad | 44 points |
| Windows | 40 points |
| Every other system and the web | 44 points |

The area grows evenly around the middle of the control. A button 30 points wide on an iPhone takes a finger up to 7 points past its left and its right edge. These rules decide who gets a finger:

- A control under the finger always takes it. So a small button never takes a finger from the button beside it.
- Between small controls, the nearest one takes the finger. So two small neighbors share the space between them.
- A play area, a panel and an area that scrolls leave the finger to a small control that lies on them. So a small pause button over a game is easy to press.
- A control takes a finger only inside the clip that cuts it, and never where a panel or another node that takes the pointer covers the place.

A theme sets another size for the whole app with the metric `touchTarget`, and a node sets its own with the property `touchTarget`. Both are in design units, and `0` keeps the finger to what shows.

```lua
local ui = require('haylen.ui')

ui.addTheme({name = 'game', metrics = {touchTarget = 72}})
ui.setTheme('game')

ui.mount(ui.row{gap = 8,
    ui.button{id = 'pause', icon = 'icons/pause.png', width = 36, height = 36},
    ui.button{id = 'erase', text = 'Erase', width = 48, height = 24, touchTarget = 0},
})
```

## The gesture arena

A finger never holds quite still, so a small movement is no drag. The slop is the distance that a pointer may travel and still count as still, 12 points of the screen, the same on every display and at every scale of the UI. On iPhones and iPads it is the 10 points after which the scroll views of the system follow a finger, and on Android the slop of the device, 8 points unless its maker set another one, as [`system.info()`](../lua-api/system.md#systeminfo) tells.

A pointer that goes down on a GUI opens a gesture arena. Its members are the gestures that the nodes under the pointer want, from the innermost node out: the tap of a control, a long press, a source of drag and drop, a control that claims the pointer, the scroll of an area along each axis it can scroll, the pan of a surface that moves along an axis, such as a sheet or a message, and the pinch of a view that two fingers scale, such as an image view. One member wins, and the arena records why. The rules follow the touch screens of the platforms:

- A control that claims the pointer wins at once, such as a touch stick or a touch button. The pointer stays with it until it lifts, wherever it moves.
- A finger that lands on content that glides catches it. The area wins at once, the content stops, and nothing is pressed.
- A finger that travels past the slop along an axis goes to the innermost area that can scroll along that axis. So a drag that starts on a button scrolls the list, and a vertical drag over a horizontal strip scrolls the page around it. Areas inside each other along the same axis then share the finger, as [nested areas](ui.md#nested-areas) explains.
- Any pointer, the mouse included, that travels past the slop along an axis goes to the innermost surface that pans along that axis. So a drag moves a sheet between its detents and a swipe sends a message away with the mouse too, while the mouse never scrolls the content of an area.
- A finger that travels past the slop in any direction presses nothing. The mouse keeps its press, so a release back over the control still taps it.
- The mouse and a precise pen drag a source of drag and drop once they travel past the slop. A finger drags it after a long press.
- A pointer held still for the long press duration of the theme, the metric `longPressDuration`, goes to the innermost long press or source of drag and drop. A theme that does not name the metric, as those of the engine do not, takes the time of the system, which the person sets on Android and which is half a second elsewhere. A source that also listens to `longPress` lifts with a mouse at rest too, and any other source keeps the mouse for the drag that may follow.
- A pointer that travels past the slop where no area scrolls, no surface pans and no source drags along its way goes to the innermost node that listens to `swipe`.
- A second finger that lands on a view that pinches while the first finger holds a press on that view, or on a node inside it, makes a pinch. An image view pinches, and so does every node that listens to `pinchStart`, `pinch` or `pinchEnd`. The view wins the arenas of both fingers, so nothing else presses or scrolls with them, and it reads both fingers until they lift.
- Any other second finger on the screen cancels the presses of every finger whose arena nobody won yet, so a pinch or a swipe with two fingers never taps. A finger that a control claimed does not count, so a stick under one thumb never cancels the tap of the other thumb.
- A second finger that lands on an area while the first one scrolls it goes on with the scroll from where it stands, and a finger that stays on the area goes on once the other lifts. So two thumbs scroll a long list in turns.
- A release before any of these makes the press a tap. A flick that lifts past the slop before its area took it still gives the area the finger, so its content flings on.

A pen that touches the screen follows the rules of a finger, as an Apple Pencil and the stylus of Android do in the apps of their systems, and carries its pressure and tilts in every event. An area whose property `penScrolls` is `false` makes a pen that goes down inside it a precise pointer that follows the rules of the mouse, for that area and every area around it, so a drawing app turns it off on the area that holds its canvas. The [`haylen.ui` reference](../lua-api/ui.md#pens-in-the-ui) shows it.

The function `ui.gestureDecisions()` returns how the last arenas ended, which helps to see why a press scrolled instead of tapping.

```lua
local ui = require('haylen.ui')

local panel = ui.mount(ui.label{id = 'log', text = ''}, {placement = 'screen'})

local function showDecisions()
    local lines = {}
    for _, decision in ipairs(ui.gestureDecisions()) do
        lines[#lines + 1] = (decision.id or 'Nothing') .. ': ' .. (decision.gesture or 'none') .. ', ' .. decision.reason
    end
    panel:set('log', {text = table.concat(lines, '\n')})
end

showDecisions()
```

## Who hears the pointer

The layer of the GUIs lies in the [layer stack](ui.md#layers-and-the-input-router) with the layers of plugins. A node that wins its arena at once, such as a touch control that claims a finger, hears every later event of that pointer and nothing else does: not the other nodes and not the game. Every other press over what the GUIs drew goes to the innermost node under it that taps, long presses or drags, which holds the press while the arena follows the same pointer. When another member wins, such as the scroll of the list around a button, the press passes to the winner and the node hears that its press was cancelled, so it never clicks. A press that ends before anyone won is a tap of the node that holds it. A press on empty space goes to the game, and a play area keeps its press for the game while it takes the focus.

The layer finds what the pointer of the frame lies over at the start of every frame, in what the GUIs drew in the last one, and `PointerState::isOver` of each node on that path answers it while the node draws. A scroll area reads it to take the wheel, a tooltip to show, and a window to come to the front on a press. A finger lies over what it touches only until it lifts.

The controls and the kinds read the pointer of each frame from one `ui::PointerFrame` of `haylen/ui/input/PointerFrame.hpp`, which `context.getBackend().getPointer()` returns: where the pointer stands, how far it moved, whether it is a finger, and for each button whether it is down, went down or let go in the frame, where it went down, how long it has been held, how far it travelled, how many quick presses its press ends in the frame it goes down and how many the last press ended while it is held, so a drag that selects text knows a single press from a double one. The UI backend keeps the pointer events of the platform in a queue and takes the events of each frame from it by one rule, which spreads the inputs that came between two frames over the frames that follow. So a press and a release that come between two frames press in one frame and let go in the next, a press where the pointer only arrives lands in the frame after the pointer arrived there, and every node of the frame reads the same press, drag and release.

Two presses count as a series, such as a double click that selects a word, when the second follows the first soon and close to it. The limits depend on the device:

| Device | Time between two presses | Distance |
| --- | --- | --- |
| A mouse, or a pen that points precisely | The time that the person set for a double click on Windows and macOS, and 0.5 seconds on the other systems | 6 units |
| A finger, or a pen that scrolls as one | The time of the device on Android, and 0.35 seconds on the other systems | 48 units |

A press that dragged farther than the distance ends the series, so two quick flicks never select a word. A click never waits for a second one: a control presses at once, and the second press comes as one more press with its count. An app changes the limits with `doubleTapInterval`, `doubleTapDistance`, `doubleClickInterval` and `doubleClickDistance` of [`input.setGestureSettings`](../lua-api/input.md#inputsetgesturesettingssettings), which the UI, the gestures and the pointers of 3D share:

```lua
local input = require('haylen.input')

-- People who need more time for the second press get it for fingers and the mouse.
input.setGestureSettings({doubleTapInterval = 0.6, doubleClickInterval = 0.9})
```

A touch button with `slideIn = true` also takes a pressed pointer that slides onto it from anywhere, unless a control claimed that pointer, and lets it go when it slides off. A node that stops drawing while it holds a pointer, because it or its GUI hides, hears that its pointer was cancelled and never hears that pointer again.

A press also ends as cancelled when the system takes the finger away, when the window loses the focus, and for the fingers when the screen turns, since what a finger held lies elsewhere from then on. A cancelled press taps nothing, a slider keeps its value, a dragged item goes back to where it was, a list keeps its order and a sheet glides back to where it rested. A finger that stays on the screen holds nothing until it presses again.

## The press of a node

Every node keeps a `ui::PointerState` of `haylen/ui/input/PointerState.hpp`, which `Component::getPointerState()` returns. The GUI layer writes into it every event it hands the node, and the kind reads it while it draws: whether the mouse or a pen hovers the node, and the press that went down on it, with where it went down, where it is, whether it went down since the node last drew, whether it is still down, whether it ended as a tap, whether it was cancelled and the gesture the node won with it. The node settles the state once it drew, so a press that went down and ended between two frames still shows its tap once.

A finger that goes down inside an area that scrolls may still scroll it, so a control there looks pressed only once the finger rested on it for 0.1 seconds. A list therefore never flashes the rows under a finger that starts to scroll. Only the look waits: a tap that ends sooner clicks at once, and the control looks pressed for the next 0.064 seconds, so the person sees what they tapped. The mouse, a precise pen, a control that claims the finger and every control outside an area that scrolls look pressed at once. A kind that draws a press of its own reads the look from `PointerState::getLook`, which also tells after how many seconds it changes, for `Context::requestFrameAfter`.

A node may have parts that press on their own, such as the arrows of a stepper, the thumbs of a range slider or the title bar of a window. A kind names each part with an id and enters its box into the display list while it draws, and the hit test finds the part under the pointer the same way it finds the node. A part that claims the pointer, such as the track of a slider, wins its arena at once, so a drag along it moves the slider instead of scrolling the area around it. The press records the part it went down on and the part under the pointer now, so a button clicks only when the press ends over the part it began on.

```cpp
#include <optional>

#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/input/PointerState.hpp"

namespace maps_plugin {

class Marker final : public haylen::ui::Component {
  public:
    static void describe(haylen::ui::KindBuilder<Marker>& builder) {
        builder.name("maps.Marker");
    }

    [[nodiscard]] haylen::ui::PointerCoverage getPointerCoverage() const noexcept override {
        return haylen::ui::PointerCoverage::Take;
    }

    [[nodiscard]] haylen::ui::GestureInterest getGestureInterest(const haylen::ui::PointerEvent&) const override {
        return {.tap = true};
    }

  protected:
    [[nodiscard]] haylen::math::Vec2 measureContent(haylen::ui::LayoutContext&, const haylen::ui::Constraints&) override {
        return {48.0F, 48.0F};
    }

    void render(haylen::ui::Context&, const haylen::math::Rect2D&) override {
        const haylen::ui::PointerState& pointer = getPointerState();
        const std::optional<haylen::ui::PointerState::Press>& press = pointer.getPress();
        highlighted = pointer.isHovered() || pointer.isPressed();
        if (press && press->tapped) {
            ++taps;
        }
    }

  private:
    bool highlighted = false;
    int taps = 0;
};

} // namespace maps_plugin
```

The keyboard, gamepads and TV remotes press the control that has the focus through the focus navigator, so a control clicks the same way whatever device pressed it. Accept clicks as it goes down. Only where the control, or a node around it, listens to `longPress` does the click wait until accept lets go, and holding accept for the `longPressDuration` gives the long press instead.

A node wants a long press as soon as something listens to its event, `Gui::listen` with `Component::Notice::LongPress` in C++ or an `onLongPress` handler in Lua, and a node without a listener adds no member to the arena. The [reference](../lua-api/ui.md#long-presses-and-double-clicks) lists how every device reaches it and how a menu, a drag and a long press share one node.

```cpp
gui->listen("files", ui::Component::Notice::LongPress, true);
haylen::core::Connection held = ui.on<ui::Component::LongPressed>([](ui::Gui&, const ui::NodeEvent& event, const ui::Component::LongPressed& press) {
    showOptions(event.getId(), press.item);
});
```

## Hovering pointers

The mouse and a pen that hover tell the nodes under them that they enter and leave. The nodes that the pointer was over and the nodes it is over share their outer nodes, which hear nothing. So the nodes it left hear it leave from the innermost out, and the nodes it reached hear it enter from the outermost in.

A mouse or a pen that rests hovers what comes to lie under it as well, such as the next row of a list that the wheel scrolls, or the page that a press opens. The node that leaves from under it hears the leave at once. The node that comes hears the enter once it lies there for a tenth of a second, so the rows of a list that scrolls fast do not flash. Nothing hears a move, since the pointer did not move. The hover stays as it is while a press is down. It never begins while the person goes on with the keys or a gamepad, so a mouse that somebody left on a list does not light up a second row beside the focus. The next move or turn of the wheel brings it back. A finger never hovers.

A node whose kind hands the pointer to something else, such as a `runtimeView` that hands it to an embedded app or the picture of a `nativeView`, also hears every move of the mouse or a pen that hovers it and the wheel over it, which then scrolls no area around it. The kind says so with the method `takesHoverAndWheel` of `ui::Component`, while every other node hears only the enter and the leave and leaves the wheel to the areas that scroll.

## Gestures of a kind in C++

A kind of a plugin takes part in hit tests and arenas through three methods of `ui::Component`, the same ones the built-in kinds use. The method `getPointerCoverage` says how the node takes the pointer. The method `getGestureInterest` returns the `ui::GestureInterest` of a pointer that goes down on the node or inside it. The method `handlePointer` hears the pointer once the node holds it.

```cpp
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/input/InputContext.hpp"

namespace maps_plugin {

class Joystick final : public haylen::ui::Component {
  public:
    static void describe(haylen::ui::KindBuilder<Joystick>& builder) {
        builder.name("maps.Joystick");
    }

    [[nodiscard]] haylen::ui::PointerCoverage getPointerCoverage() const noexcept override {
        return haylen::ui::PointerCoverage::Take;
    }

    [[nodiscard]] haylen::ui::GestureInterest getGestureInterest(const haylen::ui::PointerEvent&) const override {
        return {.claim = true};
    }

    void handlePointer(haylen::ui::InputContext&, const haylen::ui::PointerEvent& event) override {
        if (event.kind == haylen::ui::PointerEvent::Kind::Move) {
            knob = event.position;
        }
    }

  protected:
    [[nodiscard]] haylen::math::Vec2 measureContent(haylen::ui::LayoutContext&, const haylen::ui::Constraints&) override {
        return {200.0F, 200.0F};
    }

    void render(haylen::ui::Context&, const haylen::math::Rect2D&) override {}

  private:
    haylen::math::Vec2 knob;
};

} // namespace maps_plugin
```

The class `ui::GestureArena` holds the rules of the arena on its own, so a layer of a plugin that hit tests a surface of its own runs the same rules. It keeps its pointers and their members in fixed storage and never allocates.
