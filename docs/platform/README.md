# 📱 Platform

Platform covers the window and the device, the services every platform offers, the ways an app reaches native code and the ports of the engine to other platforms.

No first app needs this block. Come here with a question:

- To use the camera, purchases, ads or any other thing of the system, look for a plugin that has it, and [Plugins](plugins.md) shows how to add it or to write one.
- To call a library in C, read [Native code](native.md).
- For an app that lives on the desktop, such as a widget or a pet above the taskbar, read [Desktop](desktop.md), and [Displays](displays.md) for more than one monitor.
- For a phone or a tablet that turns, read [Orientation](orientation.md).
- [Platform bridge](platform-bridge.md) and [Ports](ports.md) are for people who write native parts and bring Haylen to a new platform.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Desktop | Frameless, transparent, always-on-top and click-through windows, their placement on the displays, menus and quitting. | [`desktop.md`](desktop.md) |
| Displays | The displays of every platform with their ids, areas, scales, refresh rates and modes, how an app follows them as they change and the screens of a browser. | [`displays.md`](displays.md) |
| Embedded apps | Apps that run inside another app, such as the app of an editor: what they have of their own and share, their frames, picture and sound, messages, failures that stay inside, budgets and limits. | [`embedded-apps.md`](embedded-apps.md) |
| Kinds of plugins | Every kind of plugin, from ads and purchases to renderer passes, tool extensions and language runtimes, with the mechanisms it uses, the contributions it brings to each platform, the rules of the stores and the limits of the platforms. | [`plugin-kinds.md`](plugin-kinds.md) |
| Native code | Native libraries called from Lua, their callbacks and threads, packaging them with an app and integrating SDKs with a C API. | [`native.md`](native.md) |
| Orientation | The orientation of an app on phones and tablets, the windows that iPadOS and the large screens of Android turn and resize, the fit of an app of one orientation into them, the turn screen and what a lock of the orientation answers on each platform. | [`orientation.md`](orientation.md) |
| Platform bridge | The JSON bridge between Lua and native code: calls, events, bytes, timeouts, screens and the native side on every platform. | [`platform-bridge.md`](platform-bridge.md) |
| Plugins | Native plugins from `haylen plugin new` to publishing: `plugin.json` with its typed contributions and their merge rules, `haylen.lock`, the Lua API, the services of the engine, screens, requirements, the Apple, Android, web and desktop parts and the demo plugin. | [`plugins.md`](plugins.md) |
| Ports | Adding a platform that the repository does not hold, such as a game console: the three layers of engine, private port and private plugin, `HAYLEN_PORT_DIR` with `port.cmake` and `haylen_port`, the SDK of a port, the engine port and backend that the tooling installs from outside, the GPU device of the API `port`, shaders, testing and private continuous integration. | [`ports.md`](ports.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.accessibility` | The accessibility settings of the system with their changes: text size, reduced motion, high contrast, reduced transparency, forced colors and screen readers. | [`lua-api/accessibility.md`](../lua-api/accessibility.md) |
| `haylen.bridge` | The JSON bridge to native code, such as sign-in and purchases, with bytes next to the JSON, calls that return promises with owners, cancellations and timeouts, typed failures, calls without answers, retained and batched events, the handles of the plugins of the app, their screens and the video and audio streams of their native parts. | [`lua-api/bridge.md`](../lua-api/bridge.md) |
| `haylen.display` | The displays of the device with their ids, areas, scales, refresh rates and modes, the display of the window, their changes and the screens of a browser. | [`lua-api/display.md`](../lua-api/display.md) |
| `haylen.embedded` | Apps that run inside the app with an engine, a Lua state and a texture of their own, their surface, lifecycle, messages, log, errors and budgets, and the messages of an app that another app runs. | [`lua-api/embedded.md`](../lua-api/embedded.md) |
| `haylen.native` | Native libraries for Varn's `ffi`, found where the app ships them, their symbols, callbacks from any thread and the interface of the engine for libraries. | [`lua-api/native.md`](../lua-api/native.md) |
| `haylen.system` | What the device and its operating system are, the theme, the battery and the languages of the person with their changes and the clipboard. | [`lua-api/system.md`](../lua-api/system.md) |
| `haylen.window` | Window size, fullscreen, title, cursor, on-screen keyboard, orientation, status bar, navigation bar, system gestures, back button and folds, and on desktops frameless, transparent, always-on-top and click-through windows with their frame. | [`lua-api/window.md`](../lua-api/window.md) |
