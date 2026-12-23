# 🥽 OpenXR

This guide explains the runtime `openXr`, which shows the immersive sessions of an app in a headset on Windows, Linux and Android through the OpenXR runtime of the system: how an app turns it on, which graphics APIs draw a session, what a session of OpenXR offers, its layers, anchors and foveation, the controllers and hands it reads, how a headset of Android starts the app, as a panel or immersive, and the objects that a plugin reaches through it. The [XR guide](xr.md) explains sessions, states and frames, and the [`haylen.xr` reference](../lua-api/xr.md) lists every function.

## Turning it on

OpenXR is the standard of Khronos through which an app talks to the software of a headset, such as the software of a headset that a PC streams to, or the system of a headset that runs Android. The engine links the loader of OpenXR on Windows, Linux and Android, and the loader finds the runtime that the software of the headset made active. An app reaches it only when `xr.openXr` of its `haylen.json` is `true`, since the first call of the loader starts the runtime of the headset, which an app that never shows XR should not start.

```json
{
    "xr": {
        "modes": ["immersiveVr"],
        "optional": ["handTracking"],
        "referenceSpace": "localFloor",
        "openXr": true
    }
}
```

The runtime joins the other runtimes of the engine as the runtime of the platform, which the platform hands the engine through the service `haylen.xr.SystemRuntime`, so the app asks for a session as on every platform.

```lua
local async = require('async')
local xr = require('haylen.xr')

function Scene:enterHeadset()
    async.spawn(function()
        local session, message, failure = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
        if failure then
            self.status.text = message
            return
        end

        self.session = session
        print('The session runs on ' .. session.runtime .. '.')
    end)
end
```

The runtime grants the mode `immersiveVr` on every headset, and `immersiveAr` on a headset that shows the world through its views, such as one that shows its cameras or glasses that add their light to the world. It answers `unsupported` with the reason in every other case: an app without `xr.openXr`, a machine without an active OpenXR runtime, a runtime that draws with none of the graphics APIs of the app, a headset that was not connected when the app started, a device that started without what the runtime needs, which the log tells, and a second session while one is open.

## The GPU device

A runtime of OpenXR composes the images of the app on the GPU of the headset, so it names what the GPU device of the app needs before the device exists: the adapter, the oldest version of the graphics API and, on Vulkan, the instance and the device that the runtime makes with the extensions it composes with. The runtime therefore starts once, when the player starts the device of the app, and asks the runtime for the headset then. Connect the headset and start its software before you start the app, since a headset that connects later reaches the app only once it starts again.

| Platform | Graphics APIs | Binding |
| --- | --- | --- |
| Windows | Vulkan, Direct3D 12, Direct3D 11 and OpenGL | `XR_KHR_vulkan_enable2`, `XR_KHR_D3D12_enable`, `XR_KHR_D3D11_enable` and `XR_KHR_opengl_enable` through WGL. |
| Linux | Vulkan and OpenGL | `XR_KHR_vulkan_enable2`, and `XR_KHR_opengl_enable` through GLX on X11. A window on Wayland draws OpenGL through EGL, which OpenXR does not bind, so an app on Wayland draws its sessions through Vulkan. |
| Android | Vulkan and OpenGL ES | `XR_KHR_vulkan_enable2`, and `XR_KHR_opengl_es_enable` through EGL. |

