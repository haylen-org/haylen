# 🥽 XR

XR shows an app in a headset, over the world through the camera of a phone or inside a window that follows the viewer, through the runtimes of XR that the engine, the platform and plugins bring. Start with [a first session](xr.md#a-first-session), a whole app of a few lines. XR draws through the 3D renderer, so read the [first scene of 3D](../3d/README.md#a-first-scene) before it.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Augmented reality | How an app places what it draws in the world around a phone: the image of the camera behind the world, the hit tests that find the surfaces of the room, the light that the runtime estimates, the depth of the room and how a runtime of a plugin, such as ARKit or ARCore, publishes them. | [`augmented-reality.md`](augmented-reality.md) |
| Immersive spaces of visionOS | The runtime `compositorServices` of visionOS: how an app turns it on, how its immersive space opens next to the window, the frames and views of the compositor, the pinches and touches of the person, the anchors that the device keeps, the ornaments of plugins and the objects of the compositor and ARKit for plugins. | [`visionos.md`](visionos.md) |
| Input of XR | How an app reads the people in a session: the sources of input of a runtime, the actions of the app that a runtime reads through its own bindings, the controllers with their models and rays, and the hands, planes, meshes and anchors that a session tracks. | [`input.md`](input.md) |
| OpenXR | The runtime `openXr` of Windows, Linux and Android: how an app turns it on, the graphics APIs that draw a session, what a session offers, the controllers and hands it reads, how a headset of Android starts the app and the objects of OpenXR for plugins. | [`openxr.md`](openxr.md) |
| Rendering of XR | How the 3D renderer draws the views of a session into the images of its runtime, the composition layers that a runtime shows over the views, and the comfort options, the rig and the play area of the person. | [`rendering.md`](rendering.md) |
| WebXR | The runtime `webXr` of the web: what a browser offers a page, the features a session asks for, how it draws through WebGL2 or WebGPU and how it reads the sources of input of the browser. | [`webxr.md`](webxr.md) |
| XR | How XR works: the runtimes and the order the engine asks them in, the window that an app keeps beside its sessions, the modes and spaces of a session, its states, the frame that a runtime predicts, the blend modes, the runtime `inline` of every window, the runtime `simulator` and the C++ API. | [`xr.md`](xr.md) |
| XR in plugins | How a plugin adds a runtime of its own, such as the augmented reality of a phone, and the extensions that add features to the sessions of every runtime. | [`plugins.md`](plugins.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.xr` | The support of each mode of XR, the sessions of the app with their states, views, spaces and frame rates, and the events of their states. | [`lua-api/xr.md`](../lua-api/xr.md) |
