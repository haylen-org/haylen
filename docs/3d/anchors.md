# 📍 Anchors

This guide explains anchors of 3D: GUIs of `haylen.ui` that follow a point of a 3D world as a camera sees it, such as a name over a character, a price over a product or the marker of an objective. It covers what an anchor follows, how it points at its target with a leader, how it scales with the distance, how it keeps to the edge of the view with an arrow, how it hides or fades behind walls, and how the UI and the 3D renderer share the work.

## What an anchor is

An anchor is an object of `haylen.graphics3d` that knows a camera and a target. In every frame it tells the UI where the target lands on the screen. A GUI follows it once [`gui:anchorTo(anchor)`](../lua-api/ui.md#guianchortoanchor) gives the anchor to the GUI. The GUI keeps every property of a GUI: its theme, its focus rules, its pointer and its text at the full resolution of the UI. Only its place, its scale and its opacity come from the anchor.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local camera = graphics3d.newCamera({position = m.vec3(0, 3, 8), target = m.vec3(0, 1, 0)})
local tag = ui.mount(ui.panel{padding = 8, ui.label{text = 'Ada'}})
tag:anchorTo(graphics3d.newAnchor(camera, m.vec3(0, 1.8, 0)))
```

The function [`graphics3d.newAnchor(camera, target, options)`](../lua-api/graphics3d.md#graphics3dnewanchorcamera-target-options) makes the anchor, and the [reference](../lua-api/graphics3d.md#anchor3d) lists every option.

## What it follows

The target of an anchor is one of three things:

- A `Vec3` is a fixed point of the world in meters, such as the door of a house.
- A `Node3D` of a [node tree](nodes.md) is followed by its world position. The GUI hides while the node is not valid or not visible.
- A `MeshInstance3D` of a [render world](render-worlds.md) is followed by the origin of its transform. The GUI hides while the instance is gone from its world or hidden.

The option `offset` moves the point by meters of the world, such as `m.vec3(0, 1.8, 0)` over the head of a character. The option `pivot` says which point of the GUI sits on the point of the anchor. The default `(0.5, 1)` puts the middle of the bottom edge of the GUI there, so a label stands on top of its point. The property `target` changes what the anchor follows at any time.

```lua
local anchor = graphics3d.newAnchor(camera, hero, {offset = m.vec3(0, 1.8, 0)})
anchor.target = villain
```

## Point with a leader

A callout that names a part of a model sits a little away from the part, so the label does not cover what it names. The option `leader` draws a line from the pivot of the GUI down to the target itself, under the `offset`, with a dot on the target. The value `true` takes the text color of the theme, and a table takes its own `color` and `width` in UI units. The UI draws the line under the GUI and cut to the view of the camera, while the target lies in front of the camera. A GUI that slides along the edge of the view shows its arrow instead.

```lua
local hinge = graphics3d.newAnchor(camera, m.vec3(0.4, 1, 0), {offset = m.vec3(0.3, 0.5, 0), leader = true})
ui.mount(ui.panel{padding = 6, ui.label{text = 'Hinge'}}):anchorTo(hinge)
```

## Scale with the distance

A GUI keeps its size at every distance unless the anchor asks to scale it. The option `scaleDistance` is the distance in meters at which the GUI has its own size. Farther away it shrinks, and nearer it grows, within `minScale` and `maxScale`. So a name over a far character takes less room and the near names stay readable. The UI scales the GUI around its pivot, so the label stays on its point.

```lua
graphics3d.newAnchor(camera, hero, {scaleDistance = 6, minScale = 0.5, maxScale = 1})
```

## Keep to the edge of the view

An objective marker must stay on the screen even when the objective is outside the view. The option `clampToScreen` keeps the GUI inside the view of the camera within the safe area. While the point is in the view, the GUI only slides back inside when it would cross the edge. Once the point leaves the view, the GUI moves along the line from the middle of the view toward the point, as far out as the view lets it, and an arrow in the accent color of the theme points the way. A point behind the camera counts as far outside the view on the side the camera would turn to see it, so the arrow always points the way to turn. The option `arrow = false` keeps the GUI on the edge without the arrow.

```lua
local goal = graphics3d.newAnchor(camera, m.vec3(-20, 0, 15), {clampToScreen = true})
ui.mount(ui.panel{padding = 8, ui.label{text = 'Objective'}}):anchorTo(goal)
```

The anchor takes the `viewport` of its camera as a part of the screen, so a split screen keeps the markers of each player inside the view of that player. Every anchored GUI draws cut to the view of its camera, so a label whose point lies near the edge of the view ends at that edge, as the picture of the world does, and never covers the screen around the view.

## Behind walls

A label should not show through a wall. The option `occlusion` tells what the GUI does while the surfaces of the view cover its point:

| Occlusion | What the GUI does |
| --- | --- |
| `'none'` | It always shows. The default. |
| `'hide'` | It hides once more than half of the small patch of the screen around its point is covered. |
| `'fade'` | It fades by the share of the patch that the view still sees. |

The 3D renderer measures the occlusion on the GPU from the depth of the view, as the [rendering guide](rendering.md#occlusion-of-anchors) explains. The answer comes back a frame or more later, so the opacity eases toward it over `fadeTime` seconds, which also hides that wait. The option `occlusionRadius` is the radius in pixels of the patch, so a thin post in front of a label does not hide the whole label. The property `visibility` reads the share of the patch that the last measure saw, where a part of the patch outside the view or behind the camera counts as unseen, so an anchor out of sight reads `0`. Only an anchor whose `occlusion` is `'hide'` or `'fade'` is measured, and the property of another anchor keeps its last share.

Occlusion needs the feature `screenEffects` of `graphics3d.features` in `haylen.json`, as the [rendering guide](rendering.md#features-of-3d) explains, since the measure reads the thin [G-buffer](README.md#words-of-3d), the images that hold the depth and the normals of the view. An app without the key carries every feature.

```lua
local name = graphics3d.newAnchor(camera, hero, {offset = m.vec3(0, 1.8, 0), occlusion = 'fade', fadeTime = 0.2})
```

## Order and input

Anchored GUIs draw under the other GUIs of their layer, so the HUD and menus stay on top of the names. Among them, the farther ones draw first, so a nearer label covers a farther one. The pointer and taps reach the GUI that draws on top, and the focus moves through anchored GUIs as through any other GUI, so a label can hold a button that a gamepad reaches.

## What it costs

An anchor projects its point on the CPU once a frame and allocates nothing. The renderer measures occlusion only in a frame where an anchor, the camera or the world changed, with one small pass that draws one pixel for each anchor and one read back from the GPU, and a frame where nothing moved draws and reads nothing.

## From C++

The UI never depends on 3D. It offers the extension point `ui::GuiAnchor` (`haylen/ui/GuiAnchor.hpp`), whose method `locate` returns where the GUI goes in each frame, and `ui::Gui::setAnchor` gives a GUI its anchor. The 3D renderer implements it with `graphics3d::Anchor3D` (`haylen/3d/graphics/Anchor3D.hpp`), and `graphics3d::Renderer3D::addAnchor` lets the renderer measure the occlusion of an anchor while it lives. A plugin anchors GUIs to anything of its own, such as the bodies of a 2D world, by deriving from `ui::GuiAnchor`, and its Lua binding calls `lua::GuiAnchorConverter::record<T>` so `gui:anchorTo` takes its values, as the [UI guide](../ui/ui.md#from-c) explains.

<!-- example
extern std::shared_ptr<haylen::graphics3d::Anchor3D> anchor;
extern haylen::graphics3d::Camera3D camera;
struct Labels {
    void start(haylen::core::Engine& engine, const std::shared_ptr<haylen::ui::Gui>& tag);
};
-->
```cpp
#include "haylen/3d/graphics/Anchor3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/ui/Gui.hpp"

void Labels::start(haylen::core::Engine& engine, const std::shared_ptr<haylen::ui::Gui>& tag) {
    const haylen::graphics3d::Anchor3D::Options options{.offset = {0.0F, 1.8F, 0.0F}, .occlusion = haylen::graphics3d::Anchor3D::Occlusion::Fade};
    anchor = std::make_shared<haylen::graphics3d::Anchor3D>(camera, haylen::math::Vec3{0.0F, 0.0F, 0.0F}, options);
    engine.getService<haylen::graphics3d::Renderer3D>().addAnchor(anchor);
    tag->setAnchor(anchor);
}
```
