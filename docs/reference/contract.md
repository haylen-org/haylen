# 📜 Plugin contract

This page lists every service, interface, enum and struct of the plugin contract, which the command `haylen engine contract` writes from the description in `engine/contract/`. The [guide of the contract](../tools/contract.md) explains the description, the boundary and the layers that the tooling generates.

The engine follows version 3 of the contract.

## The context core

The kernel, which every plugin reaches and none removes: the stages of the frame, the plugin set, the log, the accounting of memory and the process.

### The stages of core

| Stage | Per view | Description |
| --- | --- | --- |
| `haylen.stage.platform` | No | Runs first in every frame: the covers of native screens, the viewport and the safe area, the news of the window and the devices, the events that plugins of the process published and the replies of the platform. |
| `haylen.stage.input` | No | Runs in every frame after `platform`: the input of the player reaches the listeners of the input in the order it arrived, then the gamepads, the action map and the gestures update. |
| `haylen.stage.preUpdate` | No | Runs in every frame of an app in the foreground after `input`, also in a frame that an app that redraws on change skips: the start of the app once its holds ended, the assets that finished loading and the event loop of the scheduler. |
| `haylen.stage.fixedUpdate` | No | Runs once for each fixed step that the clock owes, with the seconds of the step, before the scenes take the same step. |
| `haylen.stage.update` | No | Runs once in each frame that updates the app, after the timers and the tweens and before the scenes update. |
| `haylen.stage.lateUpdate` | No | Runs after the scenes updated, such as for the transforms of nodes that the scenes moved. |
| `haylen.stage.prepareRender` | No | Runs once in each frame that draws, before any view draws, once the views of the frame are known. |
| `haylen.stage.render` | Yes | Runs once for each view of the frame that shows the current scene, after the scenes of the view drew, with the view. |
| `haylen.stage.ui` | Yes | Runs once for each view of the frame after the interface of its scenes, with the view. |
| `haylen.stage.overlay` | No | Runs once in each frame that draws, above every view, the error screen and the status bar. |
| `haylen.stage.endFrame` | No | Runs once in each frame that draws, after the frame was submitted to the GPU. |

### `haylen.core.Plugins`

A singleton service. The plugins of the plugin set of the process and of the engine, in the order they start. The C++ layer calls it through `core::PluginsClient` and implements it through `core::PluginsProvider`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getCount()` | `u32` | `frame` | None | Returns the number of plugins of the set. |
| `describe(index: u32)` | `struct<Info>` | `frame` | `notFound` | Describes the plugin at a place of the start order. |

#### The enum `Plugins.Scope` of core

Whether a plugin starts with each engine or once for the process.

| Value | Description |
| --- | --- |
| `engine` | The plugin starts and stops with each engine. |
| `process` | The plugin starts once for the process and outlives every engine. |

#### The struct `Plugins.Info` of core

What the plugin set knows of a plugin, whose texts stay valid while the plugin is loaded.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `string` | The id of the plugin, such as `haylen.ui`. |
| `name` | `string` | The name of the plugin that people read. |
| `version` | `string` | The version of the plugin. |
| `scope` | `enum<Scope>` | The scope of the plugin. |
| `started` | `bool` | Whether the plugin runs now. |

### `haylen.core.Log`

A singleton service. The log of the engine, which writes every record to the log of the platform and the recent log of the debug tools. The C++ layer calls it through `core::LogClient` and implements it through `core::LogProvider`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `write(record: struct<Record>)` | Nothing | `any` | None | Writes a record. |

#### The enum `Log.Level` of core

How serious a record is.

| Value | Description |
| --- | --- |
| `debug` | Details for whoever debugs the plugin. |
| `info` | What happened. |
| `warning` | Something that may be wrong. |
| `error` | Something that failed. |

#### The struct `Log.Record` of core

One record of the log.

| Field | Type | Description |
| --- | --- | --- |
| `level` | `enum<Level>` | How serious the record is. |
| `message` | `string` | The sentence of the record. |

### `haylen.core.Memory`

A singleton service. The accounting of the memory that plugins allocate themselves, which the memory budget and the statistics of the engine count. The C++ layer calls it through `core::MemoryClient` and implements it through `core::MemoryProvider`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `track(category: name, bytes: i64)` | Nothing | `any` | None | Counts bytes that a plugin allocated, or released with a negative count, under a category, such as `maps.tiles`. |
| `getUsage(category: name)` | `struct<Usage>` | `any` | `notFound` | Returns the memory of a category. |

#### The struct `Memory.Usage` of core

The memory of one category.

| Field | Type | Description |
| --- | --- | --- |
| `bytes` | `i64` | The bytes that the category holds now. |
| `peak` | `i64` | The most bytes that the category held at once. |

### `haylen.core.Process`

A singleton service. The process that plays the apps, which outlives every engine that it makes. The C++ layer calls it through `core::ProcessClient` and implements it through `core::ProcessProvider`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `exit(status: i32, reason: string)` | Nothing | `any` | `invalid`, `unsupported` | Ends the process before its first engine starts, with the exit status and the reason that the log keeps, such as a store client that starts the app again through itself. Only the start of a plugin of the process and the hooks of the launch phases end the process, which ends once the hook that asked returns. |
