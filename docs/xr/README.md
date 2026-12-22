# 🥽 XR

XR shows an app in a headset, over the world through the camera of a phone or inside a window that follows the viewer, through the runtimes of XR that the engine, the platform and plugins bring.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Immersive spaces of visionOS | The runtime `compositorServices` of visionOS: how an app turns it on, how its immersive space opens next to the window, the frames and views of the compositor, the pinches and touches of the person, the anchors that the device keeps, the ornaments of plugins and the objects of the compositor and ARKit for plugins. | [`visionos.md`](visionos.md) |
| OpenXR | The runtime `openXr` of Windows, Linux and Android: how an app turns it on, the graphics APIs that draw a session, what a session offers, the controllers and hands it reads, how a headset of Android starts the app and the objects of OpenXR for plugins. | [`openxr.md`](openxr.md) |
| XR | How XR works: the runtimes and the order the engine asks them in, the window that an app keeps beside its sessions, the modes and spaces of a session, its states, the frame that a runtime predicts, the runtime `inline` of every window, the runtime `webXr` of the web and how a plugin adds a runtime. | [`xr.md`](xr.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.xr` | The support of each mode of XR, the sessions of the app with their states, views, spaces and frame rates, and the events of their states. | [`lua-api/xr.md`](../lua-api/xr.md) |
