# 👆 Pointer and gestures

This guide explains how a GUI decides which node a mouse, a finger or a pen reaches: the display list that every GUI records as it draws, the hit test that reads it, the gesture arena where the nodes under a pointer compete for it, and how touch controls, scroll areas and hovering pointers fit in. The [UI guide](ui.md#the-pointer) shows how gameplay shares the pointer with the interface, and the [`haylen.ui` reference](../lua-api/ui.md) lists every function and property.

## The display list

Every GUI records the nodes it draws in a frame into its display list, in the order it paints them. Each entry holds the rectangle where the node drew, after its translation, its transform offset and the scroll of the areas around it, the clip that cut it, how it takes the pointer and the node it lies in. The list is what the person saw, so a hit test always answers for the last frame on the screen. The GUI records into storage that the next frame reuses, so a frame that draws what the frame before it drew allocates nothing. A GUI that stops drawing, because it is hidden or its scene is covered, empties its list.

## Hit testing

A hit test walks the display list from the last node painted to the first and stops at the first node that takes the point. Each node takes the pointer in one of three ways:

- A control, such as a button, a slider or a touch control, takes the pointer where it covers.
- A surface blocks the pointer over its whole box, so nothing under it hears the pointer. Cards, panels, scroll areas, lists, dialogs and windows block.
- A container, a label or an image lets the pointer pass through its empty space to what lies under it, while the nodes inside it still take it where they cover.

A node with `pointer = 'none'` lets the pointer through, with every node inside it, wherever it covers. Use it for a decoration that lies over a play area, such as a vignette or a glow, so the game still hears the fingers under it.

The nodes with a higher `zIndex` paint later and so take the pointer first where siblings overlap. A node cut by its parent with `overflow = 'clip'`, or by a scroll area, takes the pointer only inside the clip.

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

## The gesture arena

A pointer that goes down on a GUI opens a gesture arena. Its members are the gestures that the nodes under the pointer want, from the innermost node out: the tap of a control, a long press, a source of drag and drop, a control that claims the pointer, and the scroll of an area along each axis it can scroll. One member wins, and the arena records why. The rules follow the touch screens of the platforms:

- A control that claims the pointer wins at once, such as a touch stick or a touch button. The pointer stays with it until it lifts, wherever it moves.
- A finger that lands on content that glides catches it. The area wins at once, the content stops, and nothing is pressed.
- A finger that travels past the slop along an axis goes to the innermost area that can scroll along that axis. So a drag that starts on a button scrolls the list, and a vertical drag over a horizontal strip scrolls the page around it.
- A finger that travels past the slop in any direction presses nothing. The mouse keeps its press, so a release back over the control still taps it.
- The mouse and a pen drag a source of drag and drop once they travel past the slop. A finger drags it after a long press.
- A pointer held still for the long press duration of the theme, the metric `longPressDuration`, goes to the long press.
- A second finger on the screen cancels the presses of every finger whose arena nobody won yet, so a pinch or a swipe with two fingers never taps. A finger that a control claimed does not count, so a stick under one thumb never cancels the tap of the other thumb.
- A release before any of these makes the press a tap. A flick that lifts past the slop before its area took it still gives the area the finger, so its content flings on.

The slop is 12 points of the screen, so a finger travels the same distance on every display, whatever the scale of the UI.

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

The layer of the GUIs lies over the layer of Dear ImGui in the [layer stack](ui.md#layers-and-the-input-router). A node that wins its arena at once, such as a touch control that claims a finger, hears every later event of that pointer and nothing else does: not Dear ImGui, not the other nodes and not the game. Every other press over what the GUIs drew goes on to the controls, which press, drag and scroll as the arena follows the same pointer. A press on empty space goes to the game.

The controls and the kinds read the pointer of each frame from one `ui::PointerFrame` of `haylen/ui/input/PointerFrame.hpp`, which `context.getBackend().getPointer()` returns: where the pointer stands, how far it moved, whether it is a finger, and for each button whether it is down, went down or let go in the frame, where it went down, how long it has been held, how far it travelled and how many quick presses its press ends. The UI backend keeps the pointer events of the platform in a queue and takes the events of each frame from it by the rule of Dear ImGui, which spreads the inputs that came between two frames over the frames that follow. So a press and a release that come between two frames press in one frame and let go in the next, a press where the pointer only arrives lands in the frame after the pointer arrived there, and the frame and the items of Dear ImGui always read the same press, drag and release.

A touch button with `slideIn = true` also takes a pressed pointer that slides onto it from anywhere, unless a control claimed that pointer, and lets it go when it slides off. A node that stops drawing while it holds a pointer, because it or its GUI hides, hears that its pointer was cancelled and never hears that pointer again.

## Hovering pointers

The mouse and a pen that hover tell the nodes under them that they enter and leave. The nodes that the pointer was over and the nodes it is over share their outer nodes, which hear nothing. So the nodes it left hear it leave from the innermost out, and the nodes it reached hear it enter from the outermost in.

## Gestures of a kind in C++

A kind of a plugin takes part in hit tests and arenas through three methods of `ui::Component`, the same ones the built-in kinds use. The method `getPointerCoverage` says how the node takes the pointer. The method `getGestureInterest` returns the `ui::GestureInterest` of a pointer that goes down on the node or inside it. The method `handlePointer` hears the pointer once the node holds it.

```cpp
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/input/InputContext.hpp"

namespace maps {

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

    void render(haylen::ui::Context&, const haylen::math::Rect&) override {}

  private:
    haylen::math::Vec2 knob;
};

} // namespace maps
```

The class `ui::GestureArena` holds the rules of the arena on its own, so a layer of a plugin that hit tests a surface of its own runs the same rules. It keeps its pointers and their members in fixed storage and never allocates.
