# 🗺️ Native views

This guide explains how a GUI shows a view of a plugin, such as a map or a web page, inside its layout: the `nativeView` node, the placeholder, a view at a rectangle of the screen, how the view follows its node, which parts of the view the GUI keeps for the pointer, how the focus moves through it, how long a view lives and what a platform provides.

## The node

A native view is a view that the system draws, not the engine. A map of the system, a web page or the preview of a camera are native views. The `nativeView` node gives such a view a place in a GUI. The node names the plugin that brings the view in `plugin` and the view among the views of that plugin in `view`. The platform makes the view and places it where the node lies.

```lua
local ui = require('haylen.ui')

local page = ui.mount(ui.column{
    gap = 12,
    ui.label{text = 'Pick a place'},
    ui.nativeView{id = 'map', plugin = 'maps', view = 'map', params = {latitude = -23.55, longitude = -46.63, zoom = 12}, width = 360, height = 320,
        onReady = function() print('The map shows.') end,
        onFail = function(event) print(event.message) end,
        onNativeEvent = function(event)
            if event.kind == 'moved' then
                print(event.data.zoom)
            end
        end,
        ui.label{text = 'Loading the map'},
    },
})
```

The node lays out like any other node, with its width, its height, its margin and the layout of its parent. With `fit = 'content'`, the node takes the size that the content of the view prefers once the view measured it, and the size of its placeholder until then.

## The placeholder

The one child of the node is its placeholder. It shows while the view is not ready, where the view failed and on a platform that shows no native views. The node reports `fail` with a `code` that the app compares and a `message` that says why, such as the code `notFound` of a plugin that added no view of that name. A failed view stays failed until the properties of the node name another view, so the app never piles up attempts.

## Parameters and calls

The table `params` reaches the view as JSON when the view starts and again every time the app changes it. A view whose plugin takes no parameters once it is made fails at such a change, and the node reports `fail` with the sentence `The view takes no parameters once it is made.` on every platform. The method `node:callAsync(method, params, options)` of the handle of the node calls a method of the plugin through the bridge. The call is `<plugin>.<method>`, and the bridge adds the number of the view in `view`, so the native part of the plugin knows which view the call is for. The view starts as the node first draws, so call it after the node reports `ready`. A call before that, or to a view that failed, raises an error.

```lua
local map = page:node('map')
page:set('map', {params = {latitude = -22.90, longitude = -43.17, zoom = 14}})
local answer = map:callAsync('showRoute', {to = 'Airport'}):await()
print(answer.minutes)
```

The view reports events of its own, which reach the node as `nativeEvent` with the `kind` that the plugin gives the event and the value that it carries in `data`, such as a table.

## A view at a rectangle

A view that no layout of the app holds, such as the web page that a plugin opens over the app or a banner at the bottom of the screen, is a GUI of its own with the `nativeView` node alone. The node lies at its rectangle through `position = 'absolute'` with its `inset`, `width` and `height`, in units of the UI over the whole screen with the placement `screen`, and the layer of the GUI decides what lies over the view: the GUIs of higher layers cover it, and the GUIs of lower layers lie under it. The root of the GUI takes no pointer, so a press outside the view reaches what lies under it, and the plugin of the view mounts such a GUI from its Lua API as any app does.

```lua
local ui = require('haylen.ui')

local page = ui.mount(ui.stack{
    ui.nativeView{id = 'page', plugin = 'web', view = 'page', params = {address = 'https://example.com'},
        position = 'absolute', inset = {left = 24, top = 80}, width = 640, height = 400},
}, {placement = 'screen', layer = 10})

page:set('page', {inset = {left = 24, top = 120}})
page:close()
```

C++ mounts the same GUI through the UI of the engine.

```cpp
haylen::ui::Ui& ui = engine.getService<haylen::ui::Ui>();
const haylen::core::Json view = {{"kind", "nativeView"}, {"id", "page"}, {"plugin", "web"}, {"view", "page"}, {"params", {{"address", "https://example.com"}}}, {"position", "absolute"}, {"inset", {{"left", 24}, {"top", 80}}}, {"width", 640}, {"height", 400}};
const std::shared_ptr<haylen::ui::Gui> page = ui.createGui({{"kind", "stack"}, {"children", haylen::core::Json::array({view})}}, haylen::ui::Placement::Screen);
ui.mount(page, {.layer = 10});
```

