# 📜 API policy

Apps written for Haylen keep working when the engine grows. This page is for people who change the engine or review a change. It says which parts of the engine are its public API and which parts are internal. It also gives the rules that every API follows, so that a new capability, option or field enters without changing what an app already calls. Every change to the engine follows this page, and the review of a change checks it.

## What is public and stable

The public API is what an app, or a project that extends the engine, can reach:

- The Lua modules `haylen` and `haylen.<module>` that `require` returns. That covers every function, method, property, option, enum name, event name, event payload, error code and error message that their [reference pages](../lua-api/README.md) list.
- The public C++ headers under `engine/include/haylen/`, with the namespaces of their contexts, such as `haylen::graphics2d` and `haylen::ui`. That covers the plugin contract of `haylen/contract/` with its face of C++, `haylen::core::Plugin`, `PluginDefinition` and `PluginSet`, and the plugins that apps construct or reference. The Lua layer adds the binding toolkit in `engine/lua/include/haylen/lua/`, in the namespace `haylen::lua`, with which projects install their own Lua modules.
- The app package: the keys of `haylen.json`, the folders `source/` and `content/`, `source/main.lua` as the entry point, the asset paths relative to `content/`, and the formats of the data files of the engine, such as `.particles2d`, the screens of the UI and themes.
- The contract of native plugins: `plugin.json`, the bridge methods and events named `<id>.<name>`, the error codes of the bridge, and the native interfaces: `HaylenPlugin`, the Android plugin classes and the JavaScript module of the web part.
- The commands and options of `haylen` with their JSON results, the keys of `haylen.json` that the tooling reads, such as `category`, `kind`, `cpp` and the sections of `platforms`, the manifest `plugin.json` with its contribution types, `haylen.lock`, the contracts `PlatformBackend` and `EnginePort` with their entry point groups, the CMake package of the SDK with its targets `haylen::engine`, `haylen::runtime`, `haylen::lua`, `haylen::player` and `haylen::native`, and the function `haylen_add_app`.

### The API of ports

