# 🥽 Immersive spaces of visionOS

This guide explains the runtime `compositorServices`, which shows the immersive sessions of an app on visionOS in an immersive space of the system: how an app turns it on, how the space opens next to the window of the app, the frames and views that the compositor of the system gives, the pinches and touches of the person, the anchors that the device keeps, the ornaments that plugins show around the window and the objects that a plugin reaches through it. Sessions, states and frames are the subject of the [XR guide](xr.md), and the [`haylen.xr` reference](../lua-api/xr.md) lists every function.

## Turning it on

An app on visionOS starts in its window, like on every other platform. An immersive session takes the app out of the window into an immersive space, a scene of the system that surrounds the person: with full immersion for the mode `immersiveVr`, which hides the room, and mixed with the room for the mode `immersiveAr`. The Apple backend adds the immersive spaces to the app for the modes that `xr.modes` of `haylen.json` names, and an app that names them runs from visionOS 26, whose scenes host the immersive spaces of a UIKit app. Such an app sets `platforms.visionos.minimumSystemVersion` to `26.0` or newer, and its build stops with that sentence otherwise, since the tooling never raises the oldest system version of an app on its own.

```json
{
    "xr": {
        "modes": ["immersiveVr", "immersiveAr"]
    },
    "platforms": {
        "visionos": {"minimumSystemVersion": "26.0"}
    }
}
```

The platform hands the engine this runtime through the service `haylen.xr.SystemRuntime`, next to the runtimes of the engine, so an app asks for its sessions the way it does on every platform. The runtime grants a mode that the app holds a space for, and answers `unsupported` with the reason for a mode that `xr.modes` does not name. On a visionOS older than 26 the platform has no runtime of XR, so every immersive mode is `unsupported`.

```lua
local async = require('async')
local xr = require('haylen.xr')

function Scene:enterSpace()
    async.spawn(function()
        local session, message, failure = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
        if failure then
            self.status.text = message
            return
        end

        self.session = session
    end)
end
```

## Opening and closing the space

The session asks the system to open its space as it opens. The space opens next to the window of the app, which the system keeps on screen while it hides the windows of other apps, and the session reports `ready` once the space shows and its compositor layer reaches the engine. The state follows the layer: `focused` while it runs, `running` while the system pauses it, such as while the person opens the menu of the system, and `stopping` and then `ended` once the space closes, whether the app closed the session or the person closed the space. A space that the system does not open ends the session with the reason of the system.

When the person closes the window of the app while the space shows, the platform keeps playing the frames of the app for the space, so the app goes on while the person sees only the space. A session that ends brings the frames of the window back.

## Frames and views

The compositor paces the frames of the space itself. In each frame, the session waits for the moment that the compositor gives it to read the input, so the poses are as late as the frame allows, and takes the drawables of the frame: the one of the display of the device, with a view for each eye, and one for a capture of the space, such as a recording or a stream to another screen, while one runs, whose view the session lists after the eyes. The views draw into the color and depth textures of the drawables, in half floats with a depth of 32-bit floats, through the import of images of other owners, as the [render hardware interface](../graphics/rhi.md#images-of-other-owners) describes. World tracking of ARKit places the views where it predicts the head when the frame shows, and the frame of the engine presents the drawables once it committed what it drew.

The compositor turns each frame again to the pose of the head at the moment it shows, from the depth of the views, so the 3D renderer hands the session the near and far planes of the camera that draws the views. The views keep the foveation of the compositor wherever the device has it, so the GPU shades the pixels away from where the person looks at a lower rate, and `session.foveation` is 1 then and 0 without it, while setting another level raises its sentence. The compositor sizes and paces the views itself, so the session offers no frame rates or scale of the views.

The session has the spaces `viewer`, `local`, `localFloor` and `unbounded`. The space `localFloor` and the space `unbounded` lie on the floor under the person as the space opened, the space `local` where the head first was in the space, turned only about the vertical, and the space `viewer` on the head. The system shows no bounds of the room, so the space `stage` is `unsupported`. The name of a space is a feature that the session grants, and a session that requires another feature fails. The blend mode is `opaque` for `immersiveVr` and `alphaBlend` for `immersiveAr`, since the immersion of the space sets it.

## Pinches and touches

The person acts with the eyes and the hands: a look and a pinch, or a touch of a finger on something near. Each pinch or touch reaches the app as a source of input that lives while the person acts, with the profile `generic-hand-select`, the trigger pressed while it lasts and the ray that the eyes aimed along as it started. The aim of the source follows that ray, and its grip follows the pinch or the finger. The source stays one frame after the person lets go, with the trigger released, so the action map sees the release.

## Anchors

The anchors of the app are world anchors of ARKit, which the device keeps across runs of the app. An anchor that `session:addAnchor` places gets the identifier of its world anchor as its persistent id, and the anchors that the device kept from an earlier run reach the app as anchors of the session once world tracking finds them again.

## Ornaments

The window of the app stays the window it is on every platform, and the engine draws everything inside it. An ornament is a native view that visionOS shows next to a window, such as a toolbar under it, outside its area. A plugin shows one through the bridge: a method of the plugin, which Lua calls, appends an ornament of SwiftUI to the `ornaments` of the root view controller of the window that `context.window` gives, on the main thread, and another method removes it the same way. Each plugin appends and removes only its own ornaments, so the ornaments of several plugins show together.

```swift
import SwiftUI

@objc(ToolbarPlugin)
final class ToolbarPlugin: NSObject, HaylenPlugin {
    struct Show: Codable {
        let title: String
    }

    func start(with context: HaylenPluginContext) {
        context.addHandler("show") { (params: Show) async throws -> Bool in
            await MainActor.run {
                guard let controller = context.window?.rootViewController else {
                    return false
                }

                let ornament = UIHostingOrnament(sceneAnchor: .bottom, contentAlignment: .top) {
                    Text(params.title)
                        .padding()
                        .glassBackgroundEffect()
                }
                controller.ornaments.append(ornament)
                return true
            }
        }
    }
}
```

```lua
local bridge = require("haylen.bridge")

local toolbar = bridge.plugin("toolbar")
toolbar:callAsync("show", {title = "Level 3"}):await()
```

An ornament takes the input of the person itself, so its pinches and touches never reach the GUIs of the app. The Apple part of the plugin and the bridge are the subject of the [plugin guide](../platform/plugins.md).

## Objects for plugins

An extension of XR of a plugin reaches the objects of the compositor and of ARKit through `getNative` of the session, as the [extensions](plugins.md#extensions) of XR describe, by these names:

| Name | Object |
| --- | --- |
| `compositorServices.layerRenderer` | The `cp_layer_renderer_t` of the compositor layer of the space. |
| `compositorServices.drawable` | The `cp_drawable_t` of the display of the device in the frame that the engine draws, or 0 between frames. |
| `arKit.session` | The `ar_session_t` that runs world tracking. |
| `arKit.worldTracking` | The `ar_world_tracking_provider_t` of the session. |

```cpp
void SpaceExtension::start(haylen::xr::SessionClient session, haylen::xr::TrackingClient) {
    auto* renderer = reinterpret_cast<cp_layer_renderer_t>(session.getNative("compositorServices.layerRenderer"));
    configuration = cp_layer_renderer_get_configuration(renderer);
}
```

The system gives apps neither the body nor the face of the person, so `session.body` and `session.face` stay untracked. The compositor layer composes no layers of its own, so the 3D renderer draws the composition layers of the app into the views. A plugin that needs another provider of ARKit, such as hand tracking, which asks the person first, runs it in an ARKit session of its own and publishes what it tracks through the extensions of XR.
