# 🖥️ GUIs and captions in the world

This guide explains the GUIs that live inside a 3D world, such as the screen of a machine, a menu on a wall or the panels of an app of XR, and the captions that show what is heard there. It covers the size and the shape of a panel, how its text stays sharp, how the mouse, fingers, controllers and hands press it, how the keys and screen readers reach it, how a headset shows it, how a node carries one and what it costs.

## Which one to use

| Need | Use |
| --- | --- |
| A thing of the world itself that hears clicks and drags | The component [`pointer3d`](pointer.md) |
| Buttons, lists or fields on something of the world | A panel, `world:addGuiPanel` |
| A name, a bar or a button that follows a thing and always faces the person | An [anchor](anchors.md) with a GUI of the screen |
| Words or a picture of the world without a GUI | A [text or a sprite](billboards.md) |
| What a character says, for people who do not hear it | [Captions](#captions) |
| A GUI on a mesh of the app, such as the screen inside a model | A [surface](../ui/ui.md#guis-on-surfaces) whose target a material shows |

## A panel

A panel, `GuiPanel3D`, is a sheet of the world with a size in meters that shows GUIs of `haylen.ui`. The function `world:addGuiPanel` adds one to a [render world](render-worlds.md), and `ui.mount` mounts a GUI on its `surface`. Every component, theme, style and event works there as on the screen.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local world = graphics3d.renderWorld(scene.world(self))
local terminal = world:addGuiPanel({size = m.vec2(1.6, 0.9), transform = m.compose({0, 1.5, -3}), owner = self})
ui.mount(ui.card{gap = 12,
    ui.label{text = 'Harbor gate', font = 'heading'},
    ui.toggle{id = 'gate', text = 'Open', onChange = function(event) self:setGate(event.checked) end},
}, {surface = terminal.surface})
```

The option `unitsPerMeter`, 400 by default, says how many units of the UI fit in one meter. The panel above therefore lays its GUI out in 640 by 360 units. More units make everything on the panel smaller. A button of 44 units is 11 centimeters tall, which is easy to hit with a ray from two meters away.

A `curveRadius` bends the panel. A value above 0 bends it around the person, as a wide screen on a desk does, and one below 0 bends it away, as the label of a bottle does. The width of the panel runs along the arc, so the GUI never stretches.

The image starts transparent, so only what the GUI draws shows. The option `clearColor` gives it a background and `color` multiplies all of it, such as to fade it out. The panel shows both of its sides and keeps the colors of the theme whatever the light and the tone mapping of the view, unless `lit` or `toneMapped` ask for them. A panel with `toneMapped` also lies in the [fog](fog.md) of the view, unless its `fog` is `false`.

## Sharp text

The GUIs of a panel draw into an image, and the panel picks the size of that image from the pixels that it covers in the views of the frame. A panel that fills the screen gets a large image, and one at the end of a street gets a small one. So its text is as sharp as the screen can show it, and a far panel costs little. The image keeps [mipmaps](../graphics/rendering.md#render-targets), which keep the text clean when the panel is seen from the side.

The size changes in steps, so a panel that moves slowly does not make a new image in every frame. The longest side stays within `maxSide`, 2048 pixels by default. A `resolution` above 0 fixes the pixels of each unit of the UI, such as 1 for a screen that looks coarse on purpose.

A panel that no view shows, because it is behind the camera, off or on a layer that no camera sees, stops drawing. Its GUIs keep their state, and it shows them again as soon as a view sees it.

## Pointing at a panel

The mouse, fingers and pens reach a panel through the camera that draws it, without any code. The rule is the one of the GUIs of the screen:

1. The GUIs of the screen take the pointer first. Panels lie right under them, also inside a [play area](../lua-api/ui.md#uiplayareaproperties), where the game shows.
2. Then the view on top at that place casts a ray, and the first pickable thing that the ray meets takes it. A pickable wall in front of a panel hides it from the pointer, so make the meshes that should block it `pickable`.
3. A panel takes a press only where it shows an item, such as a button, a list or a card. The rest of the panel lets it through to the app.
4. A press stays with the panel until it is released, also when the pointer slides off it, so a slider follows a hand that moves past its edge.

Only the front of a panel takes pointers. With `interactive = false` it takes none, and rays pass through it.

Any other aim points through `world:point(ray, kind)`, which returns whether a panel took it. A game that locks the mouse uses it with the ray through the middle of the view:

```lua
local input = require('haylen.input')

function Scene:update(dt)
    local ray = camera:ray(960, 540)
    local kind = input.mousePressed('left') and 'down' or input.mouseReleased('left') and 'up' or 'move'
    local taken = world:point(ray, kind)
    if kind == 'down' and not taken then
        self:shoot(ray)
    end
end
```

## Keys and screen readers

A press on a panel moves the keyboard, the gamepad and the remote to it, so the person types into its fields and moves its focus. A press anywhere else gives them back to the screen. The option `focusOnPress = false` turns this off, and `panel.surface.focused = true` moves the keys at any moment, such as when a character sits down at a terminal. The press of Back while a panel holds the keys reaches the `onCancel` of its GUI, which sets `panel.surface.focused` to `false` to leave the panel.

Screen readers find the items of a panel where the view on the screen shows them, with their labels, values and actions, as [accessibility](../lua-api/accessibility.md#screen-readers) describes. The option `decorative = true` leaves out a panel that only decorates, such as an advertisement.

## Panels in a headset

A session of XR draws the panels of its world like everything else. The [rays of the controllers and hands](../xr/input.md#controllers-and-rays) press them: the trigger or a pinch is the press, and dragging scrolls. The events of `controllers:on` tell with `taken` that a panel took a press, so the app does not also grab what lies behind it.

Text that people read for long, such as a menu, looks sharpest as a [composition layer](../xr/rendering.md#composition-layers), which the runtime samples straight for the lenses. The method `panel:updateLayer(session, camera)` shows the panel as one, a quad or a section of a cylinder for a curved one. The app calls it in each frame, and it returns whether the panel shows as a layer. A layer lies over the world and hides nothing by its depth. Where the runtime composes no layers, the panel stays in the world.

```lua
function Scene:update(dt)
    self.controllers:update(self.session, self.camera)
    self.menuPanel:updateLayer(self.session, self.camera)
end
```

The button that takes the person into the headset is the component [`ui.xrButton`](../lua-api/ui.md#uixrbuttonproperties), as [entering XR](../xr/xr.md#entering-and-leaving) explains.

## Captions

Captions show what is heard as text, with the name of who speaks. The function `world:addCaptions` adds a set of them to a world, and `captions:show` shows one line.

```lua
local captions = world:addCaptions({owner = self})
captions:show('The last boat leaves at nine.', {speaker = 'Harbor master'})

local cook = world:addCaptions({placement = 'world', point = m.vec3(2, 2.1, -4), owner = self})
cook:show('Fresh bread!')
```

The placement `'head'`, the default, keeps them before the eyes of the person, a little under the middle. On a screen they hold still in the picture. In a headset, text that is glued to the head is tiring, so they wait while the head turns up to `slack` and then glide back within about `followTime` seconds. While the system asks for reduced motion they follow at once, without gliding. The placement `'world'` stands them on the `point`, such as above the head of a character, facing the person.

Both keep the same size to the eye at any distance, so they stay readable. In an orthographic view they take the share of the view that they take in a perspective with the `fieldOfView` of the camera. They draw over the world unless `depthTest` is on. Each line shows for as long as it takes to read, for the seconds of `duration`, or until `captions:remove` takes it away when `duration` is 0. At most three lines show at once, the newest at the bottom. They use the fonts and colors of the theme, follow the text scale and the contrast that the person chose, and screen readers read them.

## On nodes

The `guiPanel3d` component of a [3D node](nodes.md#components) shows a panel at the world transform of its node. Its properties are the options of a panel, so scenes save them and the inspector shows them. The function [`graphics3d.guiPanel`](../lua-api/graphics3d.md#graphics3dguipanelcomponent) returns the panel of a component.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local machine = nodes3d.tree(scene.world(self)):add({name = 'machine', position = m.vec3(0, 1.4, -2)})
local component = machine:addComponent('guiPanel3d', {size = m.vec2(0.6, 0.4), curveRadius = 1.2})
ui.mount(ui.button{text = 'Brew'}, {surface = graphics3d.guiPanel(component).surface})
```

A plugin of any language does the same through the [plugin contract](../reference/contract.md): `addComponent` of `haylen.nodes.Trees` adds the panel to a node, `getSurface` of `haylen.graphics3d.GuiPanels3D` returns its surface, and `mount` of `haylen.ui.Guis` mounts a GUI on it. The functions `findPoint` and `getWorldPoint` go from the world to the surface and back, for a pointer that the plugin aims itself.

```cpp
trees.addComponent(tree, machine, "guiPanel3d", options);
const HaylenHandle surface = panels.getSurface(tree, machine, owner);
const HaylenHandle gui = guis.mount(brew, {.surface = surface, .owner = owner});
```

## What they cost

A panel that shows draws its GUIs in every frame, as the GUIs of the screen do, and then one mesh in the world. An app whose [`redraw`](../reference/haylen-json.md) is `onChange` draws them only when something changed. Many small panels with a few items each cost more than one larger panel, since each one draws into an image of its own. A crowd of names or health bars is cheaper as [billboards](billboards.md).

## From C++

The plugin `Graphics3DPlugin` makes a `GuiPanel3D` and a `Captions3D` from their options, and `RenderWorld3D::addPart` adds them to a world. Both are [parts of a render world](render-worlds.md#things-with-instances-of-their-own). The class `GuiPanel3D` hands its `ui::Surface` with `getSurface`, and `RenderWorld3D::point` casts a pointer into the world.

<!-- example
void example(haylen::core::Engine& engine, haylen::graphics3d::RenderWorld3D& world, haylen::core::Lifetime owner)
-->
```cpp
#include "haylen/3d/graphics/Captions3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/ui/Ui.hpp"

const auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const auto panel = graphics.createGuiPanel({.size = {1.6F, 0.9F}, .curveRadius = 2.0F}, owner);
world.addPart(panel);

auto& ui = engine.getService<haylen::ui::Ui>();
ui.mount(ui.createGui({{"kind", "button"}, {"id", "open"}, {"text", "Open"}}), {.surface = panel->getSurface().get(), .owner = owner});

const auto captions = graphics.createCaptions({}, owner);
world.addPart(captions);
captions->show({.text = "The gate opens.", .speaker = "Guard"});
```