The device draws each eye into the images of a swapchain of the runtime at the size that the runtime recommends, through the import of images of other owners, as the [render hardware interface](../graphics/rhi.md#images-of-other-owners) describes. A device with the [passes of two views](../graphics/rhi.md#passes-of-two-views) takes one swapchain of two layers for both eyes when the runtime recommends the same size for both, the left eye in the first layer, and every other device takes one swapchain for each eye. A device that cannot meet what the runtime needs, such as a GPU whose Vulkan is older than the runtime takes, fails with a sentence that names the runtime, and the player tries the next graphics API of the app.

The runtime paces the frames of the app while a session runs, since its wait for the next frame holds the frame until the headset wants it. On a PC, the window of the app still shows its frames too, so an app that shows its sessions in a headset whose refresh is faster than the monitor sets `window.vsync` of `haylen.json` to `false`, and the headset alone paces its frames.

## What a session offers

A session of OpenXR has the spaces `viewer`, `local`, `localFloor`, `stage` and `unbounded` where the runtime offers them, and a session that asks for a space that the runtime does not offer fails with the reason. The bounds of a session in the space `stage` are the rectangle of the play area that the person set up, which the session reports again when the person changes it. The feature `handTracking` needs `XR_EXT_hand_tracking`, the features `bodyTracking` and `faceTracking` one of the extensions of the section [the body and the face](#the-body-and-the-face), and the name of a space is a feature that the session grants where the runtime offers that space. A session that requires a feature that the runtime does not grant fails.

The blend modes of the session are those that the headset offers, and the app picks one with `session.blendMode`. The frame rates come from `XR_FB_display_refresh_rate` where the runtime has it, so `session:requestFrameRate(rate)` asks the headset for one of `session.frameRates`, and a runtime without it keeps its own. The scale of the views shrinks the part of each image that the views draw into.

The extensions that the engine enables where the runtime offers them are `XR_EXT_hand_tracking`, `XR_FB_display_refresh_rate`, `XR_EXT_local_floor`, `XR_MSFT_unbounded_reference_space`, `XR_EXT_render_model`, `XR_EXT_interaction_render_model` and those of the body, the face, the layers, the anchors and the foveation below, besides the binding of the graphics API. The list `xr.openXrExtensions` of `haylen.json` enables more, such as `XR_FB_passthrough`, which a plugin then reaches through the handles of the session, and the log names each one that the runtime does not offer.

## Layers, anchors and foveation

The runtime composes the [composition layers](rendering.md#composition-layers) of `session:addLayer` over the views, each from a swapchain of its own that the app draws into, so the text and the pictures on a layer are sampled once and stay sharp. Quads come with every runtime, and cylinders, equirects and cubes with `XR_KHR_composition_layer_cylinder`, `XR_KHR_composition_layer_equirect2` and `XR_KHR_composition_layer_cube`. A stereo layer shows the left half of its image to the left eye and the right half to the right eye. A layer of a kind that the runtime does not compose, or one past the most layers that the headset composes in a frame with the views, which is at least 16, is drawn into the views by the 3D renderer instead, so the app keeps the same code.

```lua
self.screen = self.session:addLayer({kind = 'cylinder', position = m.vec3(0, 1.4, 0), radius = 1.5, centralAngle = 1.2, aspectRatio = 2, pixelWidth = 2048, pixelHeight = 1024, owner = self})
```

The anchors of `session:addAnchor` are anchors of the runtime where it offers them: the spatial entities of `XR_EXT_spatial_anchor`, which the runtime starts while the session starts, or else the anchors of `XR_MSFT_spatial_anchor`. The runtime moves each anchor as it learns more of the room, and an anchor that it stops tracking for good leaves `session.anchors`. A runtime that asks the person before an app reads the scene around them refuses the spatial entities of an app that the person did not allow, which the plugin that owns that permission asks for. The engine then keeps the anchors where the app put them, as it does on a runtime without anchors, and the log says why.

`session.foveation` sets the fixed foveation of the views through `XR_FB_foveation`, `XR_FB_foveation_configuration` and `XR_FB_swapchain_update_state`, in the four steps of the runtime from none to high that the levels from 0 to 1 take. The runtime foveates the swapchains of OpenGL ES by itself. The swapchains of Vulkan come with a map of the density of their fragments through `XR_FB_foveation_vulkan`, which the runtime fills for the level, and the Vulkan device draws every pass into an eye by that map, on a GPU with `VK_EXT_fragment_density_map`. A session that another graphics API draws, or a runtime or a GPU without those extensions, answers `unsupported`, and the views keep their whole resolution.

```lua
self.session.foveation = 0.67
```

## Controllers and hands

The runtime reads the controllers through one action set of the engine, whose actions it binds to the controllers of the five common profiles of OpenXR, so the runtime of the headset maps them to the controllers that the person holds. Each hand is one source of input with its aim and its grip, the trigger, the squeeze, the thumbstick, the touchpad, the two buttons of the face and the menu, as the [sources of input](input.md#sources-of-input) describe, and `input.rumbleDevice` runs the motor of its controller.

Beside it, the action set of the app, named for people by the name of the app, holds one action for each [action of the app](input.md#actions-of-the-app) that the runtime reads itself, named for people by the name of the action, whose bindings join those of the engine in every profile that has their controls. A `button` or an `axis` action reads a float, which OpenXR gives as 0 or 1 for a button that only clicks, and a `vector` action reads a stick or a touchpad, each from both hands at once, so the screens of the runtime that move an action to another button change what the action reads.

| Profile of OpenXR | Profile of the engine |
| --- | --- |
| `/interaction_profiles/khr/simple_controller` | `generic-trigger` |
| `/interaction_profiles/oculus/touch_controller` | `oculus-touch` |
| `/interaction_profiles/valve/index_controller` | `valve-index` |
| `/interaction_profiles/htc/vive_controller` | `htc-vive` |
| `/interaction_profiles/microsoft/motion_controller` | `microsoft-mixed-reality` |

The models of the controllers come from `XR_EXT_render_model` and `XR_EXT_interaction_render_model` where the runtime offers them, once the app asks for them with `session:requestModels`, which the controllers of `graphics3d.newXrControllers` do. The session lists the models of the controllers that the person holds after the actions of a frame synced, and again when the runtime tells that they changed. Each model has the space at its root, which the frame locates, the file of glTF of the runtime and the states of its nodes that move. A runtime that has a model only in a file that needs an extension of glTF that Haylen does not read leaves that model out with a warning, so the controller shows the model of Haylen.

A source exists only while the runtime binds a profile to its hand, and its profile follows the controller that the person picks up. A trigger or a squeeze presses past half of its travel. A session with the feature `handTracking` publishes the 26 joints of each hand that the runtime tracks into `session.hands`, in the order of the hand skeleton of XR, with the pinch from the gap between the tips of the thumb and the index finger past their radii, and the aim of the source of the same hand.

## The body and the face

The features `bodyTracking` and `faceTracking` take the first extension of each row that the runtime offers and that the headset supports:

| Feature | Extensions, in their order |
| --- | --- |
| `bodyTracking` | `XR_FB_body_tracking`, with `XR_META_body_tracking_full_body` for the legs, `XR_BD_body_tracking`, `XR_HTC_body_tracking` |
| `faceTracking` | `XR_ANDROID_face_tracking`, `XR_FB_face_tracking2`, `XR_BD_facial_simulation`, `XR_HTC_facial_tracking` |

Each extension names its joints and its expressions in its own way, and the session publishes them all in the one form of the [body and the face](input.md#the-body-and-the-face): the 22 joints with their turns from the pose of a T, and the 52 expressions, each the share that it takes of the expressions of the extension. An expression that an extension does not track stays at `0`, such as the brows of a headset that reads the eyes and the lips alone. A joint that the runtime infers without tracking it has the confidence `0`.

A headset asks the person for a permission before it tracks the body or the face, such as `android.permission.FACE_TRACKING`. The engine declares and asks for no permission, so a plugin declares it and asks the person before the app opens the session. When the runtime refuses the tracker, a session that requires the feature fails with the reason, and one that names it as optional runs without it, leaves it out of `session.features` and writes the reason to the log.

## Objects for plugins

An extension of XR of a plugin reaches the objects of OpenXR through `getNative` of the session, as the [extensions](plugins.md#extensions) of XR describe, by these names:

| Name | Object |
| --- | --- |
| `openXr.instance` | The `XrInstance`. |
| `openXr.session` | The `XrSession`. |
| `openXr.systemId` | The `XrSystemId` of the headset. |
| `openXr.space` | The `XrSpace` of the space of the session. |
| `openXr.spatialContainer` | The `XrSpatialContainerEXT` of a session that shows through a spatial container, as [Android](#android) describes, or 0. |
| `openXr.getInstanceProcAddr` | The function `xrGetInstanceProcAddr` of the loader, which finds the functions of the extensions. |

```cpp
void PassthroughExtension::start(haylen::xr::SessionClient session, haylen::xr::TrackingClient) {
    auto* instance = reinterpret_cast<XrInstance>(session.getNative("openXr.instance"));
    auto* getProcAddress = reinterpret_cast<PFN_xrGetInstanceProcAddr>(session.getNative("openXr.getInstanceProcAddr"));
    getProcAddress(instance, "xrCreatePassthroughFB", reinterpret_cast<PFN_xrVoidFunction*>(&createPassthrough));
}
```

## Android

On Android, the instance takes the virtual machine of Java and the activity of the app, which the loader needs to find the runtime of the headset. The Android project of an app with `xr.openXr` declares what the loader needs: the permissions `org.khronos.openxr.permission.OPENXR` and `org.khronos.openxr.permission.OPENXR_SYSTEM`, which Android grants at the install, the queries that let the loader see the broker of runtimes, the library `libopenxr.google.so`, through which Android XR loads its runtime into the app, and the features `android.software.xr.api.openxr` and `android.hardware.vr.headtracking`, which the app uses without requiring them, so the same app still runs on phones and tablets. The section `platforms.android.manifest` of `haylen.json` removes or requires them like the other entries of the manifest.

The key `platforms.android.xrStart` says how a headset starts the app:

| Value | Start |
| --- | --- |
| `panel` | The default. Android XR starts the app as a panel, its activity, in a space that the system manages, and the engine reads that start from the manifest when the app first reaches OpenXR. An immersive session shows through a spatial container of OpenXR in its immersive mode, through `XR_EXT_spatial_container` and `XR_EXT_spatial_container_self_rendering`, while the panel stays where it is, and the session ends once the container hides at the request of the app or the person closes it. A runtime without these extensions has no immersive view beside a panel, so a session there is `unsupported` with a sentence that names the key. |
| `immersive` | The headset starts the app immersive, with the whole view for the app, and lists it under the category `org.khronos.openxr.intent.category.IMMERSIVE_HMD`, under which the launchers of headsets list the apps that start immersive. The sessions run as on the desktops. |

```json
{
    "xr": {"modes": ["immersiveVr"], "openXr": true},
    "platforms": {"android": {"xrStart": "immersive"}}
}
```

A session that shows through a container follows the container instead of the states of a session of OpenXR: it is visible once the container shows, focused while the person reaches the container with their input, and running while the runtime hides it. The frames of the container locate the views and hand their layers to the container, and a frame whose layers the runtime does not ask for keeps what the container showed.