# ⚙️ Core

The core runs an app: the engine and its plugins, the frame, the threads, the Lua runtime, scenes, events, timers, tweens, jobs and the type registry, and the values and services that every other module builds on.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| AI | How the characters of an app decide what to do: state machines for modes, behavior trees for plans with fallbacks, utility selectors for needs that compete, influence maps for the best place, how the tools combine in one character and what they cost. | [`ai.md`](ai.md) |
| Animation | What the animation of both dimensions shares: one language of clips, players, animators, skeletons and poses, the loop modes, interpolations and event tables, the playhead, and the state graphs with their blend spaces and the targets they play on. | [`animation.md`](animation.md) |
| Architecture | The libraries the engine builds, the source layout, plugins, the platform boundary, the platform layers, the GPU devices and the renderers, the frame, threads, resource ownership, app packages, the web runtime and how hot reload works. | [`architecture.md`](architecture.md) |
| Binding modules | What a module that brings the engine to a programming language is made of: its application, the plugin of its runtime and its bindings, what the core gives it, the hooks of the development tools it fills and the rules it keeps. | [`bindings.md`](bindings.md) |
| Conversation | Branching conversations: conversations and the walks through them, the file of nodes, steps, choices and conditions, variables and commands that connect the writing with the game, texts for translators, saves that resume a walk and a check of every branch. | [`conversation.md`](conversation.md) |
| Lifecycle | What happens from start to stop: app states on each platform, the scene lifecycle, the game pause and process modes, autoloads and the owners that end listeners, timers and tasks. | [`lifecycle.md`](lifecycle.md) |
| Localization | Texts per language, the `localization` section of `haylen.json`, language tags in any form and their canonical form, the order in which the language is picked from the device or the app, where each platform keeps the languages of the person, and the events of a change. | [`localization.md`](localization.md) |
| Lua | The first steps of a Lua app: the app package and `haylen.json`, modules and asset paths, scenes, autoloads, classes, owners, disk access, asynchronous code, errors, hot reload, performance and Lua modules written in C++. | [`lua.md`](lua.md) |
| Math | The math of both dimensions: vectors, transforms, rectangles, circles, ray casts, polygons, curves, easing and springs in 2D, and vectors, matrices, rotations, transforms, shapes, curves, batches, spherical coordinates and harmonics, noise, planes and tolerance in 3D. | [`math.md`](math.md) |
| Plugins | How every part of the engine is a plugin of the plugin contract: the definition of a plugin, plugins of C and C++, the plugin set with its checks, services, wrappers, the stages of the frame, the replacement of a built-in, the scopes of the engine and the process, the launch phases and the early exit, and the development checks. | [`plugins.md`](plugins.md) |
| Storage | Where an app keeps its data, files with atomic writes on the frame thread or the I/O pool, save slots with backups, versions and migrations, copies of slots on other devices, when data becomes durable, the resume state and the classes of the context in C++. | [`storage.md`](storage.md) |
| Types | The type registry: how a C++ type describes its properties and methods once, the values a property holds, the marks of a property, and how tools read and write any registered type. | [`types.md`](types.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen` | Engine version, platform, graphics API, every field of `haylen.json` with its default, the app clock, time scale, the game pause, app states with the cover of native UI, lifecycle options, autoloads, classes, quitting with an exit status and fatal errors. | [`lua-api/haylen.md`](../lua-api/haylen.md) |
| `haylen.ai` | Finite state machines, behavior trees, utility selectors and influence maps. | [`lua-api/ai.md`](../lua-api/ai.md) |
| `haylen.animation` | State graphs with parameters, blend spaces and transitions that play on the animators of both dimensions, and the loop modes, interpolations and event tables that every animation object shares. | [`lua-api/animation.md`](../lua-api/animation.md) |
| `haylen.collections` | Object pools that recycle Lua values, ring buffers of the newest values, float buffers shared with C++ and byte writers and readers of binary messages. | [`lua-api/collections.md`](../lua-api/collections.md) |
| `haylen.conversation` | Branching conversations with lines, choices, conditions, variables, commands, variants and saves. | [`lua-api/conversation.md`](../lua-api/conversation.md) |
| `haylen.events` | The event bus with channels, priorities, filters, owners and queued delivery, and the lifecycle events of the engine. | [`lua-api/events.md`](../lua-api/events.md) |
| `haylen.jobs` | Long Lua work spread over several frames under a time budget. | [`lua-api/jobs.md`](../lua-api/jobs.md) |
| `haylen.localization` | Translated text with placeholders, plural forms, a fallback language, a language that follows the device or the choice of the app, canonical language tags, the best match of a tag and pseudo translation, the direction of each language, numbers, dates and lists written the way each language writes them, and assets per language. | [`lua-api/localization.md`](../lua-api/localization.md) |
| `haylen.log` | Messages with a level in the engine log, the level that filters them and where each platform writes them. | [`lua-api/log.md`](../lua-api/log.md) |
| `haylen.math` | The types `Vec2`, `Vec3`, `Vec4`, `Mat3`, `Mat4`, `Quat`, `Plane3D`, `Transform3D`, `DualQuat`, `Rect2D`, `Color`, `Transform2D`, `Spline2D`, `Spline3D`, `CurvePath3D`, `NurbsSurface` and `NurbsVolume` and how to pass them, colors in linear light, HDR and color temperature, the color spaces of screens and the physical units of light, cameras and projections, 3D shapes with ray casts, overlaps and frustum culling, random numbers and random points of spheres, cones and boxes, noise in 2D, 3D and 4D, easing, geometry, ray casts against shapes, polygon booleans, marching squares, splines in 2D and 3D with paths of curves, frames and NURBS surfaces and volumes, springs, signal filters, shuffle bags, weighted choices and Poisson disk sampling in 2D and 3D. | [`lua-api/math.md`](../lua-api/math.md) |
| `haylen.nodes` | What node trees of both dimensions share: descriptions that save and build nodes, prefabs and the asset type `prefab`, components and the registry of component types. | [`lua-api/nodes.md`](../lua-api/nodes.md) |
| `haylen.plugins` | The plugins of the engine of the app in the order of the plugin set, and the services that plugins publish for scripts by name. | [`lua-api/plugins.md`](../lua-api/plugins.md) |
| `haylen.preferences` | Player choices that persist between sessions under dotted keys, with the volumes, full screen and action map of the engine. | [`lua-api/preferences.md`](../lua-api/preferences.md) |
| `haylen.scene` | The stack of scenes and their lifecycle: asynchronous loads with progress, preloads, loading views, transitions that cover, hold and reveal or keep both scenes alive with built-in and custom effects, completion promises, tasks and listeners that end with their scene, process modes and the input events of the player. | [`lua-api/scene.md`](../lua-api/scene.md) |
| `haylen.signal` | Signals with priorities, one-shot, deferred and owned listeners, and the `Connection` of every listener. | [`lua-api/signal.md`](../lua-api/signal.md) |
| `haylen.snapshots` | Saving the state of a simulation by step from plain tables and parts of scripts, restoring and discarding steps, the hashes of a step with the report of a desync, and the steps that play again without their sounds. | [`lua-api/snapshots.md`](../lua-api/snapshots.md) |
| `haylen.storage` | Private files of the player, the folder Varn's `fs` shares with them, named save slots with summaries, versions, migrations, backups and cloud copies, and the resume state, on the frame thread or on the I/O pool. | [`lua-api/storage.md`](../lua-api/storage.md) |
| `haylen.timer` | Functions that run after a delay or at an interval, and waits that a task awaits, with owners and process modes. | [`lua-api/timer.md`](../lua-api/timer.md) |
| `haylen.tween` | Tweens of fields and engine properties, ready-made motions, timelines, staggers and full playback control. | [`lua-api/tween.md`](../lua-api/tween.md) |
| `haylen.types` | The registered types of the engine and the app with their categories, bases, properties with their kinds and marks, and methods. | [`lua-api/types.md`](../lua-api/types.md) |