## How the view follows its node

The view lies in the window, over the content of the GUI that draws before its node and under the content that draws after it. Once every GUI drew a frame, the engine sends each view where it lies in that frame, in framebuffer pixels of the window:

- The rectangle of the node before its transform.
- The transform of the node, as a scale and a translation about the origin of the window.
- The clip of the areas that scroll and clip around the node.
- The radii of the rounded corners of the node, which the `radius` of its style sets.
- The opacity of the node.
- Whether the view shows. A view hides when its node scrolls out of its clip, when its opacity reaches zero and when its node or its GUI stops drawing.
- The layer of the view, its place among the views of the window in the order their nodes draw, from 0 at the bottom.

So the view moves with the scroll, the layout and the transitions of its GUI in the same frame. A frame that moves, shows or hides a view asks the GPU device to present with the window, through `presentWithWindow` of the [render hardware interface](../graphics/rhi.md#presents-with-the-window), so where the platform shows the frame of the GPU and the changes of its views together, the view never lies a frame apart from the GUI around it, and the frames that leave every view in its place present as always.

## Transitions of scenes

A transition between scenes draws the scenes into two images and works on those images, as the [2D graphics guide](../2d/graphics.md#scene-transitions) describes. A native view lies over them in the window, so the engine gives each view of the `layered` mode the place that the effect gives the image of its scene. The view then moves, scales, clips and fades with its scene, both as the scene comes and as it leaves, and the content of the GUI over the view goes with it.

| Effect | What a view does |
| --- | --- |
| `fade`, `crossFade` | It fades with its scene. |
| `push` | It moves with its scene. |
| `moveIn`, `slideIn` | It moves with its scene. In the scene underneath it shows only beside the scene that comes over it, and it stays hidden there for a diagonal direction. |
| `wipe` | It shows through the part of its scene that shows, and it stays hidden for a diagonal direction. |
| `jumpZoom` | It moves and scales with its scene. |
| `shrinkGrow` | In the scene that comes it scales with the scene. In the scene that leaves it stays hidden, since the other one draws over it. |
| `inOut`, `outIn` | In the scene that shows through the rectangle it shows there too. In the other one it stays hidden. |
| Every other effect, which turns a scene, spins it, breaks it into pieces or shows it through another shape | It stays hidden. |

A view that stays hidden comes back with the first frame in which its scene stands alone on the screen. The picture of a view of the `texture` or the `stream` mode draws into the image of its scene, so it takes part in every effect.

An effect of your own hides the views too until it tells how its images show. In Lua the method [`place`](../lua-api/scene.md#custom-effects) of the effect does it, in C++ `core::TransitionEffect::getPlacement`, and in a plugin the function `getPlacement` of `haylen.scenes.Transition`.

The transitions of the [navigation](navigation.md) between screens, sheets and dialogs are motions of nodes, so a view follows them as it follows its node.

## Content over a view

A layered view is a view of the system, which the GPU of the app cannot draw over. So the platform says how it stacks its views with the content of the GUIs, and the engine follows it:

| Stacking | What shows over a view |
| --- | --- |
| `overlays` | The platform lays a transparent overlay right over each view that content covers. The engine draws into it everything that lies over the view, the nodes that draw after its node, the menus, sheets and windows whichever node opened them, the edit menu and the handles of a text field, the tooltips, the messages, what the pointer drags and the layers of the UI, clipped to the part of the view that shows, so a menu, a badge or a sheet over a map looks the same as over any other node. |
| `above` | Nothing. The views lie over every GUI and keep every pointer over them, and in development the log names the first node that draws over a view. |
| `cutouts` | Everything drawn after the node. The views lie under the canvas of the window, and the node of each view erases its shape, with its rounded corners, from what the GUIs drew under it, so the view shows through that hole and the content drawn after the node draws over it as over any other node. What the GUIs drew under a view never shows through the transparent pixels of the view. |

The overlays stack in the order of the views, so a view lies over everything under it, its overlay over the view, and the next view over that overlay. The engine opens an overlay only for a view that content covers in a frame, keeps it while the views use it and hides it in the frames that nothing covers the view, so a screen whose views nothing covers draws no overlay at all. A layer of a plugin over the GUIs counts as content over every view where it paints, so its paint shows in the overlays and takes the pointer there. A view of the `texture` or the `stream` mode needs no overlay, since the GUI draws it as a picture among its other content. With the `cutouts` stacking, a frame that shows a view writes the alpha of the canvas of the window, as a transparent window does, so the hole lets the view through, while a window that is not transparent still starts every frame opaque.

## The pointer over a view

The property `interaction` says who takes the pointer over the view:

| Value | Who takes the pointer |
| --- | --- |
| `cooperative` | The view takes taps and clicks, and a drag that starts on it along an axis that an area of the GUI around it moves, such as a list that scrolls or a sheet, goes to the GUI once it passes the slop. Every frame tells the platform those axes. This is the default. |
| `nativeFirst` | The view takes every pointer that lands on it. |
| `none` | The view takes no pointer, so the GUI under it does. |

Content of the GUI that lies over the view and takes the pointer, such as a menu, a message or a button over a map, covers a part of the view. A tooltip and what the pointer drags take no pointer, so the view keeps its clicks under them. The engine sends those parts with every frame as the touch regions of the view, and the platform hands a pointer that lands there to the GUI. A view with `exclusive = true` keeps every pointer, so nothing covers it. In development, the log names the first node that draws over an exclusive view, since that node takes no pointer there.

## The focus

A node with `focusable = true` whose view shows is a control of the focus of its GUI, in the place of the node among the other controls. When Tab, a direction, a gamepad, a remote or a script moves the focus onto the node, the view takes the focus of the keyboard at its first control, and when Shift and Tab move it there, at its last control. Tab inside the view moves among the controls of the view, and the Tab that leaves the last control of the view goes on to the control after the node, while the Shift and Tab that leave its first control go back to the control before it. When the focus of the GUI moves off the node, such as with a gamepad, the view gives the keyboard back to the GUI. A press outside the view hides the focus, as it hides the ring of every control, and Android then also takes the keyboard from the view. The next direction shows the focus where it was, so the view takes the keyboard again. A view that takes the focus by itself, such as with a click on one of its fields, gives the focus of its GUI to its node.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    gap = 12,
    ui.textField{id = 'name', placeholder = 'Name', autofocus = true},
    ui.nativeView{id = 'terms', plugin = 'browser', view = 'page', params = {address = 'terms.html'}, focusable = true, width = 360, height = 240,
        ui.label{text = 'Loading the terms'},
    },
    ui.button{id = 'accept', text = 'Accept'},
})
```

Tab moves from the field into the page of the terms, through its links, and on to the button. A node that is not `focusable` stays out of the order of the focus, and the Tab that leaves a view that took the focus by itself moves on as the Tab key does in its GUI.

## How long a view lives

A view lives as long as its node. A node that its GUI builds again in the same place, with the same id or the same kind and place, keeps the view of the node it replaces, so a GUI that builds a part of its tree again never makes its views again. The view ends when its node leaves the GUI, when its GUI unmounts, when the owner of the GUI ends and when the properties of the node name another view.

## Modes

The property `mode` says how the platform shows the view:

| Mode | What the platform does |
| --- | --- |
| `layered` | The view lies in the window between the content under it and the content over it. |
| `texture` | The platform renders the view into the frames of a video stream that the GUI draws. |
| `stream` | The plugin pushes the frames of the view into a video stream that the GUI draws. |

A platform that cannot show a view in its mode fails it with the reason, and the node shows its placeholder.

## Pictures of views

A view of the `texture` or the `stream` mode is a picture that the node draws itself, like an image. The picture fills the node inside the rounded corners of the `radius` of its style, and every style and effect of the node applies to it, such as a shadow, a filter, an opacity or a transform. Children that the style places over the node draw over the picture.

```lua
local camera = ui.mount(ui.column{
    padding = 16,
    ui.nativeView{id = 'preview', plugin = 'scanner', view = 'preview', mode = 'stream', focusable = true, width = 320, height = 240,
        style = {radius = 16, shadows = {{y = 4, blur = 12, color = 'shadow'}}, filter = {{grayscale = 0.5}}},
        ui.label{text = 'Starting the camera'},
    },
})
```

When the view is ready, the platform names the video stream of the plugin that holds its frames, and the engine uploads the newest frame at the start of every frame. A plugin that names a stream that it has not opened fails the view.

Since the platform shows such a view only as a picture, the node hands the view the input that it takes. Pointers reach the view in framebuffer pixels from its top left before the transform of the node, and `interaction` decides which pointers the node takes: a tap that a drag of an area around it takes away with `cooperative`, every pointer at once with `nativeFirst`, and none with `none`. While a `focusable` node holds the focus, the view takes the keys, the text they type and the directions, except tab and escape, which move the focus out of the node and go back.

## Views on surfaces

A GUI on a [surface of the UI](ui.md#guis-on-surfaces) shows native views too. A surface of an output shows its views in the window of the output, where its render target fills the window: the frames of a view lie in the pixels of that target, the content of the GUI over a view goes into an overlay of that window with the `overlays` stacking, and the view moves, clips and fades with its node as it does in the window of the app. A surface of a render target lies in no window, so it shows a view only as the picture of the `texture` or the `stream` mode, which the node draws into the target with every style and effect of the node, and the pointers that the app hands the surface reach the view in the pixels of the target. A view of the `layered` mode on a surface of a render target fails with the reason, and the node shows its placeholder. Every view of the app takes a number of its own, whatever surface shows it, so the calls of the bridge name one view.

```lua
local ui = require('haylen.ui')

local surface = ui.newSurface({width = 640, height = 360, pixelDensity = 2})
ui.mount(ui.column{
    ui.nativeView{plugin = 'scanner', view = 'preview', mode = 'stream', width = 320, height = 180, ui.label{text = 'Starting the camera'}},
}, {surface = surface})
```

The platform shows a view of the `layered` mode on an output where it can place views in the window of the output:

| Platform | Views of the `layered` mode on an output |
| --- | --- |
| macOS | Shown in the window of the output, with the overlay of each view in that window, and VoiceOver reads each view inside the element of its node in the window of the output. |
| iOS and iPadOS | Shown in the window of the scene of the external display, and a view there takes no input, since UIKit gives that scene no input. |
| Android | Shown in the presentation of the output on its display, with the overlay of each view with Vulkan, and TalkBack reads each view inside the element of its node there. A view takes touches where the display of the output takes them. |
| Windows | Shown as a child window of the window of the output, with the overlay of each view with Direct3D, and UI Automation reads each view inside the element of its node there. |
| Linux | Shown as a child window of the window of the output on X11, and the screen readers of AT-SPI read each view inside the element of its node there. A Wayland session shows no view of the `layered` mode, in the window of the app or of an output. |
| The web | Shown in the window of the output with WebGPU, with the overlay of each view in that window, and screen readers read each view inside the element of its node there. |

A platform with the `cutouts` stacking, such as a page that draws with WebGL2, shows no view of the `layered` mode on an output, since the engine erases nothing from the canvas of an output. A view on an output that closes fails with the reason, since its window went, and the node shows its placeholder.

## Screen readers

A view that the platform shows itself is an element of the [screen reader tree](../lua-api/accessibility.md#screen-readers) in the place of its node, between the elements of the nodes around it, and a screen reader reaches the elements of the view inside it, so a person moves from the controls of the GUI into the view and on in the order that they see. The element is a group that names the number of its view in `nativeView`, which [`accessibility.elements`](../lua-api/accessibility.md#accessibilityelements) shows. A picture of a view is no element, since its pixels hold no elements that a reader reaches, and the node of a view that does not show describes its placeholder.

```lua
local accessibility = require('haylen.accessibility')

for _, element in ipairs(accessibility.elements()) do
    if element.nativeView then
        print('The view ' .. element.nativeView .. ' sits under the element ' .. element.parent .. '.')
    end
end
```

## What a platform provides

The platform shows native views through the service `haylen.platform.NativeViews` of the plugin contract. Its `create` makes the view that a plugin added under its name, every frame reaches the view through `update`, and the input of a picture reaches it through `pointer`, `key` and `text`. Its `focus` gives a view the focus of the keyboard at its first or its last control, its `blur` takes it back, and a view tells that the focus left its controls forward or backward with the events `focusNext` and `focusPrevious`. The element of a view in the tree of the service `haylen.platform.Accessibility` names the view in its field `nativeView`, so the screen reader of the platform reaches the view inside that element. Its `getStacking` tells how it stacks its views, and with the `overlays` stacking its `openOverlay` opens an overlay of the interface `haylen.platform.NativeOverlay`, which `update` places over the view of its layer and whose `getSurface` names the surface that the GPU device of the app draws it into, as [`docs/platform/ports.md`](../platform/ports.md) lists. A platform without the service shows the placeholder of every node, and every node reports `fail` with the sentence that the service is absent.

| Platform | Native views |
| --- | --- |
| macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS | Provided, with the views that the Apple parts of plugins add through `context.views`, as [Apple platforms](#apple-platforms) describes. |
| Android | Provided, with the views that the Android parts of plugins add through `context.views()`, as [Android](#android) describes. |
| Web | Provided, with the views that the web modules of plugins add through `context.views.add`, as [the web](#the-web) describes. |
| Windows and Linux | Provided, with the views that the engine parts of plugins make through `haylen.platform.NativeViewMakers`, as [Windows and Linux](#windows-and-linux) describes, with the `layered` mode on X11 and not on Wayland. |
| Headless | Not provided. The tests of the engine provide views that record their frames. |

## Apple platforms

On Apple platforms a view is a `UIView` or an `NSView` that the Apple part of its plugin makes, as [Apple native views](../platform/plugins.md#apple-native-views) describes. The runtime holds the views in a layer over the view of the app, clips each one to the clip of its node, rounds its corners with a mask and gives it the transform and the opacity of its node, and places every view and overlay of a frame in one transaction of Core Animation without its animations, which the drawables of a frame that moves a view join, so the views move in the frame that draws the GUI around them. Every Apple platform draws the app with Metal, so the stacking is `overlays`, and the overlay of each view is a view backed by a Metal layer of its own right over it, which takes no pointer.

| Platform | The pointer over a view |
| --- | --- |
| iOS, iPadOS, Mac Catalyst and visionOS | With `cooperative`, a touch that lands on the view reaches the GUI too, and a drag that passes the slop along an axis that an area of the GUI moves goes to the GUI and cancels the touches of the view, while the gestures of the view wait until the drag is decided. A touch that lands on content of the GUI over the view goes to the GUI. |
| macOS | AppKit hands every event of a press of the mouse to the view under it and cancels none of them, so the view keeps every click and drag that lands on it with `cooperative` as with `nativeFirst`. A click that lands on content of the GUI over the view goes to the GUI. |
| tvOS | The remote moves the focus of the system, so the view takes the presses while its controls hold the focus. |

On iOS, iPadOS, Mac Catalyst, tvOS and visionOS the focus of the system moves into a `focusable` view, and the focus that leaves its controls tells which way it left, so the focus of the GUI goes on from the node. Once the focus leaves the view or the view goes away, the keys of a hardware keyboard reach the app again. On macOS a view that is not focused by itself stands in the key view loop between two empty views, so the Tab that leaves its last control or the Shift and Tab that leave its first control give the keyboard back to the view of the app and move the focus of the GUI on. The view of a node joins the elements of the screen reader right after the element of its node on iOS, iPadOS, tvOS, visionOS and Mac Catalyst, and inside it as its last child on macOS.

A view of the `texture` mode fails, since UIKit and AppKit draw the views of the system only into the window, so a picture of a view on Apple platforms is a view of the `stream` mode, whose frames the plugin draws. Apple platforms have these limits too:

| Limit | Why |
| --- | --- |
| Apple TV has no web view. | The SDK of tvOS holds no `WKWebView`. |

## Android

On Android a view is a `View` that the Android part of its plugin makes, as [Android native views](../platform/plugins.md#android-native-views) describes. The runtime holds the views in a layer over the `SurfaceView` of the app, clips each one to the clip of its node, rounds its corners with the outline of the view and gives it the rotation, the scales and the opacity of its node, and places every view of a frame in one pass of the main thread once the engine finished the frame. The stacking follows the graphics API that draws the app:

| Graphics API | Stacking | Why |
| --- | --- | --- |
| Vulkan | `overlays` | A Vulkan device draws into any window of the activity, so the overlay of each view is a transparent `TextureView` of its own right over the view, which takes no pointer. |
| OpenGL ES | `above` | The EGL context of the app keeps no alpha in its surfaces, so no overlay could let the view show through, and the views lie over every GUI. |

From Android 14 on, a frame of Vulkan or OpenGL ES that moves, shows or hides a view reaches the screen with the views it moved. The device draws that frame into a hardware buffer, which a child `SurfaceControl` of the `SurfaceView` shows through a `SurfaceControl.Transaction` that the main thread applies with the draw that moves the views, through `applyTransactionOnDraw` of the root of the window. The next frame that moves no view goes through the swapchain of Vulkan or the window surface of EGL again and hides the child in the frame that it shows, through `applyTransactionToFrame` of the `SurfaceView`. So the frames that leave every view in its place cost what they always did, as [Presents with the window](../graphics/rhi.md#presents-with-the-window) describes.

With `cooperative`, a touch that lands on the view reaches the GUI too, and a drag that passes the slop along an axis that an area of the GUI moves goes to the GUI and cancels the touch of the view, while a drag along the other axis, or a view that asks its parent not to intercept the touch, such as a map or a pager, keeps it. A touch that lands on content of the GUI over the view goes to the GUI. The focus of the system moves into a `focusable` view, and the D-pad or the Tab that leaves its controls down or right tells `focusNext` and up or left tells `focusPrevious`, so the focus of the GUI goes on from the node. The view of a node joins the elements of the screen reader inside the element of its node.

A view of the `texture` mode draws itself into a bitmap every time it changes, which the runtime pushes into a video stream that the node draws, and the node hands it the pointers, the keys and the text that it takes as the events of the system. Android has these limits too:

| Limit | Why |
| --- | --- |
| Below Android 14, and on a GPU whose driver draws into no hardware buffer, a view may lie a frame apart from the GUI around it while its node moves. | The swapchain of Vulkan and the window surface of EGL present their frames apart from the pass of the main thread that moves the views. Only Android 14 hands an app the transaction of a `SurfaceControl` that Java made, which joins a buffer of the app to that pass, and only a driver with the extensions that [Presents with the window](../graphics/rhi.md#presents-with-the-window) lists draws into such a buffer. |
| A shear in the transform of a node does not reach its view. | A view of Android takes a rotation and a scale on each axis, and no shear. |
| Below Android 13 a view takes the smallest radius of its corners on every corner. | The outline of a view takes a path of its own only from Android 13. |
| A view of the `texture` mode that holds a `SurfaceView` or a `TextureView` fails. | Those views draw outside the drawing of the view, so a bitmap never holds their pixels. |
| A view fails when its activity goes away. | Every view belongs to the window of the activity that showed it. |
| A view whose code throws fails with the message of the exception, and the log keeps its stack. | A plugin never takes the app down. |

## Windows and Linux

On Windows and Linux a view comes from the engine part of its plugin, whose maker the desktop part adds, as [desktop native views](../platform/plugins.md#desktop-native-views) describes. The stacking follows the graphics API that draws the app:

| Graphics API | Stacking | Why |
| --- | --- | --- |
| Direct3D 12 and Direct3D 11 | `overlays` | The overlay of each view is a child window of its own right over the child window of the view, with the same region, which shows a visual of DirectComposition that the device draws the content of the GUIs over the view into and lets every pointer through. |
| Vulkan and OpenGL on Windows, and every API on Linux | `above` | Vulkan and OpenGL draw into no visual of DirectComposition, and the X server paints a child window into its parent with its pixels as they are, never blended over the windows under it, so nothing that the GUIs draw lies over a view. A view that needs content of the GUI over it uses the `stream` mode, whose picture the GUI draws among its other content. |

On Windows a view of the `layered` mode is a child window of the window of the app, which the plugin makes. The runtime places every child that moved once the engine finished the frame, in one batch: it gives the child the translation and the scale of the transform of its node in whole pixels, a region cut to the clip of the node with its rounded corners and without the regions where the GUI takes the pointer, and the opacity of its node as a layered window, and commits the overlays that changed with the same batch. A transparent window that Direct3D draws composes its pixels through DirectComposition without a redirection bitmap, which a child window that is not layered draws into, so every child of a view in such a window is a layered window, which keeps a bitmap of its own, and the views show over the desktop too. The children and their overlays stack in the order in which the GUIs drew their views, the first at the bottom, so a view that a GUI draws later lies over the views it drew before, with the overlay of each view between it and the next. Narrator reads the child window of a view inside the element of its node, as its last child.

On Linux with X11 a view of the `layered` mode is a child window of the X11 window of the app, which the plugin makes. The runtime places every child that moved once the engine finished the frame: it restacks the children in the order in which the GUIs drew their views, gives each child the translation and the scale of the transform of its node in whole pixels and a shape cut to the clip of the node with its rounded corners and without the regions where the GUI takes the pointer, and maps it while its node shows. A view whose interaction is `none` takes an empty input shape, so the presses over it reach the window of the app. The element of the node of a view is a socket of AT-SPI that embeds the accessible tree of the view, whose root the engine part names with `getAccessible`, so Orca reads the elements of the view inside the element of the node, in the place of the node among the elements of the GUI, and the root of the view leads back to that element as its parent. In a Wayland session a view of the `layered` mode fails, and the views of plugins show as pictures of the `stream` mode. Both have these limits:

| Limit | Why |
| --- | --- |
| A view of the `layered` mode fails in a Wayland session. | Wayland places a surface of another library inside the window of an app only as a subsurface that the toolkit of that library made, so no window of a plugin joins the window of the app. |
| A child window on X11 shows at its full opacity while its node fades, and hides once the node is invisible. | The X server paints a child window with its pixels as they are and fades no window inside another. |
| A view of the `texture` mode fails. | The desktops draw the windows of plugins only into the window. |
| With Vulkan and OpenGL nothing that the GUIs draw lies over a child window. | The child windows lie over the swapchain of the app, and only Direct3D draws into the overlays over them. |
| The edges of a child window take no antialiasing. | A region of a window holds whole pixels. |
| A child window takes no rotation or shear. | A window of Windows and of X11 is a rectangle in whole pixels. |
| A child window keeps every press that lands on it with `cooperative` as with `nativeFirst`, and with `none` the presses over it reach the window of the app. | Windows and the X server hand the mouse to the window under it. |

## The web

On the web a view is an HTML element that the web module of its plugin makes, as [web native views](../platform/plugins.md#web-native-views) describes, and the page places it over the box of the canvas with the transform, the clip, the rounded corners and the opacity of its node. The page applies the places of a frame together once the engine finished the frame, so a view moves with the content of the GUI around it. The page stacks the views by the graphics API that draws the app:

| Graphics API | Stacking | Why |
| --- | --- | --- |
| WebGPU | `overlays` | A WebGPU device draws into any canvas of the page, so the overlay of each view is a canvas of its own right over the view. |
| WebGL2 | `cutouts` | A WebGL2 context draws only into the canvas of the window. Overlay canvases would need a copy of the drawing buffer into a canvas of every overlay in every frame, which reads the pixels back on the browsers that draw 2D canvases without the GPU, while a cutout costs one draw for each view. |

With WebGL2 the canvas lies over the views, so it lets the pointer through while a view shows, and an element under the views hands the pointer that lands outside every view to the canvas. An element that Tab reaches and that shows nothing lies before and after each view, so the Tab that leaves the controls of a view lands on one of them, which gives the focus back to the canvas and tells the engine which way it left, and the Tab that comes into the page from the browser enters the view. The element of the node of a view in the mirror of the UI for screen readers owns the element that wraps the view through `aria-owns`, so a screen reader reads the view in the place of its node, while the view keeps its place over the canvas. In the Worker mode the WebGPU device draws each overlay into a canvas of the worker, and the page shows the picture of each frame in the canvas over the view, which arrives with the places of the views of that frame.

A view of the `texture` mode fails, since a page cannot read the pixels of its elements, so a picture of a view on the web is a view of the `stream` mode, whose frames the plugin draws. A page has these limits too:

| Limit | Why |
| --- | --- |
| A frame keeps every drag that starts on it, even with `cooperative`. | The browser hands the pointer inside a frame to the document of the frame alone, so the page never sees the drag pass the slop. |
| With WebGL2, the content that the GUI draws under a view never shows through the transparent pixels of the view. | The node of the view erases what the GUI drew under it, so the view shows through the canvas. |
| A view takes the keys while one of its elements holds the focus. | The keys go to the element with the focus of the page. |
| A frame of another origin that Shift and Tab enter takes the focus at its document, so the next Tab reaches its first control. | The page cannot reach the controls inside the document of a frame of another origin. |

The reference of the node lives in [`lua-api/ui.md`](../lua-api/ui.md#native-views).