The headers of `engine/include/haylen/port/`, in the namespace `haylen::port`, are the API that a [port](../platform/ports.md#the-public-api-of-ports) builds a platform on, with the function `haylen_port` of CMake. They are public and stable like the rest of `engine/include/haylen/`, with one more rule: `port::Contract::kVersion` names the version of that contract, and every change that a port must follow, such as a new pure method of a service, a changed signature or a new required argument of `haylen_port`, grows it in the same change. A new optional service that a port provides keeps the version, since a port that provides none of it gets the answer of the engine for a platform without it. A port names the version it follows in `CONTRACT`, and the configuration of the engine stops with a sentence that names both versions when they differ, so a port never builds against a contract it does not follow. The audio output of a platform whose sound the audio library of the engine does not know is the service `haylen.audio.Output` of the plugin contract, which the web platform of the engine provides as a port does, so it stays stable for every port.

A name that a reference page or a guide documents is public. A name that no page documents is not public, even when Lua can reach it, such as a metatable in the registry.

The promise holds for source code. A closed plugin that ships its engine part as a prebuilt binary names the version of the plugin contract that built it, and the preparation of an app takes the binary only with an engine of that version, so its author builds the same source again for a new version of the contract, as the [plugin guide](../platform/plugins.md) describes.

## What is internal

Everything under `engine/src/` is internal. That includes the headers of the built-in plugins kept there, the launch stack of `engine/src/platform/`, the player and the service window of `engine/src/runtime/`, the SDL platform layer of `engine/src/runtime/sdl/`, the GPU devices of `engine/src/gpu/`, and the wire formats that only the engine and the content tool read. Internal code changes freely, and apps never include it or rely on it.

The dependencies of the engine, such as SDL, Box2D, miniaudio and Varn, are internal too. Apps reach them only through the API of the engine. The one exception is the Varn modules that the engine installs for apps, whose own reference lives in the Varn repository.

## How an API grows

A capability enters as new names, never as a new meaning of an existing name. The rules below keep every API open for growth.

### Options

- A function that may ever need more than its essential inputs takes an options table as its last argument. A C++ method takes an options struct with designated initializers and defaults. A new option is a new key with a default that keeps the old behavior, so a call that leaves it out behaves exactly as before.
- A number, a table or a color that an app leaves to the engine or the system is absent, `nil` in Lua, missing or `null` in `haylen.json` and an empty `std::optional` in C++, and where the other values are words it is the word `auto`, so no `0`, `-1` or word such as `system` stands for it. A plain number of the plugin contract, which has no empty value, keeps `0` for it with the meaning in its documentation. A limit that `0` turns off is another meaning and stays a number.
- Essential inputs are positional and come first, such as the texture and the position of a draw. Nothing positional follows the options table. A positional boolean is kept only for the one switch that defines a call, such as `closed` of a polyline or `restart` of `animator:play`. Every other switch is an option.
- An unknown key raises `Unknown option "<key>".`. So a misspelled option never passes silently, and a key added later never collides with a key of the app.
- A name that a module or a type does not have is an error too, such as `The module "haylen.nodes2d" has no member "trees".`. The table that `require('<id>')` of a plugin returns refuses a missing name too, such as `The plugin "device-camera" has no member "capture".`. So a call of a wrong name fails with the name itself. Every error of an unknown name ends with the closest one that exists, such as `Did you mean "tree"?`, when one is close. The class `core::SimilarName` finds it.
- The last table of a draw call holds the draw order keys of [`haylen.graphics2d`](../lua-api/graphics2d.md#draw-order) together with the options of that draw, such as `borderScale` of a nine-slice or `rotation` of a mesh. So a draw gains options without another argument.
- A number that the engine hands to Lua never carries a negative zero, so a coordinate at the origin prints as `0` and never as `-0`.
- The engine keeps most numbers as 32-bit floats, which hold every number from `-3.4028234663853e+38` to `3.4028234663853e+38`, infinities and NaN. A finite number past that range, from Lua or from a data file of the app, is an error instead of an undefined conversion. An argument raises `bad argument #<n> to '<function>' (number out of range)`, an option raises `The option "<option>" of "<function>" is invalid: number out of range.`, and a number inside a table or a document raises `The number <value> lies outside the numbers from -3.4028234663853e+38 to 3.4028234663853e+38 that the engine holds.`.
- Hot paths that run per item, such as the primitives of `graphics2d` and the queries of `physics2d`, take numbers positionally, to avoid tables in a loop. They end with an optional table for everything that may come later.

```lua
local graphics2d = require('haylen.graphics2d')

graphics2d.beginScreen()

-- The radius is essential, so it is positional, and the draw order keys share the last table.
graphics2d.drawCircle(320, 180, 24, '#FFE0A040', {layer = 2, blend = 'additive'})
```

### Returns

- A function returns one value, or a few values whose meaning and order never change, such as a width and a height, a value and an error message.
- Anything that describes a thing, such as what holds the focus or a hit of a ray cast, is a table with named fields. So it gains fields without changing the ones that apps read.
- Lists are Lua sequences. A list whose items describe things holds tables.
- C++ returns structs for the same reason, and a struct gains members with defaults.

### Objects

- Everything that the app starts and may end early returns an object that ends it, never an id that a module function takes: a [`Timer`](../lua-api/timer.md#timer) of `timer.after` with `cancel()`, a [`Task`](../lua-api/haylen.md#task) of `haylen.spawn` and `jobs.spawn` with `cancel()`, and a [`Voice`](../lua-api/audio.md#voice) of `audio.play` with `stop()`, whose state, such as `volume` and `time`, is a property of the voice.
- An object ends with one verb of the [table of verbs](#the-verbs-of-the-lua-api), the one of its kind, and never with a synonym of it.
- An object reports its events through `object:on(event, listener, {owner})` and a module, that of a plugin too, through `module.on(event, listener, {owner})`, which both return a [`Connection`](../lua-api/signal.md#connection). An object never takes a function as a property, and a callback of one call, such as `onComplete` of a tween, is an option of that call.
- A state that the app only reads is a property, such as `batch.size` and `world.bodyCount`, and a state of a module is a function `name()` with its setter `setName(value)`. A state that the app writes as it is is a writable property, never a property next to a method `setX`, and a change that takes more than the value is a method named after what it does, such as `node:reparent(parent, {keepWorld = true})`, next to a read-only property.
- A switch or a setting of a call goes into its options table, never after it, such as `audio.play(sound, {volume = 0.5, loop = true})`.
- An object keeps its state with `save()`, which returns it, and takes it back with `restore(saved)`, while `encode()` and `decode(bytes)` work on bytes that a file or the network carries, and `load` reads a document that the app writes by hand, such as a file of the package or the actions and bindings of an [action map](../lua-api/input.md#action-map), whose `save()` gives the same document back, so it has no `restore`.

### Many objects in one call

A call from Lua into the engine is cheap, and a hundred thousand of them in a frame are not. So a type that an app holds in large numbers offers its work for many objects at once, next to the methods of one object.

- The objects stand in a list of their kind that the owner of the objects makes, such as `tree:newNodeList` of nodes, `world:newBodyList` of bodies and `world:newInstanceList` of mesh instances. The engine checks the list once and then walks its own array.
- The numbers travel in a [`FloatBuffer`](../lua-api/collections.md#floatbuffer), which Lua and the engine read in place. The reference of each call says how many floats one object takes and in which order. A place of 3D takes 7 floats, the position and the rotation, and a matrix takes 16 by columns, so the bodies of physics hand their places to the instances of a world without a line of Lua in between.
- A call that reads into a buffer starts with `read`, such as `world:readTransforms`, and a call that writes to the objects starts with `write` or `set`. The place of the first float follows the buffer, `1` by default.
- A call checks every object and every number before it changes anything, so a mistake never leaves half of the objects moved.
- Queries follow the same shape: a batch of rays keeps its rays and its hits, and one call casts them all, with an `Async` form that runs on the worker threads.

```lua
local collections = require('haylen.collections')

local places = collections.newFloatBuffer(7 * #crates)
physics:readTransforms(crates, places)
world:writeTransforms(meshes, places)
```

### Handles

A value that names something inside a world, such as a `Body3D`, a `Node3D` or a `MeshInstance3D`, is a handle. It is small, two handles of one thing compare equal, and the thing still ends when the app removes it, however many handles refer to it.

- The thing ends with its verb, such as `remove()` or `destroy()`, with its owner or with its world. From then on `valid` reads `false` and every other member raises a sentence that says what is gone.
- A type whose `remove()` ends itself has no `remove(x)`, since an empty value would then end the whole thing instead of the part. What takes a part out names the part, such as `removeVoice(voice)` of a sound occlusion beside its `addVoice(voice)`.
- A later thing never takes over the handle of a gone one, so a handle that an app kept too long fails instead of moving a stranger.

### Events and callbacks

- An event or a callback that carries data passes it as one table with named fields, or as at most two values whose order is part of the contract, such as `code` and `reason` of a closed socket. A later version adds fields to the table, never values before existing ones.
- Engine events of [`haylen.events`](../lua-api/events.md) that carry data pass one table, so `sceneEntered` passes `{scene}` and `guiMounted` passes `{gui}`. An event without data gains a table when it first carries some.
- Event names and callback names use the same verbs for the same ideas across modules: `onComplete` and `'complete'` when something reaches its end, `onCancel` when it ends before it completes, `Started` and `Finished` for the phases of a transition, and `Changed` for a value that changed.
- An event of an object uses the word of the same moment on the event bus, such as `'connected'` and `'closed'` of a socket and `'complete'` of a video. A name that an object lacks raises one sentence for every object, `The <object> has no event "<name>". Its events are "<a>" and "<b>".`, through `lua::ObjectEvents`.
- Every function that registers a listener, starts a task or starts a job takes an `owner`. Without one it takes the default owner. So nothing runs for an owner that is gone, as the [owners of `haylen.events`](../lua-api/events.md#owners) describe.
- An asynchronous call of the C++ API that answers through a callback, such as those of `platform::Window`, `platform::System`, `platform::Bridge` and `platform::Screens`, takes an empty callback when the caller does not want the answer, and the answer then reaches nobody.
- A callback of the C++ API that may bring a failure takes one [`core::Result<T>`](../core/bindings.md#what-the-core-gives), which holds the value or the failure and never both, and `core::Result<void>` where there is no value. The failure is a `core::Failure` with the `code`, the `message` and the `data` that Lua reads. A context whose callers act on more than the code names an exception of its own as the error of the result, such as `assets::LoadError` and `content::Error`, which derives `core::FailureSource`. An answer that finds nothing is no failure, so it is a value, such as the empty `std::optional` of a pick.

### Asynchronous calls

- A call that finishes later returns a Varn promise, which a coroutine awaits. The name of every function and method that returns a promise ends with `Async`, such as `assets.loadAsync` and `tween:waitAsync`, while a property that holds a promise keeps its plain name, such as `task.promise`.
- Work that the app starts and may end early, such as a coroutine of `haylen.spawn` or a job of `jobs.spawn`, returns one [`Task`](../lua-api/haylen.md#task) with `cancel()`, `active` and `promise`, whatever runs it.
- Every promise settles. Work that ends before it finishes, because the app cancelled it or its owner ended, rejects its promise with the code `cancelled`.
- A call takes an `owner` and a `cancel` in its options, a [`Cancellation`](../lua-api/haylen.md#cancellation) of `haylen.newCancellation()`, and gives up when either ends it.
- A rejection that the app asked for, such as a cancellation, never stops the app. Its failure has the `code` `cancelled`, and a task that raises such a failure ends without the error screen too.
- A rejection that the app may act on carries a table next to its message, which `await` returns as its third value. The table holds the one shape `{code, message, data}` and the same fields as the other failures of its module, such as the `code` of the content failures and the IDs in their `data`.
- A promise resolves with one value, which follows the rules of returns, so its result grows like any other.

### Capabilities that a platform may gate

Each platform decides on its own when a person grants a capability, such as the camera, the microphone, the location, notifications, the local network, the clipboard or the screens of the desktop. One platform grants it at once, another asks the person, and another never asks. So every API of such a capability takes its shape from the strictest platform, and an app runs the same flow everywhere.

- A call that a platform may gate is asynchronous on every platform. It returns a promise or a call, even where the platform answers at once.
- Its answer is a state from one shared vocabulary, never a boolean: `granted`, `prompt` (the person has not been asked yet, or the system did not show its prompt) and `denied` (the person refused, or the system stopped asking), plus `unsupported` with its reason where the platform has no such capability. A permission of a plugin also answers `unknown` where the platform does not tell the app until it tries. The calls of the engine that a system may refuse, such as fullscreen, the modes of the mouse, keeping the screen on, the clipboard, the persistence of the storage of a browser and every screen of a browser, answer with a `platform::SystemAnswer`, whose promise resolves once the call did its work and rejects with the code `denied` or `unsupported` and the sentence that says why.
- Every permission of a plugin can be checked before it is used and requested on its own, through a check and a request that the Lua API of its plugin offers, such as `deviceCamera.permission()` and `deviceCamera.requestPermission()`. A platform that never asks answers `granted`, so an app never needs a branch per platform.
- A requirement that the app must declare, such as a manifest permission or a usage text, is checked first. When it is missing, the call logs once what is missing and how to add it, then fails with `unsupported` and `data.missing`.
- The use of a capability that was refused or revoked fails with its own clear error, which names the capability and how to ask for it again. It never waits silently or returns empty data.
- A use whose request ended in `prompt`, because the system did not show its prompt, fails with the code `denied` as well, since only the platform decides when it asks. Its sentence says that the system did not ask and that the app may ask again later.
- The reference page of each gated capability lists what every platform answers and when it asks the person, so the behavior is predictable on all of them.
- The engine owns, asks for and answers no permission. Every permission belongs to the plugin that serves the capability, which declares it in the `permissions` of its `plugin.json` and asks the system for it through the API of each platform, as the [plugin guide](../platform/plugins.md#permissions) describes.

### Value types

- Enums cross into Lua as their `camelCase` string names, each the C++ value with a lowercase first letter, from the one table of names of the enum, its `core::EnumNames` specialization. So a new value is a new name, and the names keep their meaning. A string option that picks one of a set of values is such an enum.
- One state is one property. When several setters or booleans describe states that exclude each other, so some of their combinations contradict each other or one of them is ignored while another is on, they are one property with an enum of the common names of its states, such as the `timeSource` of a tween, `'scaled'`, `'unscaled'` or `'fixedStep'`, instead of `unscaled` and `fixedStep`, which a tween on fixed steps would ignore. Options that combine freely stay separate booleans, such as `flipHorizontal` and `flipVertical`, and a choice between two states that nothing else touches stays one boolean, such as the `unscaled` of a timer.
- Colors, vectors and rectangles take every form that the [math reference](../lua-api/math.md) lists, such as `'#AARRGGBB'`, `{x, y}` and `{x, y, width, height}`, everywhere a function takes one.
- Numbers keep their units across modules: seconds for time, radians for angles and for the hue of a color, design units for positions on the screen and in 2D, meters for every distance, size and position of 3D, and pixels for textures. The pages of the conventions of [2D](../2d/coordinates.md) and [3D](../3d/coordinates.md) list the axes, the turns and the other units.
- Names that cross into Lua are `camelCase`, and types are `PascalCase`. C++ accessors become Lua properties without their `get` and `set` prefixes, as the naming rules of `AGENTS.md` describe.

### Errors

- An error message is a complete sentence that says what was wrong and what is expected. The messages that a reference page lists are part of the API.
- Every failure that apps tell apart takes one shape, the table `{code, message, data}`, whose stable `code`, such as `unsupported` or `timeout`, apps compare instead of the message. The errors of the bridge, the rejections of promises and the `error` events share it. A failure that nothing tells apart from the others takes the code `failed`, so every rejection has a code to read. An error that a function raises at once is a string with the line of the script that called it, such as for a wrong argument. Only a failure that the script may act on, such as an algorithm that this device cannot run, raises the table, which a binding does by throwing a `lua::CodedError` and which `tostring` reads as its message.

### The plugin contract

The services, interfaces and structs of the [plugin contract](contract.md) grow so that the source of every plugin goes on as it is:

- A service or an interface gains a function with the key `optional`, which says what a call does where the provider lacks the function. The compiler, the plugin file of Lua and the engine ask no provider for it, and a provider of C++ or Lua that wraps a service hands it to the provider inside.
- A struct gains a field at its end, whose zero means what the struct meant without it, as its key `zero` says.
- The generator knows from `contract.json` what each service, interface and struct held when it joined the contract. It refuses a later function without `optional`, a later field without `zero` and a description that lost a function that every provider gave.
- A function without a struct among its parameters gains no parameter. What it cannot take enters as a new function that takes options.
- An enum, an event, a service, a registry and a stage are new names.

The promise covers the source of a plugin, a closed plugin included, and not its binaries. A [prebuilt engine part](distribution.md#prebuilt-engine-parts) holds the layouts of the one version of the contract that built it, so its author packages it again with the SDK of each engine from the same source, and the preparation of an app names both versions when they differ.

## One vocabulary

Every language of Haylen names one idea with one word, so a person who knows the C++ API reads the Lua API, the contract and the native parts of plugins without a dictionary.

### The words of every language

| Idea | C contract | C++ | Lua | Swift and Objective-C | Kotlin and Java | JavaScript |
| --- | --- | --- | --- | --- | --- | --- |
| The entry of a plugin | `haylen_plugin_<id>` fills `HaylenPluginDefinition` | `define(PluginDefinition&)` | a definition table | a class of `HaylenPlugin` | a subclass of `HaylenPlugin` | the default export |
| Start and stop | `start`, `stop`, `startProcess`, `stopProcess`, and `release` frees the object of the definition | `start`, `stop` | `start`, `stop` | `start`, `stop` | `start`, `stop` | `start`, `stop` |
| The id of a plugin | `id` | `getId` | `id` | `id` | `id` | `id` |
| The values of the parameters of a plugin | — | `getParameters` | `parameters` | `parameters` | `parameters` | `parameters` |
| Add something to a registry | `add` | `add` | `add` | `add` | `add` | `add` |
| Take it out again | `remove`, or the end of the owner | `remove`, or `Connection::disconnect` | `remove`, or `disconnect` | `remove` | `remove` | `remove` |
| Answer a native call | `addHandler` | `addHandler` | — | `addHandler` | `addHandler` | `addHandler` |
| Send an event | `emit` | `emit` | `emit` | `emit` | `emit` | `emit` |
| Hear an event | `listen` | `on` | `on` | `on` | `on` | `on` |
| Keep the engine running | `holdEngine` | `holdEngine` | — | `holdEngine` | `holdEngine` | — |
| Run a background task of the system | `add` of `BackgroundTasks` | `BackgroundTasks::start` | — | `startBackgroundTask` | `startBackgroundTask` | — |
| End it when the system takes its time back | `remove` of `BackgroundTasks` | `BackgroundTasks::expire` | — | `expire` | `expire` | — |
| End a hold | `release` | `release` | `release` | `release`, `releaseHold` in Objective-C, which keeps `release` for reference counting | `release` | `release` |
| A requirement of the platform | `require` | `require` | — | `require` | `require` | `require` |

- `register` is never a verb, since it is a keyword of C++ and does not say which registry. A registration is an `add` of the thing it adds, such as `addHandler` or `addDisplay`, and `remove` takes it out.
- Every registration has an owner, and it ends when its owner ends, or earlier through the `Connection` or the handle that it returns.
- Options come last, as a struct or a table, and a cancellation is an option, never a second function. The one exception is the handler of a call in Kotlin and Java, such as `addHandler(method, options, handler)`, which stands after the options, so Kotlin takes it as the block behind the call.

No public name takes a word outside these, such as `registerType`, `init`, `onLoad` or `endHold`. The initializers of Objective-C and Swift keep the name `init` of their languages, and the methods of the delegates of a system keep the names that the system gives them.

### Ids and names

| Name | Grammar | Examples |
| --- | --- | --- |
| Plugin id | Words of lowercase letters, digits and dashes that start with a letter, joined by dots | `camera-scanner`, `maps.tiles` |
| Plugin of the engine | `haylen.` and its context, and the name of a second plugin of a context after it | `haylen.audio`, `haylen.development`, `haylen.platform.return-hold`, `haylen.lua.execution-budget` |
| Service of the engine | `haylen.<context>.<Interface>`, whose interface names what it is and never ends in `Plugin` | `haylen.core.Events`, `haylen.ui.Ui` |
| Service of a plugin | `<plugin id>.<Interface>` | `maps.Tiles` |
| Registry | A service whose interface is plural, with `add` and `remove` | `haylen.test.Painters` |
| Stage | `haylen.stage.<name>`, and `<plugin id>.<name>` for a stage that a plugin adds | `haylen.stage.update` |
| Event | The type of its publisher, in `PascalCase` and nested in its class, which Lua hears with a lowercase first letter | `Engine::AppBackground` is `appBackground` |
| Registered type | The C++ type with its dimension, and the id of its plugin in front for a type of a plugin | `Body2D`, `maps.MapView` |
| Asset type | `camelCase`, with the dimension of the context of the plugin that adds it, which owns the value it hands out, and the id of its plugin in front for a type that a plugin adds through the contract | `texture`, `spriteAtlas2d`, `maps.heightMap` |
| Native method and event | `<plugin id>.<camelCase>` | `camera-scanner.scan` |

Only the engine takes the prefix `haylen.`. The plugin set refuses it for a plugin of an app with a sentence that names the plugin, and a plugin that replaces a part of the engine provides or wraps its `haylen.` service under an id of its own, as the [plugins guide](../core/plugins.md#ids) describes.

What an app or a plugin adds by name to a registry of the engine keeps its name when a later version of the engine takes the same one:

- An easing, a component type of nodes, a component kind of the UI, an effect of rich text and a transition effect of an app answers its short name before a built-in one, until its connection ends. The built-in one always answers its full name, such as `haylen.quadOut`, `haylen.label` or `haylen.fade`.
- An event, an asset type, a markup tag of rich text, an interpolator and a motion that a later version of the engine adds is known to scripts by its full name alone, `haylen.<name>`, so a short name that a script already uses keeps its meaning.
- Nothing that an app or a plugin adds starts with `haylen.`, and two things that apps and plugins add under one name stay an error, which names it.

### The verbs of the Lua API

| Meaning | Verb | Example |
| --- | --- | --- |
| Make a free object | `module.newX(options)` | `nodes.newWorld({owner = self})` |
| Make a part of a parent | `parent:addX(options)` | `world:addBody{}` |
| Make a value | a lowercase factory. The constant directions, such as `m.up()`, the values read from another form, such as `m.fromAxisAngle` and `m.fromHex`, and the numbers of `m.random` are values too, so none of them takes `new` | `m.vec3(1, 2, 3)` |
| End a free object | `destroy()` | `world:destroy()` |
| End a part | `remove()` | `body:remove()` |
| End a stream, a file, a socket or a window | `close()` | `socket:close()` |
| End a task, a timer, a promise or a wait | `cancel()` | `timer:cancel()` |
| End a listener | `disconnect()` of its `Connection` | `connection:disconnect()` |
| End a hold or a reference to an asset | `release()` | `hold:release()` |
| Control what plays | `play()`, `pause()`, `stop()` | `voice:pause()` |
| Listen | `object:on(event, fn, {owner})`, which returns a `Connection` | `events.on('appBackground', fn)` |
| Call something that finishes later | `nameAsync(..., {owner, cancel})`, which returns a promise | `assets.loadAsync(path)` |
| Start work that may end early | `spawn(fn, {owner})`, which returns a `Task` | `jobs.spawn(fn)` |
| Keep and bring back a state | `save()` returns a table and `restore(table)` takes it, while `encode` and `decode` work on bytes | `world:save()` |
| Read a state that the app does not change | a property | `world.bodyCount` |
| Fail | one shape, `{code, message, data}`, through `lua::Promise::reject` | — |

The description of a context names in `luaModules` the Lua modules that bind the context through its generated clients, such as `haylen.events` and `haylen.types` of `engine/contract/core.json`, as the [contract guide](contract.md#the-description) describes. No function of such a module is named with the verbs create, kill, free, delete, register or unregister.

## What is frozen

The public API of 2D, the core, the UI, audio, input, the network, the content, the tooling and the plugin contract is frozen. It only grows. The API of 3D and of XR still changes, and so does everything that [is internal](#what-is-internal).

The folder `engine/api/` holds the frozen API as a list, one fact in each line. A fact is a name with what a caller relies on: an argument with its place, an option with its type and default, a field of an event, a C++ function with the types of its parameters, a key of `haylen.json` or an option of a command:

```text
haylen.timer function timer.after argument 1 seconds
haylen.timer function timer.after argument 1 seconds required
```

The command [`haylen engine api --check`](../reference/commands.md#engine-api) reads the API of the tree and compares it with the list, and it runs on every push. These rules follow from it:

- A line never goes away. A renamed function, an option with another default or an argument that moved is a line that went away, so the check fails.
- Something new passes. Add it beside what exists, by the rules above, and run `haylen engine api`, which adds its lines to the list in the same commit.
- Something new that every caller has to give fails, such as a required argument of a function that exists, a required key or a pure function of an interface, since apps and plugins without it would break.
- Only the owner of Haylen decides that a line goes. The line then stands in `engine/api/except.txt` with its reason.

The Lua part of the list comes from the reference pages, so the test `LuaOptionsTest` checks that the name of every option, key, property and field of it also stands in the code of its context.

Neither of them sees a changed meaning, such as another unit or another order of calls, or a default that changed in the code of a binding alone. A review looks for it, and the tests of the engine hold the behavior.

## How deprecation is avoided

The engine has no deprecated names, aliases or compatibility branches. It keeps its API stable by design instead:

- A name says exactly what it is from the start, in the words that the whole engine shares, so it never needs a better name later.
- Every API is open for growth through the rules above. So new needs become new keys, new fields and new functions, instead of new signatures of old ones.
- A public API is reviewed before it ships. A new function, option or event follows this page, has its reference page, and has tests of its options, errors and payloads.

When a public API that is not frozen still has to change, the change lands in one commit. That commit updates the engine, its bindings, the tests, the reference pages, the guides, the test project, the samples and the templates together, without an alias. The reference page describes only the new form.
