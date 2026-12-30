# 🌙 Lua guide

This guide is the first page to read after the [quick start](../../README.md#quick-start). It walks you through how a Haylen app is made in Lua: the app package, `haylen.json`, modules, scenes, owners, asynchronous code, errors and hot reload. Each section explains one idea with a short example and links to the reference for the details. Two words come back in all of them. A frame is one picture on the screen, and the engine makes a new one many times per second. The frame thread is the one thread that runs your scripts and draws the frames, so slow work there makes the app stutter. The last sections cover performance and how a C++ project adds its own Lua modules.

Haylen apps are written in Lua 5.5. The engine runs them through [Varn](https://github.com/varn-org/varn), a Lua runtime with an event loop, worker threads and modules for the network and the file system. Every engine module has a reference page in the [Lua API reference](../lua-api/README.md), and the [architecture guide](architecture.md) explains what happens underneath.

## The app package

An app is a package. A package is a folder, or the same folder zipped, that holds these entries:

- `haylen.json` at the root, with the settings of the app.
- `source/`, with the Lua modules of the app.
- `content/`, with the assets: images, sounds, fonts, maps and data files.
- `plugins/`, with the manifest and the Lua modules of every [plugin](../platform/plugins.md) that the app uses.

Nothing else in the folder belongs to the package. So the native sources that `haylen.json` names, notes, build files and the native parts of plugins can live next to it.

```text
my-app/
  haylen.json             Window, design resolution and identity, read before any Lua runs.
  source/
    main.lua           Entry point.
    config.lua         Any other Lua module.
    scenes/
      main-menu.lua    Loaded with require('scenes.main-menu').
  content/
    images/hero.png    Loaded with assets.texture('images/hero.png').
    preload.json
  plugins/
    ads/
      plugin.json      The manifest of a plugin that haylen.json lists.
      source/
        init.lua       Loaded with require('ads').
```

Lua files take `dash-case` names, such as `main-menu.lua`. Asset files and folders take lowercase names with dashes, such as `audio/fire-loop.ogg`.

The command `haylen app run my-app` plays a folder in the desktop player of the desktop SDK, whose executable `haylen` also plays a zip file, such as `build/sdk/desktop-release/macos-arm64/bin/haylen my-app.zip` on a Mac. To make the zip file, run `haylen app zip my-app -o my-app.zip`. It zips `haylen.json`, `source/`, `content/` and the `plugin.json` and `source/` of every plugin, with `haylen.json` at the root of the archive. The [distribution guide](../tools/distribution.md) shows how to run a package on every platform and in the browser.

## haylen.json

The file `haylen.json` holds the settings that the engine needs before any Lua runs, such as the size of the window. The runtime reads it before the window exists. Every field is optional, so an app may start with a name and an identifier and add the rest when it needs it.

```json
{
    "name": "Haylen Island",
    "identifier": "com.haylen.app.island",
    "version": "1.0.0",
    "build": 1,
    "category": "game",
    "window": {"title": "Haylen Island", "width": 1280, "height": 720},
    "design": {"width": 1920, "height": 1080, "scaling": "expand"},
    "lifecycle": {"halt": "inactive"},
    "clearColor": "#FF47ABA9"
}
```

These are the parts of `haylen.json` that most apps set.

| Part | What it sets |
| --- | --- |
| `name`, `identifier`, `version`, `build`, `category` | Who the app is. The `identifier` also names the folder where the app keeps the files of the player, the `build` is the build number that grows with every upload to a store, and the optional `category` is what the stores and the app menus show the app among. |
| `window` | The size and title of the window, fullscreen, and the desktop modes, such as a window without a frame. |
| `design` | The design resolution: the space of units that the app draws in, whatever the size of the screen. |
| `orientation`, `splash` | How a phone holds the app, and the launch screen. |
| `lifecycle`, `audio` | What the app does when it loses the focus, and how it shares sound with other apps. |
| `debug` | The debug statistics and drawings. |
| `localization` | The folder of the texts of each language and the fallback language, which the [localization guide](localization.md#configuring-the-languages) explains. |
| `lua` | The modules that load before the first scene, the reload mode and the execution budget of development, which the Lua layer of the engine reads. |
| `plugins` | The plugins of the app. |

The [reference of `haylen.json`](../reference/haylen-json.md) lists every key with its default. Scripts read the same settings, with every default filled in, from `require('haylen').config`.

The engine checks the file strictly. An unknown key is an error, so a misspelled field never goes unnoticed. A value of the wrong type or out of its range is an error too. A package whose `haylen.json` fails shows the reason on the screen instead of the app, and the reference lists [every message](../reference/haylen-json.md#errors-of-haylenjson).

## source/main.lua

The file `source/main.lua` is the entry point of the app. It runs once when the engine starts, after every plugin has installed its modules and the autoloads have started, and before the first frame. It usually loads shared data, sets up input and the theme of the interface, and shows the first scene. This is the whole entry point of the sample Haylen Island.

```lua
local assets = require('haylen.assets')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local preferences = require('systems.preferences')

assets.defineGroups(assets.json('preload.json'))
input.loadActions(assets.json('input/actions.json'))
ui.loadTheme('ui/theme.json')
ui.setTheme('harbor')
preferences.apply()

scene.push(require('scenes.boot').new())
```

## Modules and require

Split an app into modules: one Lua file per scene, system or kind of object. The function `require(name)` loads a module once and returns what the module returns. Later calls with the same name return the same value.

`require` looks for a module in this order:

1. A module that is already loaded. Varn's modules are loaded from the start.
2. A module of `package.preload`. These are the engine modules, such as `haylen.graphics`, the modules that the plugins of a C++ project add and the modules that plugins add or replace through the contract.
3. A module of the app, in the `source/` folder. The name `scenes.main-menu` loads `source/scenes/main-menu.lua`, and when that file is missing, `source/scenes/main-menu/init.lua`.
4. A module that a [searcher of a plugin](#searchers-of-modules) finds.

A module whose first part is the id of a plugin in `haylen.json` comes from the `source/` folder of that plugin instead. So `require('ads')` loads `plugins/ads/source/init.lua`, and `require('ads.consent')` loads `plugins/ads/source/consent.lua`. A module of the app named after a plugin is therefore an error when the app starts, as the [plugin guide](../platform/plugins.md#modules) explains.

```lua
-- The file `source/config.lua`.
return {startLevel = 'forest', lives = 3}
```

```lua
local config = require('config')

print('The game starts in the ' .. config.startLevel .. ' with ' .. config.lives .. ' lives.')
```

A missing module raises `The module "scenes.missing" was not found. No module of the engine or of a plugin has this name. The app package has no file "source/scenes/missing.lua" or "source/scenes/missing/init.lua".`. The fields `package.path` and `package.cpath` are empty, and the function `package.loadlib` does not exist, so nothing ever loads from the file system of the computer. Native libraries load through [`haylen.native`](../lua-api/native.md). An app therefore behaves the same from a folder, a zip file or the browser.

The first time `require` loads a module, it returns a second value. For a module of the package that value is the path of its file. When `require` is the last argument of another call, wrap it in parentheses, as in `scene.push((require('scenes.level')))`. Otherwise the path becomes an extra argument of that call.

Two modules may use each other, and only one of them requires the other at its top level. When each one requires the other while it loads, directly or through more modules, `require` raises `The module "player" is required again while it still loads, through "player", "weapon", "player". Move one of these calls of "require" into the function that uses the module.`. A call of `require` inside a function runs later, once both modules loaded:

```lua
-- The file `source/weapon.lua`, whose module `player` requires it at its top level.
local Weapon = {}

function Weapon.fire()
    local player = require('player')
    player.recoil()
end

return Weapon
```

### Text only

Modules load as Lua text. The one exception is a protected release, where the Lua modules of the app and its plugins ship as bytecode, compiled by the release build. Only the module loader of the engine loads that bytecode, as the [content guide](../content/content.md#lua-bytecode) describes. Errors name the same files and lines either way.

App code itself loads chunks only as text:

- The functions `load` and `loadfile` take only text. A mode other than `'t'` raises `chunks load only as text, so the mode is 't'`, and a binary chunk fails to load.
- The function `dofile` runs only text files.
- The function `string.dump` does not exist.

The reason is safety. The Lua virtual machine never checks precompiled bytecode, and bad bytecode can build values that crash it. So the only bytecode that ever runs is the bytecode of a protected release, whose signed and encrypted catalog vouches for every module.

### Engine values are protected

The values that the engine hands to Lua, such as sprites and textures, have protected metatables. A metatable is the hidden table that gives a Lua value its methods and operators.

- The function `getmetatable(value)` returns the name of the type, such as `'haylen.Sprite2D'`. Use it to tell engine values apart.
- The function `setmetatable` cannot replace their metatables, and neither can the debug library. The function `debug.getmetatable` returns the same as `getmetatable`, and `debug.setmetatable` raises `The metatable of this value is protected and cannot be changed.` for an engine value.
- The functions `debug.getregistry`, `debug.getuservalue` and `debug.setuservalue` do not exist.
- The functions `debug.getupvalue` and `debug.setupvalue` see no upvalues in native functions.
- The frames of native functions show no locals to `debug.getlocal`, since their stack slots hold the state of the engine while they run. They refuse `debug.setlocal` with `The locals of native functions cannot be changed.`, and `debug.getinfo` leaves `func` out for them.

So no script can finalize an engine value by hand or give it the members of another type, and no internal function of the engine runs with arguments it did not expect.

### The modules of Varn

Varn's modules live in the same Lua state: `async`, `http`, `socket`, `json`, `fs`, `zip`, `crypto`, `log`, `platform`, `process`, `datetime`, `xml` and `ffi`. The [Varn documentation](https://github.com/varn-org/varn) describes them. A C++ app finds what `crypto`, `datetime`, `xml` and `zip` do in the classes of [data and cryptography](data.md). Apps log with `haylen.log`, not with Varn's `log`, and call the native code of plugins with `haylen.bridge`, not with Varn's `platform`. For files of the player, use `haylen.storage`, as [files of the player](#disk-access) shows. Browsers have no raw TCP, so the `socket` module works only in native builds, as the [networking guide](../network/networking.md) explains with the other limits of the browser. An app that another app launches with `nativeAccess` set to `false` has no `ffi`, `process` or `haylen.native` module and no `io.popen` or `os.execute`, as [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) describes.

## Asset paths

Every asset path is relative to the `content/` folder of the package and never starts with `content/`. A path that starts with `@` and the id of a plugin, such as `@ocean-kit/models/buoy.glb`, names a file of the `content/` folder of that plugin, as [the plugins guide](../platform/plugins.md#content-of-a-plugin) shows.

```lua
local assets = require('haylen.assets')

-- Reads `content/sprites/knight/idle.png` from the package.
local idle = assets.texture('sprites/knight/idle.png')
```

Paths use `/` as the separator, and `.` segments are ignored. An absolute path raises `The path "<path>" must be relative.`, and a path that leaves the package raises `The path "<path>" must stay inside its root folder.`. The same rule holds for every module that reads files of the package, such as `haylen.tiled`, `haylen.audio`, `haylen.localization` and `haylen.ui`. The [`haylen.assets`](../lua-api/assets.md) reference covers the cache, preload groups and loading in the background.

## Scenes

An app shows one screen at a time, such as a title screen, a level or a pause menu. Each screen is a scene, and the scenes form a stack. The scene on top runs, and pushing a scene on top of another, such as a pause menu over a level, keeps the one below alive.

A scene is any Lua table with optional hooks: functions that the engine calls at the right moment, such as `enter`, `exit`, `update`, `render` and `ui`. Two fields change how a scene behaves:

- `transparent = true` keeps the scenes below drawing, for an overlay such as a pause menu.
- `processMode` decides whether the scene runs while the game is paused, as the [lifecycle guide](lifecycle.md#pause-and-process-modes) explains.

Only the top scene updates, and only its input listeners hear input. The engine looks each hook up by name on every call and passes the table as `self`, so methods that a table inherits through a metatable or a [class](#classes) work too. A scene usually lives in a module of its own.

```lua
-- The file `source/scenes/title.lua`.
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local title = {}
title.__index = title

function title.new()
    return setmetatable({elapsed = 0}, title)
end

function title:update(dt)
    self.elapsed = self.elapsed + dt
    if input.pressed('confirm') then
        scene.replace(require('scenes.level').new(), {duration = 0.6, color = '#FF000000'})
    end
end

function title:ui()
    graphics2d.beginScreen()
    graphics2d.drawText(nil, 'Press start', 960, 540, {size = 72, color = '#FFFFFFFF', anchor = {0.5, 0.5}})
end

return title
```

Then `source/main.lua` shows it with `require('haylen.scene').push(require('scenes.title').new())`.

A scene can also load what it needs in its `load` hook before it shows, with progress and an optional loading view. The [lifecycle guide](lifecycle.md#scene-lifecycle) explains the states of a scene and when each hook runs, and the [`haylen.scene`](../lua-api/scene.md) reference lists every hook, stack operation and transition. Gameplay reads input through the action map of the [input guide](../input/input.md), and menus and the readouts over a game, such as the health and the coins, use the [UI guide](../ui/ui.md).

## Autoloads

Some things live longer than any scene, such as the profile of the player, the music or a connection to a server. Make such a module an autoload: list it in the `autoloads` array of the `lua` section of `haylen.json`, and it loads before `source/main.lua` runs and lives for the whole app. An autoload is the table that its module returns. It receives hooks like a scene, such as `start`, `update` and `stop`.

```json
{
    "name": "Haylen Island",
    "identifier": "com.haylen.app.island",
    "lua": {"autoloads": ["state.session"]}
}
```

```lua
-- The file `source/state/session.lua`.
local session = {kills = 0, time = 0}

function session:update(dt)
    self.time = self.time + dt
end

function session:reset()
    self.kills, self.time = 0, 0
end

return session
```

Any module reaches the autoload through `require` or through `haylen.autoloads`, under the last part of its module name in camel case.

```lua
local haylen = require('haylen')

local session = haylen.autoloads.session
session.kills = session.kills + 1
print(require('state.session').kills) -- 1
```

The [lifecycle guide](lifecycle.md#autoloads) lists the hooks and when they run, and [`haylen.autoload`](../lua-api/haylen.md#haylenautoloadname-module) adds an autoload while the app runs. The [loading guide](../content/loading.md#autoloads) explains how autoloads differ from preloads and how a release ships them.

## Classes

Lua has no classes of its own, but games have many objects of the same kind, such as enemies, items or scenes. The function `haylen.class(name, parent, ...)` builds a class: a table of methods that every object of the class shares. A class can inherit from a parent class and take mixins, which are tables of methods that several classes share. Calling the class creates an object and runs its `init` method.

```lua
local haylen = require('haylen')

local Unit = haylen.class('Unit')

function Unit:init(name, health)
    self.name, self.health = name, health
end

function Unit:describe()
    return self.name .. ' has ' .. self.health .. ' health.'
end

local Hero = haylen.class('Hero', Unit)

function Hero:init(name)
    Hero.super.init(self, name, 100)
end

local ana = Hero('Ana')
print(ana:describe()) -- Ana has 100 health.
print(ana:is(Unit)) -- true
```

The [`haylen.class`](../lua-api/haylen.md#haylenclassname-parent-) reference lists every member of a class, such as `super`, `is` and `include`.

## Owners

A listener, a timer or a tween that outlives the thing it belongs to keeps running code for something that is gone, such as a scene that the player left. Owners prevent that. Every function that registers a callback takes an `owner` option. When the owner ends, everything registered with it ends too.

```lua
local events = require('haylen.events')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

local level = {}

function level:enter()
    -- The listener and the timer belong to the level, so they end when it unloads.
    events.on('coinCollected', function(value) print('A coin of ' .. value .. ' points.') end, {owner = self})
    timer.every(1, function() print('The level ticks.') end, {owner = self})
end

scene.push(level)
```

A scene ends when it unloads, and any other table ends when the garbage collector frees it. The [lifecycle guide](lifecycle.md#subscription-scopes) lists every kind of owner and every function that takes one.

## Disk access

An app reads its own package through [`haylen.assets`](../lua-api/assets.md), which works the same from a folder, a zip file or the browser. It writes only to the storage folder of the player, which every platform gives the app for itself. Two modules write there.

The module [`haylen.storage`](../lua-api/storage.md) reads and writes that folder right away, on the frame thread. Each of its file and slot functions also has an `Async` version that runs on the I/O pool, a set of worker threads for slow input and output, as [calls on the I/O pool](../lua-api/storage.md#calls-on-the-io-pool) describes. Its paths are relative to the folder and cannot leave it. Its writes are atomic, which means a crash never leaves half a file, and they create missing folders. It also lists and removes files and keeps save slots. The function `storage.flush()` makes the files durable on platforms that buffer them, such as the browser. The engine flushes by itself when the app goes to the background.

The module `fs` of Varn reads and writes in the background, on the I/O pool too. It returns promises that a task awaits, as [asynchronous code](#asynchronous-code) explains. Use `fs` for large files, for streaming, for folders and for anything that should not hold up a frame. Its paths are not confined, so build them from `storage.root()`, the absolute path of the storage folder.

| Task | `haylen.storage` | Varn `fs` |
| --- | --- | --- |
| Read a file | `storage.readText(path)`, `storage.readJson(path)` | `fs.readFile(path)`, or `fs.open(path, 'r')` to stream |
| Write a file | `storage.writeText(path, text)`, `storage.writeJson(path, value)` | `fs.writeFile(path, data)`, `fs.append(path, data)` |
| List files | `storage.list(folder)`, every file below the folder | `fs.readdir(path)`, the entries of one folder |
| Create a folder | Implicit on write | `fs.mkdir(path)` |
| Remove | `storage.remove(path)` | `fs.removeRecursive(path)` |
| Other | `storage.exists(path)`, `storage.flush()`, save slots | `fs.exists(path)`, `fs.stat(path)`, `fs.rename`, `fs.copy` |

```lua
local async = require('async')
local fs = require('fs')
local storage = require('haylen.storage')

storage.writeJson('data/profile.json', {name = 'Ana', coins = 12})
print(table.concat(storage.list('data'), ', ')) -- data/profile.json

async.spawn(function()
    local cache = storage.root() .. '/cache/maps'
    fs.mkdir(cache):await()
    fs.writeFile(cache .. '/island.json', '{"size": 64}'):await()
    local names = fs.readdir(cache):await()
    local profile = fs.readFile(storage.root() .. '/data/profile.json'):await()
    print(names[1], #profile > 0) -- island.json true
    fs.removeRecursive(storage.root() .. '/cache'):await()
    print(storage.exists('cache/maps/island.json')) -- false
end)
```

## Asynchronous code

Some work takes time, such as loading a large image, waiting for a server or waiting for a timer. A frame must never wait for it, or the app would freeze. So such functions return a promise instead of the result. A promise is a value that settles later: it resolves with a result or rejects with an error.

The name of every function of the engine that returns a promise ends with `Async`, such as `assets.loadAsync`, `assets.preloadAsync`, `bridge.callAsync`, `timer.waitAsync` and `handle:waitAsync()` of a tween. The `http` requests of Varn return promises too.

### Tasks and await

A task is a function that runs as a coroutine, so it can pause and resume. Start one with `async.spawn(fn)`. Inside a task, `promise:await()` pauses the task until the promise settles, while the app keeps running. Then it returns the result.

The method `:await()` never raises. It returns the value when the promise resolves, and `nil` and the error message when it rejects. A promise of the engine that rejects with a failure, such as a bridge call, returns the failure after the message, the table `{code, message, data}`. So always check the result.

```lua
local async = require('async')
local assets = require('haylen.assets')
local log = require('haylen.log')

local hero = {}

async.spawn(function()
    local texture, failure = assets.loadAsync('images/hero.png'):await()
    if not texture then
        log.warning('The hero could not be loaded: ' .. failure)
        return
    end
    hero.texture = texture
end)
```

`:await()` works only inside a task. Code at the top level of `source/main.lua` or in a scene hook starts one with `async.spawn`. The `load` hook of a scene already runs in a task. For a task that belongs to a scene, use [`haylen.spawn(fn, {owner})`](../lua-api/haylen.md#haylenspawnfn-options): the task stops for good when its owner, such as its scene, goes away.

### When tasks resume

A task resumes during the poll of the event loop at the start of a frame, before the updates of that frame. The poll has a budget of a quarter of the frame time, between 1 and 8 milliseconds. It runs in passes. A promise that settles during a pass, such as the one of `async.yield()`, resumes its task in the next pass. That pass runs in the same frame while the budget lasts, and in the next frame once it is spent. An `:await()` of a promise that already settled answers at once, without a pause. The `async.sleep` of Varn counts the time of the clock and ignores the pause, the time scale and the process modes, so app code waits with [`timer.waitAsync`](../lua-api/timer.md#timerwaitasyncseconds-options), which follows them.

So a loop of many small steps awaits `async.yield()` now and then to hand the frame back. A long computation that never awaits runs as a [job](#long-computations) instead. The debug overlay and `debug.stats().eventLoop` of [`haylen.debug`](../lua-api/debug.md#debugstats) show the budget and whether work was left for the next frame.

### Cancelling a task

The functions `async.spawn` and `async.run` return the handle of the task. Its `task.cancel()` stops the task for good: no promise resumes it again, and its coroutine closes. Closing runs its to-be-closed variables, which are the locals declared with `<close>`. That happens at once when the task waits, and right after its next `:await()` when the task cancels itself. A to-be-closed variable that raises while its task closes stops the app with the error screen, like a failed task.

```lua
local async = require('async')
local timer = require('haylen.timer')

local countdown = async.spawn(function()
    for seconds = 3, 1, -1 do
        print(seconds .. ' seconds left.')
        timer.waitAsync(1):await()
    end
end)

async.spawn(function()
    timer.waitAsync(1.5):await()
    countdown.cancel()
    print('The countdown was cancelled.')
end)
```

### Owners and cancellations

The engine runs tasks of its own with [`haylen.spawn(fn, {owner})`](../lua-api/haylen.md#haylenspawnfn-options), which end with their owner, such as a scene, so no line of a task runs once its owner is gone. Every asynchronous call of the engine takes an `owner` and a `cancel` in its options too. The call gives up when its owner ends or when the app cancels the [`Cancellation`](../lua-api/haylen.md#cancellation) that `haylen.newCancellation()` made, and its promise rejects with a failure whose `code` is `cancelled`. Such a failure is one that the app asked for, so it never stops the app or reaches the error screen, whether a promise rejects with it or a task raises it.

```lua
local bridge = require('haylen.bridge')
local haylen = require('haylen')

local search = haylen.newCancellation()

haylen.spawn(function()
    local results, message, failure = bridge.callAsync('maps.search', {text = 'beach'}, {cancel = search}):await()
    if failure and failure.code == 'cancelled' then
        return
    end
    print(results and #results or message)
end)

-- The person typed again, so the earlier search is no longer needed.
search:cancel()
```

### Failures nobody hears

An error that escapes the function of `async.spawn` or `async.run` stops the app. The error screen shows it with the stack of that task, like an error in a scene hook, and a web page receives it through `onError`. Code that expects a failure catches it with `pcall` inside the task. A raised table is a failure in the one shape `{code, message, data}`, so the error screen shows its `message`, and a table whose `code` is `cancelled`, such as `error({code = 'cancelled', message = 'The download stopped.'})`, ends the task without the error screen, since the app asked for it.

A promise that rejects while nothing awaits it, catches it or passes it to a combinator such as `async.all` is an error of the app too. The work that the app started failed, and nobody heard of it. Varn checks once the code that ran when the promise rejected returns to the event loop, so a task that awaits the promise a little later still observes it. The error screen then shows the message of the promise after the sentence `A promise rejected, and nothing awaited or caught it.`, unless its failure has the code `cancelled`. It shows the stack that the rejection carries, such as the stack of the task of `async.promise` that failed, and no stack when native code rejected it, such as a failed request.

- Work whose failure does not matter catches it with `promise:catch(fn)`, which returns a new promise of what `fn(message, failure)` returns, where `failure` is the table `{code, message, data}`.
- Promises meant to settle together are awaited with `async.all` or `async.allSettled`. Awaiting them one after another would leave the later ones unobserved while the task waits for the first.

```lua
local async = require('async')
local http = require('http')

-- A ping whose failure the app does not care about.
http.client.get('https://example.com/ping'):catch(function() end)

async.spawn(function()
    -- Both requests are observed at once, so a failure of the second one never stops the app while the task waits for the first.
    local pages, failure = async.all({http.client.get('https://example.com/a'), http.client.get('https://example.com/b')}):await()
    print(pages and #pages or failure)
end)
```

The engine receives these failures through the handler that it sets with `async.onFailure`. The same handler receives the errors of `ffi` callbacks that fail outside any `ffi` call, of the handlers of Varn's servers and of the callbacks of `http.client.stream`, each with its stack as a list of frames. An app that sets a handler of its own takes them over, and they no longer stop the app.

A rejection that the engine reports another way never stops the app like this. Such rejections are these:

- A scene change whose load failed, whose error goes to a listener of `sceneLoadFailed` that takes it or to the log, as [`haylen.scene`](../lua-api/scene.md#errors) describes.
- A group of `context:preloadAsync` that failed the load it belongs to.
- A job that ended with its owner, as [`haylen.jobs`](../lua-api/jobs.md) describes.
- The content promises of [`haylen.content`](../lua-api/content.md#errors).
- A permission or a capability that the person or the platform refused, which the log reports once.
- A GPU capture that failed after it started, which the log reports.
- A bridge call, a dialog, a screen or a request of `http.client` that the app cancelled, a call on a socket or a listener that the app closed, a combinator such as `async.all` that one of them ended, and a task that raised a failure whose `code` is `cancelled`.

### Long computations

Long computations written in Lua, such as generating a map, run as jobs of [`haylen.jobs`](../lua-api/jobs.md). The Lua state belongs to the frame thread, so a job cannot run on another thread. Instead, a job is a coroutine that works within a time budget each frame and pauses at `jobs.checkpoint()` when the budget is spent. The function `jobs.spawn` returns the [`Task`](../lua-api/haylen.md#task) of the job, whose `promise` gives its result and whose `cancel` ends it early.

```lua
local async = require('async')
local jobs = require('haylen.jobs')

async.spawn(function()
    local total = jobs.spawn(function()
        local sum = 0
        for index = 1, 1000000 do
            sum = sum + index
            jobs.checkpoint()
        end
        return sum
    end).promise:await()
    print('The total is ' .. total .. '.')
end)
```

Engine work written in C++, such as decoding images and sounds, already runs on worker threads and needs no jobs.

### Timeouts of requests

The option `timeoutSeconds` of Varn's `http` requests is one deadline for the whole request. It counts from the connection to the last byte of the answer, across every redirect, so a server that keeps sending a little at a time still ends on time. It takes any positive number of seconds, fractions such as `2.5` included, and any other value fails the request with a message that names the option. A request past its deadline rejects with the code `timeout` and a message that says it did not finish within its timeout. A secure request never waits for the server to confirm the close of its connection once the answer is whole.

The function `async.timeout(promise, ms)` stops waiting for any promise instead and rejects with the code `timeout`, while the request it waits for goes on until its own deadline. The [networking guide](../network/networking.md#timeouts-cancellation-and-owners) shows the other ways to stop waiting.

```lua
local async = require('async')
local http = require('http')

async.spawn(function()
    local response, failure = http.client.get('https://httpbin.org/delay/5', {timeoutSeconds = 2.5}):await()
    if not response then
        print('No answer within 2.5 seconds: ' .. failure)
        return
    end
    print(response.status)
end)
```

## Errors and stack traces

An error that nobody catches stops the app. It may come from `source/main.lua`, a scene hook, a timer or tween callback, a task of `async.spawn` or `async.run`, or any other engine callback. The engine keeps the first error, writes its report to the log, stops updating and drawing the scenes, and shows the error screen. The screen shows the name and version of the app, the platform and the version of the engine, the message, the file and line, the lines of the script around the error line, and the stack of the failing call, innermost first.

```text
The app stopped with an error
Haylen Island 1.0.0 · macos · Haylen 0.0.1

attempt to index a nil value (local 'enemy')
File "source/scenes/level.lua", line 12

  10  function level:update(dt)
  11      local enemy = self.enemies[1]
> 12      if enemy.health <= 0 then
  13          self:win()
  14      end

Stack
source/scenes/level.lua:12  function <source/scenes/level.lua:10>
```

### Using the error screen

- `C` copies that report to the clipboard, and `R` restarts the app. Both actions are also buttons at the bottom of the screen. A button runs its action once the click or the tap that pressed it lifts over it, so a press that slides away runs nothing, and a browser takes the copy, since it counts the lift of a finger as an input of the person and never its touch. On touch devices the buttons show without their keys.
- The copy button says `Report copied` once the clipboard took the report, and `Copy refused` when the system refused it, with the sentence of the system that says why above the buttons, such as the one of a browser for a page served over plain http from another machine. Pressing it again tries again.
- Gamepads and TV remotes move an outlined focus between the buttons with the directional pad or the arrows of the remote. The south button or the select button of the remote presses the focused one. The focus starts on the restart button.
- A report taller than the screen scrolls with the mouse wheel, a drag of the mouse or a finger, the arrow and page keys, Home and End, and the directional pad up and down.

### Reading the stack

The stack names each function the way Lua does, such as `local 'spawnWave'`, `method 'hit'` or `main chunk`. A function that native code calls, such as a scene hook or the function of a task, shows where it is defined instead, such as `function <source/scenes/level.lua:10>`. The stack of a task of `async.spawn` or `async.run` and of an `ffi` callback comes from Varn and reads the same. A deep stack, such as a runaway recursion, keeps its innermost and outermost calls around one line that says how many levels it skipped, such as `...  140 levels skipped`. A to-be-closed variable that fails while a cancelled task closes shows its error without a stack, because the stack of the task is gone by then.

Chunk names are paths of the package, so every position in a message points at a file of the package.

### Where the report goes

The log receives the report on every platform. In the browser, the page receives the error in `Module.haylen.onError` as `{message, file, line, traceback, frames}`. There `traceback` is the stack as text, and `frames` lists every frame as `{source, line, function, kind}` with the kind `script`, `native` or `main`. The native parts of [plugins](../platform/plugins.md#events-of-the-engine) hear it as the event `appErrorRaised` with its message, position, `traceback` and `frames`, so a crash reporter records it with the stack of the Lua code.

The function [`haylen.reportError(message)`](../lua-api/haylen.md#haylenreporterrormessage) stops the app the same way, with a message of the app and the stack of the code that reported it.

### Failures that go to the caller

Some failures go to the code that asked for the work instead of the error screen.

- A promise that rejects, such as the one of a failed request, of an asset that failed to load or of a job whose function raised, makes `:await()` return `nil` and the error. It stops the app only when nothing awaits or catches it, as [failures nobody hears](#failures-nobody-hears) describes.
- A scene `load` that fails while the scene below stays sends its error to a listener of `sceneLoadFailed` that takes it or to the log, as [`haylen.scene`](../lua-api/scene.md#errors) describes.
- An error in a handler or route of the HTTP servers of Varn's `http` module, in a callback of a WebSocket route or in a callback of `http.client.stream` stops the app with the stack of the handler. The server still answers the request that failed with status `500`, and the WebSocket connection stays open.

Warnings of Lua, such as an error in a `__gc` metamethod or a call of `warn`, go to the log as warnings that start with `Lua warning:`. The calls `warn('@off')` and `warn('@on')` turn them off and on.

### The execution budget

Code that never ends, such as a loop without an exit, would hold the frame thread forever, and a browser page or a window would freeze with it. So an app in development runs its code under an execution budget: each time the platform enters the engine, such as for one frame, the start of the app, an event or the stop of the app, the code of the app may run for `lua.executionBudget` seconds of `haylen.json`, 5 by default. That covers everything the app runs in that call: the start of the app and `source/main.lua`, the modules it requires, scene hooks, `update`, `fixedUpdate` and `render`, timers, tweens, listeners, the callbacks of promises and tasks, hot reload and the code that runs while the app stops.

When the time runs out, the engine stops the app for good. The error screen shows the error with the code `executionBudget`, the file and line that ran when the time ran out, its stack, and the step of the engine it ran in, such as `update`, `render` or `reload`, which the error carries as `callback`. Every instruction of the app raises that error again from then on. So a `pcall`, an `xpcall` or a coroutine of the app catches it only to raise it again at its next instruction, the message handler of an `xpcall` never sees it, and the app cannot reset the budget. No fix resumes the app and it cannot go back from the error screen. Saving a file restarts it, and so do `R` and `run` of a web page. The page and every editor also receive the error, as [where the report goes](#where-the-report-goes) describes.

The Lua state of an app in development has a memory budget too, `lua.memoryBudget` bytes of `haylen.json`, 1 gigabyte by default. Once the state holds that much and a full collection of its garbage cannot make room, the engine stops the app the same way, with the code `memory`. The code that runs at that moment takes up to a quarter of the budget more, until the engine stops it, and an allocation past that fails.

Once the app stops, such as for a restart, the code that stops it runs again, even after the budget ran out: the listeners of `appStopping`, the hooks of the scenes that unload and the `stop` of its autoloads. That code gets its whole time again, and room for a quarter of the memory budget beyond what the state holds, so it can end what the app holds while its memory stays bounded.

```json
{
    "lua": {"executionBudget": 2, "memoryBudget": 268435456}
}
```

The budget counts with a hook of Lua on every coroutine, which reads the clock every few hundred instructions. So code in development runs a little slower than in a shipped app, which has no budget and no hook. The budget belongs to the engine, so `debug.sethook` raises an error in development, where the budget and the [debugger](../tools/debugger.md) hold the hooks of Lua. A native function that runs long finishes before the budget can stop it, and [native work](#native-work-and-its-bounds) explains how the engine bounds it. Lua turns the hooks of a thread off while it runs a `__gc` metamethod. So in development, `setmetatable` and `debug.setmetatable` wrap the `__gc` function of the metatable they set in a function of the engine. That function runs the finalizer in a coroutine of its own, where the budget stops a finalizer that never ends like any other code. So `getmetatable(object).__gc` returns that function in development. A `__gc` function that the app puts into a metatable after the last `setmetatable` with it, or that native code sets, runs without the budget, so finalizers of an app stay short. While the debugger halts the app, the budget waits, and the code gets its whole time again once the app goes on.

An [embedded app](../platform/embedded-apps.md) always runs under a budget, in development or not, with the limits that the options `executionBudget` and `memoryBudget` of `embedded.newRuntime` give, so a loop that never ends stops the embedded app alone. Its time never counts against the budget of the app around it, whose budget waits while the frame of the embedded app runs, and `debug.sethook` raises an error in an embedded app as it does in development.

### Going on after an error

The runtime stays alive on the error screen. In development, saving the fix resumes or restarts the app, as [hot reload](#hot-reload) describes. A browser editor runs it again with the request `run` of its [editor contract](../tools/build.md#the-editor-contract).

An app that can return to a safe screen after an error calls [`haylen.setRecoverable(true)`](../lua-api/haylen.md#haylensetrecoverablerecoverable). Its error screen then offers `Back to the app` next to copying and restarting, also with Escape, the east button and the back button of the platform, and the focus starts on it. Going back publishes `appRecovered` with the error at the start of the next frame, before the app updates again. So its listener first leaves the scene that failed, and the app then runs on with the same Lua state. Every error also publishes `appErrorRaised` at the end of its frame. An app that runs on by itself answers it with `haylen.recover()`, the way the test project of the samples runs every test and lists the ones that failed.

```lua
local events = require('haylen.events')
local haylen = require('haylen')
local scene = require('haylen.scene')

haylen.setRecoverable(true)
events.on('appRecovered', function()
    scene.clear()
    scene.push(require('scenes.menu')())
end)
```

## Hot reload

Hot reload applies the files that you save to the app while it runs, so you see a change without starting the app again. It works while the app runs in development:

- The desktop player of the desktop SDK runs an app in development with `--dev` and the package folder, which it watches itself.
- The command `haylen app run samples/games/tiny-island` runs the app in that player connected to the development server of the run, which pushes every saved file.
- The page of `haylen app run samples/games/tiny-island --target web` runs in development too.

The player checks `haylen.json`, `source/`, `content/` and the `plugin.json` and `source/` of every plugin for changes every half second of real time. It checks on the I/O pool, so frames never wait for the file system, and it ignores everything else in the folder. Every save reaches the app at the start of a frame, also while the error screen shows and while the app is halted, such as an app that pauses while the editor has the focus.

### What a save does

- **A Lua module that the app loaded** reloads in place. Its functions run the new code everywhere, while the state of the app stays, as [`haylen.hotReload`](../lua-api/hot-reload.md#how-a-module-reloads) describes. A module that fails to compile or to run changes nothing and shows its error, while the other changed modules of the save still reload. Saving the fix reloads it. Saving the text that the module runs, such as an undo of the broken save, needs no reload, so the module counts as restored and the error screen goes away as it does after a fix. A module keeps the text it loaded, so a save while its first load runs reloads it like any later save.
- **A file under `content/`** reloads the assets read from it, and the ones that read it beside their own file, such as a model with its buffer and its images, without a restart. The files of one save reload together, so each asset reloads once. Textures, shaders, JSON, fonts, sounds, the models, materials, terrains, tilesets and tile maps of 3D and the language files of `catalog` change in place, so sprites that already use a texture show the new pixels, text lays out again with the new glyphs and the next voice of a sound plays the new samples. Other asset types leave the cache, so the next load reads the new file, and every live asset that went stale gets the event `assetChanged`, as [`haylen.assets`](../lua-api/assets.md#hot-reload-of-assets) describes. The texts of a folder that `localization.loadFolder` loaded rebuild from their changed files, a new language file of that folder joins the catalog, and the themes that `ui.loadTheme` loaded rebuild from their changed files.
- **A removed module** that no code of the app requires leaves the app in place: its names leave `package.loaded`, and what its top level registered without an owner ends with it, so a later `require` of it fails as for a module that never existed. A module that another module, `source/main.lua` or another file of the app that is no module requires, or that the app keeps as an autoload, restarts the app instead.
- **A Lua file that no module loaded yet** changes nothing, because the next `require` reads it. While an error shows, such as one of a module whose first load failed, saving the file resumes the app, so the code that failed requires it again, or restarts the app when the error cannot resume.
- **A change that cannot apply in place** restarts the app with a fresh Lua state, and `source/main.lua` runs again. The log names the reason. A restart works even from an app whose `haylen.json` failed to load, so fixing the file restarts it. These changes restart the app:
  - A changed `haylen.json`, `source/main.lua` or `plugin.json`.
  - A removed module that code of the app requires.
  - A module that now returns another kind of value, or another value that is neither a table nor a function, such as a string.
  - A module whose functions capture two different variables with the same name.
  - A module that called `hotReload.restartOnChange()`.
  - A module that code requires under two names, such as `world` and `world.init`, since each name holds a value of its own.
  - A save that touches more than 32 loaded modules.
  - Every changed module while `lua.reload` of `haylen.json` is `"restart"`.
- **Other files** never count: hidden files, backup files and files under `source/` that are not Lua, unless a [reload handler](#reload-handlers) takes them. So the swap and backup files that editors write change nothing. A file that is still being written waits for the next check, and a change saved while the app restarts reaches the app that starts.

### Resume or restart

The error screen tells how a fix applies.

- An error of code that runs again every frame can resume. Such code is an `update` hook, a timer, a listener, a reload or its `reloaded` hook. Saving the fix reloads the module, and the app runs on from where it stopped, with its state. The screen announces it with `Save a fix to resume the app.`. A resumed app may hold state that the failed frame left half updated, and `R` always gives a clean start.
- An error of a step of the lifecycle stopped that step half way, so saving any file restarts the app. The screen announces it with `Saving a file of the app restarts it.`. Such steps are the start of the app, `source/main.lua`, a scene `load`, `enter`, `exit`, `unload`, `covered` or `uncovered`, an autoload `start` or `stop`, and a task of `async.spawn`, `async.run` or `haylen.spawn` that failed.

### What a reload cannot change

A reload keeps state, but it cannot rewrite code that already runs or that the app built while it ran.

- A coroutine suspended in old code, such as a loop of `haylen.spawn`, runs the old body of its function until it returns. Its calls through tables and the shared variables of the module reach the new code. A scene restarts such loops in its `reloaded` hook.
- An anonymous function created at run time, such as `function() self:fire() end` inside `enter`, keeps its old body. Its calls through `self`, module tables and module variables reach the new code.
- Fields that a constructor sets in `init` keep their old values in existing objects, because `init` does not run again. A renamed field or variable starts from its initial value.
- A value that a module computed from another module when it loaded stays old until the module reloads or computes it again in its `reloaded` hook.
- What runs at the top level of a module without an owner to end it, such as `scene.push` or `async.spawn`, runs again on every reload. So the top level of a module only defines things and registers what belongs to it. Objects that other code connects to belong in `hotReload.keep`.
- Every reload walks the whole Lua heap once to put the new functions in place, so a large app pauses for one longer frame at each save.

State that must survive a restart belongs in [`haylen.storage`](../lua-api/storage.md) or [`haylen.preferences`](../lua-api/preferences.md).

### Reload handlers

A plugin or a script decides how the saved files of a folder or an extension reload, such as the sources of the runtime of another language or the shaders of an effects library, with a handler of hot reload. A handler takes the files of its folder, `source` or `content` of the app or of a plugin or a folder inside one of them, of its extension in all of them, or of its extension in its folder, before the rules above and before the handlers added before it. Hot reload then watches those files, the development server pushes them by the same rules, and the handler answers for each file whether it applied in place, waits for the next load or restarts the app, with the sentence that the report of the save shows. A handler that fails rejects the file with its message until the next save, as a module that does not compile does. The handler leaves when its connection disconnects or its owner ends, and its files go back to the rules above. A plugin of C++ adds one through `HotReloadPlugin::addHandler`, a script through [`hotReload.addHandler`](../lua-api/hot-reload.md#hotreloadaddhandlerrule-fn-options), and a plugin of any language through the registry `haylen.platform.ReloadHandlers` of the [plugin contract](../tools/contract.md).

```cpp
// Compiles a saved script into the runtime of the plugin, whose failure rejects the file until the next save.
class ScriptHandler final : public haylen::platform::HotReloadPlugin::Handler {
  public:
    explicit ScriptHandler(ScriptRuntime& target) : runtime(target) {}

    Result reload(haylen::core::Engine& engine, const std::string& path) override {
        const std::string source = engine.getPackage().readText(path);
        if (runtime.changesTypes(path, source)) {
            return {.change = haylen::platform::HotReloadPlugin::Change::Restart, .reason = "The script changed a type, so the app restarts."};
        }

        runtime.compile(path, source);
        return {.change = haylen::platform::HotReloadPlugin::Change::InPlace, .reason = "The script compiled in place."};
    }

  private:
    ScriptRuntime& runtime;
};

// The plugin adds the handler as it starts, for the lifetime of the plugin.
auto& hotReload = engine.getService<haylen::platform::HotReloadPlugin>();
connection = hotReload.addHandler({.folder = "source/scripts", .extension = ".cs"}, std::make_shared<ScriptHandler>(runtime), getLifetime());
```

### Devices, browsers and editors

Zip packages and shipped apps are never watched. The command `haylen app run <app> --target web` serves the page in development, connected to a development server that pushes every file saved in the app to the open pages, which reload it the same way. The command `app run` in the Debug configuration with the target `android`, `ios-simulator`, `tvos-simulator`, `visionos-simulator`, `ios`, `tvos`, `visionos`, `macos`, `catalyst`, `windows` or `linux` launches the app connected to such a server, so the emulator, the simulators and the devices reload every save too, as the [distribution guide](../tools/distribution.md) describes. A browser editor turns development on with `Module.haylen.development`, sends changed files with the request `edit` of its editor contract and applies them with `applyChanges`, as the [build guide](../tools/build.md#the-editor-contract) describes. The report of every batch names the revision of the package that it brought the app to and its outcome, `applied`, `unchanged`, `rejected`, `partial` or `restart`, and tells for each file whether it applied in place or restarts the app and why, so an editor never restarts the app itself and never guesses from the extension of a file. A save whose modules applied only in part, such as one with a module that does not compile next to modules that reloaded, reports `partial`, and the terminal of `haylen app run` prints what each app rejected, while it leaves out a late report of an earlier revision or of an earlier run of the development server, as the [reload reports](../tools/build.md#reload-reports) describe.

## Native work and its bounds

The [execution budget](#the-execution-budget) stops Lua code, but it cannot stop a native function of the engine while it runs, and the memory budget counts only the memory of the Lua state. So every native function that does work or takes memory in proportion to a number that a script or an asset gives checks that number first, and raises an error that names the limit when the number is too large. A malformed asset fails the same way, before it allocates. These are the limits:

| Kind of work | Limit |
| --- | --- |
| Grids of cells, navigation grids, influence maps and terrains | 16777216 cells |
| Tiled maps, their layers and the maps that `tiled.newMap` builds | 16777216 cells |
| Images, textures and their decoders | 16384 pixels on each side |
| Sounds decoded whole | 134217728 samples, so a longer sound plays as a stream |
| Grid animations of a texture | 65536 frames |
| Voronoi relaxation | 1000 iterations |
| Caves of the cellular automaton | 1000 steps |
| Drunkard walks | 4096 walkers and 67108864 steps |
| Dungeons | 1048576 room attempts and 4096 rooms |
| Wave function collapse | 4096 tiles, 4194304 cells times tiles and 1000 attempts |
| Physics worlds | 64 sub-steps |
| Path predictions | 65536 steps |
| Ropes and fractures | 4096 segments and 1024 pieces |
| Fluids | 1048576 particles and 64 iterations |
| Ray batches, ray fans and bouncing rays | 1048576 rays, 65536 rays and 1024 bounces |
| Bresenham lines and circles | 1048576 cells and a radius of 65536 cells |
| Float buffers, ring buffers, union-finds and shuffle bags | 67108864 floats, 16777216 values, elements and items |
| Chains | 4096 segments |
| Paged collections | 16777216 items |

Lists that a function reads from a table take the length of the table as Lua stores it, never a `__len` metamethod, so a table cannot claim more items than it holds. Noise grids, particles, paths, strokes, meshes, node trees, GUIs and the other systems keep the limits their guides and reference pages describe.

## The garbage collector

Lua frees a value once no script reaches it anymore. The engine runs that work, so no frame pays for all of it at once:

- **In each frame.** A cycle starts once the heap of Lua grew by half since the last cycle, or once the textures, sounds, meshes and other objects of the engine grew by 64 MB or by half, whichever is more. Lua counts a texture as a few bytes, however large its picture is, so the engine counts those bytes for it. A cycle then runs a little at the end of each frame, after the GPU took the frame, for 0.5 to 2 milliseconds by the time that the frame has left. It takes up to 4 milliseconds as the heap comes close to twice what the last cycle left.
- **At a change of scenes.** All of it runs at once when the scenes that leave unloaded. An effect that covers the screen hides it, and the memory of the old scene is free before the next one loads.
- **When memory runs short.** All of it runs at once before the event `appLowMemory`, so the assets that only dead values held leave too.

An iPad of the sixth generation shows what the steps give. A script holds a number of megabytes in small tables, throws 1000 tables away in each of 400 frames and replaces a few of those it holds. Each cell gives the longest work of Lua in a frame and the largest heap:

| Held by the script | Steps of the engine | Generational mode | Incremental mode alone |
| --- | --- | --- | --- |
| 5 MB | 3.0 ms, 13 MB | 9.7 ms, 16 MB | 2.3 ms, 21 MB |
| 20 MB | 4.5 ms, 39 MB | 21.7 ms, 41 MB | 6.3 ms, 61 MB |
| 60 MB | 11.8 ms, 99 MB | 51.6 ms, 99 MB | 0.5 ms, 125 MB, since no cycle ended |

The test keeps all its values in one list, which Lua reads in one piece, so the largest list of an app sets the longest step. All the work at once takes 3.6 milliseconds there for 10 MB and 13.8 for 50 MB, which fits behind a covered screen and never into a frame of play.

The function `collectgarbage` of Lua still works. `collectgarbage()` frees everything at once, such as after a level that an app builds without a change of scenes. `collectgarbage('stop')` turns every collection off, those of the engine too, until `collectgarbage('restart')`. `collectgarbage('count')` and the `memory` statistics of `debug.stats()` show how much Lua holds.

An app that wants to decide all of it sets `lua.collector` of `haylen.json` to `"app"`. The engine then never touches the collector, and Lua works in its incremental mode until the app picks another with `collectgarbage('incremental')`, `collectgarbage('generational')` or `collectgarbage('param', name, value)`. The generational mode suits a tool more than a game: each of its small collections runs in one piece, and a value that lived through two of them stays until a large one.

The moment at which a value leaves is never the same on two machines. Listeners, timers and tasks whose owner is a table end when the collector frees that table, so an app that must behave the same everywhere, such as a [game with rollback](../network/architecture.md#deterministic-lua), ends them itself with `disconnect`, `cancel` or the end of a scene.

## Performance

Scripts run on the frame thread, so the Lua work spent on each item decides how many items an app can move every frame. A call from Lua into the engine costs far more than plain Lua arithmetic. A table that C++ reads field by field costs more still. So the fast paths avoid both for every item and let C++ do the work for each item.

- **Native properties.** [`haylen.tween`](../lua-api/tween.md#native-properties) animates the number, `Vec2` and `Color` properties of engine objects in C++, without running Lua every frame. Examples are the position of a sprite, the zoom of a camera and the transform of a UI node.
- **Numbers over values.** A number field such as `sprite.x` reads and writes a float, while `sprite.position` creates a new `Vec2` for every read. Hot loops read numbers.
- **Float buffers.** A float buffer of [`haylen.collections`](../lua-api/collections.md#float-buffers) holds numbers that Lua and C++ share without copying. The expression `buffer[index]` reads and writes one value, and `buffer:set(first, list)` copies a whole Lua array in one call.
- **Bulk APIs.** These calls handle many objects at once. `graphics2d.drawBatch(texture, buffer, layout)` draws the sprites that a buffer holds without a table for each one. `SpriteBatch2D:resize` fills a large batch in one call, and `SpriteBatch2D:writeFields` moves every sprite of a batch from a buffer. `world:readTransforms` and `world:writeTransforms` of [`haylen.physics2d`](../lua-api/physics2d.md) move the transforms of many bodies, those of [`haylen.physics3d`](../lua-api/physics3d.md) do it for the bodies of a list that the engine reads in place, and `emitter:readPositions` of [`haylen.particles2d`](../lua-api/particles2d.md) and [`haylen.particles3d`](../lua-api/particles3d.md) reads every particle.
- **Garbage.** The engine frees what no script reaches in small steps at the end of each frame, as [the garbage collector](#the-garbage-collector) describes. Hot paths that create nothing, through pools, buffers and bulk APIs, give it nothing to do.
- **Measure.** The functions `debug.profile` and `debug.beginScope` of [`haylen.debug`](../lua-api/debug.md) time a piece of script, and `debug.stats()` counts objects and memory. While the app runs, the compact statistics show the frame time, the draw calls and the counts that the app picks.

This example keeps the math in plain Lua arrays, copies them into the shared buffer once, and moves every sprite with one call.

```lua
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local count = 50000
local positions, speeds = {}, {}
for index = 1, count do
    positions[index * 2 - 1], positions[index * 2] = math.random(0, 1920), math.random(0, 1080)
    speeds[index] = math.random(40, 120)
end
local buffer = collections.newFloatBuffer(count * 2)
local fields = {'x', 'y'}
local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:resize(count, {width = 3, height = 3, color = '#FFB0E0FF'})

scene.push({
    update = function(self, dt)
        for index = 1, count do
            local slot = index * 2
            positions[slot] = (positions[slot] + speeds[index] * dt) % 1080
        end
        buffer:set(1, positions)
        batch:writeFields(buffer, fields)
    end,
    render = function(self)
        graphics2d.beginScreen()
        batch:draw()
    end,
})
```

### The cost of each way

The command `haylen engine bench --suite lua` runs the Lua sprite benchmark `engine/lua/bench/script-benchmark` on the headless platform. Every sprite falls and bounces off the edges of the screen, and the benchmark times Lua moving and drawing them in five ways.

| Mode | How it moves and draws the sprites |
| --- | --- |
| `tables` | One table for each sprite, and the list drawn with `graphics2d.drawBatch(texture, sprites)`. |
| `calls` | The same tables, each drawn with its own `graphics2d.draw(texture, x, y, sprite)`. |
| `buffer` | The positions in a float buffer, written one value at a time with `buffer[index]`, and the buffer drawn. |
| `bulk` | The positions in a plain Lua array, copied into the buffer with one `buffer:set(1, positions)`, and the buffer drawn. |
| `batch` | The update of `bulk`, and a sprite batch moved with `batch:writeFields`. |

The package prints each mode as three rows, its update, its draw and its whole frame, through the table that every benchmark prints, with the average and the percentiles of its frames that the [benchmarks guide](../tools/benchmarks.md#what-the-numbers-mean) explains. These are the average CPU milliseconds of one frame on an Apple M5 Pro in Release. The draw column is the recording of the draw calls, including the conversion of the sprites on worker threads, and the frame column covers the whole frame of the engine.

| Sprites | Mode | Update | Draw | Frame |
| --- | --- | --- | --- | --- |
| 10,000 | `tables` | 0.38 | 0.85 | 1.25 |
| 10,000 | `calls` | 0.39 | 2.35 | 2.84 |
| 10,000 | `buffer` | 1.36 | 0.09 | 1.47 |
| 10,000 | `bulk` | 0.42 | 0.08 | 0.50 |
| 10,000 | `batch` | 0.42 | 0.08 | 0.52 |
| 100,000 | `tables` | 3.62 | 8.84 | 12.51 |
| 100,000 | `calls` | 3.75 | 23.80 | 28.25 |
| 100,000 | `buffer` | 13.59 | 1.25 | 14.90 |
| 100,000 | `bulk` | 4.20 | 1.29 | 5.53 |
| 100,000 | `batch` | 4.21 | 1.30 | 5.56 |
| 1,000,000 | `tables` | 37.14 | 86.32 | 123.53 |
| 1,000,000 | `calls` | 36.68 | 238.05 | 281.34 |
| 1,000,000 | `buffer` | 134.54 | 8.13 | 142.74 |
| 1,000,000 | `bulk` | 41.44 | 8.19 | 49.71 |
| 1,000,000 | `batch` | 41.01 | 10.85 | 51.92 |

What the numbers show:

- Plain Lua arithmetic on tables is the fastest way to update. But reading a table for every sprite makes the draw about ten times slower than reading a buffer.
- A `graphics2d.draw` call for every sprite costs about a quarter of a microsecond, almost three times the cost of the same tables in one `drawBatch`.
- The engine reads an option table in one pass over the keys it holds. So a table costs in proportion to its keys, not to the options that a function knows. Pass only the keys that differ from the defaults.
- Every `buffer[index]` access is a call into the engine of about 25 nanoseconds, against a few nanoseconds for an array. So a loop that touches every value through the buffer spends three times longer updating.
- Doing the math in plain Lua arrays and handing them over with one `buffer:set` combines both strengths. A frame of 100,000 moving sprites then costs about 5.5 milliseconds, less than half of what tables cost.

Keep `buffer[index]` for values that C++ fills, such as the transforms that `world:readTransforms` writes, where Lua reads only a few of them.

Events follow the same rule. After the sprites, the benchmark drops a pile of 4000 boxes twice, once hearing every hit through the `hit` event of the world, which calls into Lua for each hit, and once reading the hits of each step with one `world:readHits(list)` into tables that the list keeps, and it prints the milliseconds of a step with its hits in each way, with the hits that Lua saw. A step with hundreds of events reads them in one call, as the [physics guide](../2d/physics.md#reading-events-in-one-call) shows.

## Extending the engine from C++

A C++ project can add Lua modules of its own, backed by a plugin of its own, while the app itself stays in Lua. The public binding toolkit in `engine/lua/include/haylen/lua/`, which the target `haylen::lua` gives, is the same one that every built-in module uses, and everything in it lives in the namespace `haylen::lua`. A failed protected call throws `core::AppError` of `haylen/core/AppError.hpp`, with the message, the script position and the frames of the stack.

| Header | What it gives |
| --- | --- |
| `Stack.hpp` | `Stack::push`, `Stack::read` and `Stack::is`, which move C++ values on and off the Lua stack through their converters, and `Stack::readInto`, which reads a list into a `std::vector` that the caller keeps, so a list read every frame allocates nothing once it has grown. |
| `Userdata.hpp` | `Userdata::check`, `Userdata::checkShared`, `Userdata::test` and `Userdata::emplace` for bound objects, `Userdata::equal` for an `__eq` that compares the bound objects, and `Userdata::pushField`, `Userdata::setField` and `Userdata::pushFunction`, which store Lua callbacks on userdata. |
| `Type.hpp` | The trait `Type<T>`, which binds a C++ type as userdata. |
| `TypeTable.hpp` | The metatables of the bound types of a state. The engine opens it in the state of an app, and a state that you create yourself calls `TypeTable::open` before it binds or reads a type. |
| `Converter.hpp` | The trait `Converter<T>`, with the conversions of scalars, strings, optionals, vectors and bound types, and of every enum that has a specialization of the trait `core::EnumNames<T>` of `haylen/core/EnumNames.hpp`. Every engine enum has one such specialization in the header that declares it, which derives the lookup `core::EnumTable` and lists the names, and the file parsers and C++ apps read the same names through `core::EnumNames<T>::fromName` and `name`. |
| `Options.hpp` | `Options`, the reader of an option table: its constructor raises `Unknown option "<key>".` for a key that none of its lists of names holds, `Options::read` reads one field into its target, `Options::push` pushes a field that the binding keeps on the stack, such as the `owner` that the owners of the bindings read through it, `Options::find` gives no reader for an argument that is none or nil, and `Options::unchecked` reads a table whose names another reader of the same table checks, or a table that holds more than options, such as an object of the app. An option that holds a list reads into the storage of its `std::vector`. |
| `ValueCheck.hpp` | `ValueCheck`, the checks of the converters. A value at a positive index is an argument, whose problem is the short argument error of Lua, and a value at a negative index is one that native code pushed, whose problem is a `ValueError`. A reader of nested values reads each one inside `ValueCheck::inField` or `ValueCheck::inItem`, so the error names the whole path. |
| `ValueError.hpp` | `ValueError`, the error of a pushed value, whose text is a sentence with the path of the field, the wrong value and the values that it takes, such as `The field "suggestions[1].kind" is invalid: unknown value 'shape'. It takes "keyword", "function" or "variable".` |
| `Table.hpp` | `Table::checkFields` for option tables whose unknown keys are errors, and `Table::readFields` with `Table::readValue`, which read an option table in one pass over the keys it holds, for options read on every draw. |
| `Binding.hpp` | `Binding::preload`, which adds a module to the Varn runtime of the engine, `Binding::newModule`, and the wrappers `Binding::native`, `Binding::function` and `Binding::method`. |
| `ClassBuilder.hpp` | `ClassBuilder`, which builds metatables with methods and properties. |
| `ClassTable.hpp` | `ClassTable`, the part of `ClassBuilder` that is the same for every type, which finds the members of an object by their names. |
| `ClassExtension.hpp` | `ClassExtension`, which adds methods to a type that another module bound, as the 3D graphics add `tree:raycast` to the trees of the 3D nodes. |
| `HandleList.hpp` | `HandleList<Handle, Check>`, an ordered list of native handles that reads like a Lua array and that a bulk call reads in place with `HandleList::read`, so the call walks no Lua table. The object that makes a list with `HandleList::push` owns it, and `Check` refuses every value that is not a handle of that owner, as the `BodyList3D` of `world:newBodyList` and the `InstanceList3D` of `world:newInstanceList` do. |
| `Runtime.hpp` | `Runtime::getEngine(L)`, which reaches the engine from a binding, `Runtime::getMainThread` for callbacks that outlive their coroutine, `Runtime::protectedCall`, `Runtime::protectedRun`, `Runtime::runChunk`, `Runtime::runReporting`, `Runtime::reportError` and `Runtime::captureError`. |
| `Reference.hpp` | `Reference`, which keeps a Lua value alive from C++. |
| `JsonConverter.hpp` | `JsonConverter::push` and `JsonConverter::read`, which move JSON between C++ and Lua tables. |
| `GuiAnchorConverter.hpp` | `GuiAnchorConverter::record<T>`, which a binding calls on the metatable of a type that derives from `ui::GuiAnchor` so `gui:anchorTo` takes its values, and `GuiAnchorConverter::check`, which reads such a value as a `std::shared_ptr<ui::GuiAnchor>`. |
| `ObjectEvents.hpp` | `ObjectEvents`, the events of a bound object, which its method `on(event, listener, options)` connects to with `ObjectEvents::connect`, with the owner of each listener and the one sentence for an event the object lacks, and which its binding calls with `ObjectEvents::dispatch`. |
| `Promise.hpp` | `Promise`, a result that a Lua task awaits and that native code settles later, from any thread, with `Promise::isSettled`, and `Promise::isPromise`, which recognizes any Varn promise on the stack. |
| `AsyncJob.hpp` | `AsyncJob::run`, the body of an asynchronous function whose work is one job: it runs the work on the task pool, pushes the promise of its result and ties the promise to the `owner` and the `cancel` of the options. |
| `TypeConverter.hpp` | The bindings of the engine types that know no dimension, such as `math::Vec2`, `math::Rect2D`, `math::Color` and `graphics::Texture`, so bindings take and return them, with the readers of text styles, gradients and texture options. |
| `2d/TypeConverter2D.hpp` | The bindings of the types of 2D, such as `graphics2d::Sprite2D`, `graphics2d::Camera2D` and `animation2d::SpriteAnimator2D`, with `TypeConverter2D::readDrawOrder`, `readSpriteInstance` and the option fields that the draws of 2D share. |
| `VariantConverter.hpp` | `VariantConverter`, which moves the values of the [type registry](types.md) between C++ and Lua. |
| `TypeObjects.hpp`, `RegisteredObjects.hpp` | `TypeObjects::push`, which shows an object of a registered type to scripts without a binding of its own, and `RegisteredObjects`, which joins a registered type to the userdata of its binding: `RegisteredObjects::add<T>` in the `install` of the binding lets a script hand its own object to a plugin and get the same object back, for a type that the userdata holds by value or that derives from `std::enable_shared_from_this`. |
| `NativeProperty.hpp` | `NativeProperty`, a field of a bound type that tweens animate without running Lua, which `ClassBuilder` records for every number, vector, rotation and color field. |
| `CodedError.hpp` | `CodedError`, which a binding throws for a failure with a code, so Lua gets the table `{code, message, data}`. |
| `Cancellation.hpp` | `Cancellation::check` and `Cancellation::tie`, which take the `owner` and the `cancel` of an asynchronous call. |
| `Bytes.hpp` | `Bytes`, a Lua string that crosses the bridge as a byte buffer. |
| `SnapshotSubjects.hpp` | `SnapshotSubjects`, where a binding adds the objects that `snapshots.add` takes. |
| `3d/RayWorlds3D.hpp` | `RayWorlds3D::add`, which lets the arcs of `haylen.navigation3d` meet a [world of a plugin](extending.md#a-world-that-arcs-meet). |
| `3d/PostEffects3D.hpp`, `3d/RenderParts3D.hpp` | `PostEffects3D::add` and `RenderParts3D::add`, which let `addPostEffect` and `world:add` take an effect or a part of a plugin. |
| `ModulesClient.hpp`, `SearchersClient.hpp`, `AutoloadsClient.hpp`, `ServicesClient.hpp` | The clients of the services of the Lua layer, through which plugins of any language add [modules](#a-module-of-a-plugin-of-any-language), [searchers](#searchers-of-modules), [autoloads](#autoloads-of-plugins) and [services](#services-for-scripts) for scripts. |
| `AppModules.hpp` | `AppModules`, whose `getEntries` the program of an app defines with the Lua modules of the optional built-in plugins that it links. |
| `Application.hpp` | `Application`, the application that runs `source/main.lua`. |
| `Module.hpp` | `Module`, the interface of a Lua module, which installs its `haylen.<module>` modules into the Lua state. |
| `Modules.hpp` | `Modules`, which keeps the modules of the app in the order they install and finds them by type. |
| `ScriptPlugin.hpp` | `ScriptPlugin`, the engine plugin that runs the Lua of an app, with `ScriptPlugin::addModule`, `ScriptPlugin::getModule`, `ScriptPlugin::getState` and `ScriptPlugin::getRuntime`. |
| `modules/AssetsModule.hpp` | `modules::AssetsModule`, the module of `haylen.assets`, whose `addPusher<T>` tells how the assets of a type that a plugin adds reach Lua, for the value `T` that the typed loads of the type hand out. |
| `modules/Physics2DModule.hpp` and the other modules of optional plugins | The classes of the Lua modules of the [optional built-in plugins](plugins.md#optional-built-in-plugins), such as `modules::Physics2DModule` and `modules::Graphics3DModule`, which the list of `AppModules::getEntries` of a program names. |

### A module of your own

A plugin of the engine knows nothing of Lua, so a project gives its plugin a Lua module of its own: a class that derives from `haylen::lua::Module` of `haylen/lua/Module.hpp`. This is the way of C++ code that links the Lua layer and binds with the C API of Lua and the toolkit, such as an application or a project that compiles the engine. A plugin that reaches the engine only through the plugin contract, such as a plugin of C or a prebuilt binary, which links no Lua, adds its module through [the registry of the contract](#a-module-of-a-plugin-of-any-language) instead, and a plugin written in Lua through its [plugin file](../platform/plugins.md#the-plugin-file). The module names itself with `getName`, names the plugin whose subsystem it gives to scripts with `getPlugin`, or `haylen.lua` when it needs no plugin besides the Lua layer, and registers its Lua modules in `install` with `Binding::preload`. The script plugin installs a module only when the plugin set of the engine holds its plugin. Otherwise `require` of the module raises `The Lua module "<name>" needs the plugin "<plugin>", which this app leaves out. Take "<plugin>" out of "engine.remove" in "haylen.json", or add the plugin in the application.`, so an app that removes a plugin of the engine in `engine.remove` loses its Lua module with it, as does a program that leaves an optional built-in plugin out. Then `require` builds the module table the first time a script asks for it. `Binding::preload` adds the module to the Varn runtime of the engine with `varn::runtime::Runtime::addModule`. A name that a module of Varn, such as `json`, or another module of the engine already has raises `std::runtime_error` with `The Lua module "<name>" cannot be added, because a built-in module, such as "json", or another module of the engine already has its name. Give the module another name.`, which the error screen shows. The application adds the module to the `lua::ScriptPlugin` with `ScriptPlugin::addModule`, which installs it at once in a Lua state that already runs.

This complete source file adds an `app.score` module to a Lua app. Like the built-in modules, the module keeps its Lua entry points as private static methods, and the plugin keeps the state that the module reaches through the engine as the service that its class names in `kService`, as the [plugins guide](plugins.md) describes.

```cpp
#include <algorithm>
#include <memory>
#include <string_view>

#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Module.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"

namespace app {

// Keeps the best score of the session.
class ScorePlugin final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "app.score.Score";

    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("app.score");
        definition.setName("Score");
        definition.provide(*this);
    }

    int submit(int points) {
        best = std::max(best, points);
        return best;
    }

    [[nodiscard]] int getBest() const noexcept {
        return best;
    }

  private:
    int best = 0;
};

// Exposes the score plugin to Lua as `app.score`.
class ScoreModule final : public haylen::lua::Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "app.score";
    }

    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "app.score";
    }

    void install(haylen::core::Engine&, lua_State* L) override {
        haylen::lua::Binding::preload(L, "app.score", &haylen::lua::Binding::native<&open>);
    }

  private:
    static ScorePlugin& getPlugin(lua_State* L) {
        return haylen::lua::Runtime::getEngine(L).getService<ScorePlugin>();
    }

    static int luaSubmit(lua_State* L) {
        haylen::lua::Stack::push(L, getPlugin(L).submit(haylen::lua::Stack::read<int>(L, 1)));
        return 1;
    }

    static int luaBest(lua_State* L) {
        haylen::lua::Stack::push(L, getPlugin(L).getBest());
        return 1;
    }

    static int open(lua_State* L) {
        const luaL_Reg functions[] = {
            {"submit", &haylen::lua::Binding::native<&luaSubmit>},
            {"best", &haylen::lua::Binding::native<&luaBest>},
            {nullptr, nullptr},
        };
        haylen::lua::Binding::newModule(L, functions);
        return 1;
    }
};

// Adds the plugins of the Lua layer, with the Lua parts of the plugins of the app, and the plugin of the score, then runs `source/main.lua` exactly like an app written only in Lua.
class App final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override {
        script.configurePlugins(set);
        set.add(std::make_unique<ScorePlugin>());
    }

    void start(haylen::core::Engine& engine) override {
        engine.getService<haylen::lua::ScriptPlugin>().addModule(std::make_unique<ScoreModule>());
        script.start(engine);
    }

  private:
    haylen::lua::Application script;
};

} // namespace app

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<app::App>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}
```

The one call `lua::Application::configurePlugins` adds every plugin that running Lua needs: the script plugin, the tools of development and the Lua part of every plugin of the app that has a [plugin file](../platform/plugins.md#the-plugin-file). So an application that runs Lua delegates to it and never adds those plugins itself.

Scripts use the module like any other.

```lua
local score = require('app.score')

score.submit(120)
print('The best score is ' .. score.best() .. '.')
```

The `haylen.json` of the app names it a C++ app that runs Lua, so every backend of the tooling links the Lua layer into it:

```json
{
    "kind": "cpp",
    "cpp": {"sources": ["src"], "lua": true}
}
```

A CMake project of its own builds it with `haylen_add_app` and the options `CPP`, which says that its sources define `haylen::core::Application::create()`, and `WITH_LUA`, which links the Lua layer.

```cmake
haylen_add_app(my-app CPP WITH_LUA
  SOURCES src/App.cpp
  PLUGINS
  CONTENT "${CMAKE_CURRENT_BINARY_DIR}/package"
)
```

The template `Binding::native<&f>` wraps a function that takes the Lua state. A C++ exception thrown inside it, such as the `std::logic_error` of a missing plugin, becomes a Lua error with the same message and the file and line of the script that called. So a function reports a failure with an exception, `throw std::invalid_argument("The points go from 0 to 100.");`, and never raises the error of Lua itself. Every function that you hand to Lua takes this wrapper, the `open` of a module too. The one exception is a function that waits, which calls `lua_callk`, `lua_pcallk` or `lua_yieldk`: a wait leaves the function without running the end of the wrapper, so it keeps `Binding::guarded` around the parts that may throw and makes the call that waits outside of it. The template `Binding::function<&f>` goes one step further: it converts the parameters and the result of a plain C++ function or static method. So `static int clampScore(int points)` is exposed with `&haylen::lua::Binding::function<&clampScore>`.

### A type of your own

A C++ type becomes a Lua type with two things. A specialization of `Type<T>` names its metatable in its constant `kName` and says whether Lua holds the value itself or a `std::shared_ptr` to it. A value that scripts make by the thousands, such as a vector, also says `static constexpr bool kPlain = true`, whose userdata take a third less memory and keep no field of `Userdata::setField`. A `ClassBuilder` fills the metatable in the `install` of a module. Two members of one type with the same name stop the app as it starts, with an error that names the type and the name, so no member hides another.

The metatable is protected like the ones of the engine, so `getmetatable` returns the type name and Lua code never reaches the finalizer. It also keeps the getters and setters of the properties, so the [inspector](../lua-api/debug.md#inspector) lists and edits the properties of every bound type, those of plugins too. A binding that creates a userdata metatable of its own does it with `Userdata::newMetatable`, which protects it the same way.

A type whose storage frees nothing as it goes, such as a struct of numbers held by value, gets no finalizer. The collector then drops its userdata as cheaply as a table, so a small type that scripts make many times in each frame is best kept that way. A type that holds a `std::shared_ptr`, a string or a list gets one, which frees what it holds.

```cpp
namespace app {

struct Wallet {
    int coins = 0;

    void add(int amount) {
        coins += amount;
    }
};

} // namespace app

namespace haylen::lua {

template <> struct Type<app::Wallet> {
    static constexpr const char* kName = "app.Wallet";
    using Storage = app::Wallet;
};

} // namespace haylen::lua

namespace app {

class EconomyModule final : public haylen::lua::Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "app.economy";
    }

    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }

    void install(haylen::core::Engine&, lua_State* L) override {
        haylen::lua::ClassBuilder<Wallet>(L).method<&Wallet::add>("add").field<&Wallet::coins>("coins").install();
        haylen::lua::Binding::preload(L, "app.economy", &haylen::lua::Binding::native<&open>);
    }

  private:
    static int newWallet(lua_State* L) {
        haylen::lua::Userdata::emplace<Wallet>(L);
        return 1;
    }

    static int open(lua_State* L) {
        const luaL_Reg functions[] = {
            {"newWallet", &haylen::lua::Binding::native<&newWallet>},
            {nullptr, nullptr},
        };
        haylen::lua::Binding::newModule(L, functions);
        return 1;
    }
};

} // namespace app
```

Once the application adds `EconomyModule` the way it adds `ScoreModule`, scripts create wallets and use their methods and fields.

A field that takes only some values is bound with `checkedField<&Wallet::coins, &Wallet::checkCoins>("coins")` instead. The check is a static function that receives the new value and throws `std::invalid_argument` with a sentence that says what the field takes, and it runs both when a script sets the field and when a tween writes it.

```lua
local wallet = require('app.economy').newWallet()
wallet:add(5)
print('The wallet holds ' .. wallet.coins .. ' coins.')
```

A binding throws a C++ exception when it fails, whose sentence Lua gets as the error. When apps need to tell the failure from others, it throws a `lua::CodedError` with a code, a sentence and optional JSON data instead, and the script gets the table `{code, message, data}`, which `tostring` reads as its message.

```cpp
throw haylen::lua::CodedError("empty", "The wallet holds no coins.", {{"coins", 0}});
```

Reading a member that the type does not have raises `The type "app.Wallet" has no member "<name>".`. Assigning one without a setter raises `The type "app.Wallet" has no writable property "<name>".`. A module that `Binding::preload` adds refuses the names it does not have the same way, with `The module "<module>" has no member "<name>".`, and so does the module that `require('<id>')` of a plugin of the app returns, with `The plugin "<id>" has no member "<name>".`. Each of these errors ends with the closest name, such as `Did you mean "coins"?`, when one is close.

### A function that finishes later

A binding that finishes later returns a `lua::Promise`. The binding creates it, pushes it as its result and settles it once with one of these methods.

| Method | What the waiting task gets |
| --- | --- |
| `resolve` | A JSON value, which arrives in Lua as plain tables. |
| `resolveWith` | The one value that a function pushes on the frame thread. |
| `reject` | A `lua::Promise::Failure` with its `code`, its `message` and its JSON `data`, which `:await()` returns as `nil`, the message and the table `{code = code, message = message, data = data}`, or a message alone, which `:await()` returns as its second value. It stops the app when nothing awaits or catches the promise. |
| `rejectHandled` | The same, for a failure that reaches the app another way or that the app asked for, such as a cancellation with the code `cancelled`. It never stops the app. |

The promise may be settled from a worker thread. The table of a failure lives in the Lua state, so a rejection settles the promise once the frame thread built its table. The waiting task resumes on the frame thread, in a later poll of the event loop of Varn. A JSON value that Lua cannot hold, which is binary JSON or JSON nested more than 128 levels deep, rejects the promise with the reason instead, so its tasks still resume.

A function whose name ends in `Async` takes an `owner` and a `cancel` in its options, and its binding calls `promise.tie(L, optionsIndex, "module.functionAsync", stop)` before the work starts. When the owner ends or the cancellation is cancelled first, the function `stop` stops the work, if the work can stop, and the promise rejects with the code `cancelled` and the message `The call "module.functionAsync" was cancelled.`, which never stops the app. A promise that settled first ignores them.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"

namespace app {

// Binds `app.text`, whose `countWords` counts the words of a text on a worker thread and returns a promise for the count.
class TextBinding final {
  public:
    static int countWords(lua_State* L) {
        std::string text = luaL_checkstring(L, 1);
        haylen::core::Engine& engine = haylen::lua::Runtime::getEngine(L);
        const haylen::lua::Promise promise(engine);
        engine.getJobs().schedule([promise, text = std::move(text)] {
            int words = 0;
            bool inWord = false;
            for (const char character : text) {
                const bool letter = character != ' ' && character != '\n';
                words += letter && !inWord ? 1 : 0;
                inWord = letter;
            }
            promise.resolve(words);
        });
        promise.push(L);
        return 1;
    }
};

} // namespace app
```

```lua
local async = require('async')
local text = require('app.text')

async.spawn(function()
    print(text.countWords('one small island'):await())
end)
```

### A module of a plugin of any language

A plugin of any language, C, C++ or another language that calls C, adds a Lua module through the registry `haylen.lua.Modules` of the plugin contract, which the Lua layer provides in every app that runs Lua. The module is an object that implements the interface `Module` of the contract, and `add` takes it with a name and an owner, whose end removes it. A module gives either Lua source or objects:

- A module of source returns its text from `getSource`. The Lua layer compiles it as soon as it is added, so a mistake fails the call of `add`, and runs it the first time a script requires the name, with the name as its argument, as a file of `source/` runs.
- A module of objects returns an empty source and lists named objects with `getFieldCount` and `getField`. Each object is a `HaylenInstance` of a type that the plugin registered through `haylen.core.Types`, and the first `require` of the name builds a table of them.

A name is taken once: no module of the engine, of Varn or of another plugin may share it, and the prefix `haylen.` belongs to the engine. A module that leaves takes its name out of the Lua state, so a later `require` of it fails, while a script keeps the value that it already required.

A plugin that gives scripts its own version of a module of the engine, such as a `haylen.ui` of a UI of its own, says so with `replace` instead of `add`. The name must be the name of a module of the engine, also one that `require` refuses because the app [leaves its plugin out](plugins.md#removing-and-choosing-plugins), such as `haylen.graphics3d` of a renderer that takes the place of the one of the engine. A script that required the module before keeps it, the next `require` of the name gets the module of the plugin, and the end of the owner of the replacement gives the name back to what it had before.

The source of a replacement receives a second argument after its name, a function that takes nothing and returns the module that the replacement stands in front of. The first call builds that module, so a replacement that never calls it never loads it. For a module whose plugin the app leaves out, the call raises an error with the name of that plugin. So a plugin changes one function and leaves the rest as it is:

```lua
local name, inner = ...
local audio = inner()
local Louder = {}

function Louder.setBusVolume(bus, volume)
    audio.setBusVolume(bus, math.min(volume * 1.2, 1))
end

return setmetatable(Louder, {__index = audio})
```

Several plugins replace one module. Each one stands in front of the ones that replaced it before, so the order is the order in which the plugins start, which is the order of `haylen.json`, and the module of the last one is the one that `require` returns. A replacement that leaves from between hands what it stood in front of to the next one, and the next `require` builds the modules above it again. A module of objects receives nothing, so a plugin that keeps the rest of a module gives its source and adds its objects as a module of its own, which that source requires.

A module of C++ replaces a module of the engine the same way: its `isReplacement` returns `true`, it takes the name of the module it replaces, its `install` calls `lua::Binding::replace` instead of `lua::Binding::preload`, and its opener finds the function that returns the module under it as its second argument. A replacement whose plugin the app leaves out keeps the module of the engine.

```cpp
class MapsModule final : public haylen::lua::ModuleProvider {
  public:
    std::string_view getSource() noexcept override {
        return "local name = ... return {describe = function() return name .. ' shows maps' end}";
    }
    std::uint32_t getFieldCount() noexcept override {
        return 0;
    }
    haylen::lua::ModuleClient::Field getField(std::uint32_t) override {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The module of maps has no objects.");
    }
};

const HaylenHandle added = modules.add("maps", mapsModule.getClient(), owner);
```

### Searchers of modules

A plugin that keeps Lua modules of its own somewhere else, such as scripts that it downloads or a store of levels, finds them through the registry `haylen.lua.Searchers` of the plugin contract. The searcher is an object that implements the interface `Searcher`, whose `find` returns the Lua source of the module of a name, or an empty text when the searcher has no module of that name. The Lua layer asks the searchers after the modules of the engine, of the package and of `haylen.lua.Modules`, in the order they were added, and the first source compiles as text and runs as a file of `source/` runs. A name that no searcher knows adds the line `no searcher of a plugin has the module` to the error of `require`, and the end of the owner of a searcher removes it.

```cpp
class LevelSearcher final : public haylen::lua::SearcherProvider {
  public:
    std::string_view find(std::string_view name) noexcept override {
        return name == "levels.forest" ? std::string_view("return {trees = 40}") : std::string_view();
    }
};

const HaylenHandle added = searchers.add(levelSearcher.getClient(), owner);
```

```lua
local forest = require('levels.forest')
print(forest.trees)
```

### Autoloads of plugins

A plugin adds an autoload, an app-wide module that lives as long as the app and receives the lifecycle callbacks, through the registry `haylen.lua.Autoloads` of the plugin contract. The autoload is an object that implements the interface `Autoload`, whose `getModule` returns the name of the Lua module that `require` loads, such as a module of the plugin. An autoload that a plugin adds before the app starts loads before the autoloads of `lua.autoloads` of `haylen.json`, and one that it adds while the app runs loads at once. It takes the name that [`haylen.autoload`](../lua-api/haylen.md#haylenautoloadname-module) gives its module, so `analytics-hub` is `haylen.autoloads.analyticsHub`. The end of its owner calls the `stop` of its table, takes it out of `haylen.autoloads` and ends what the table owns.

```cpp
class AnalyticsAutoload final : public haylen::lua::AutoloadProvider {
  public:
    std::string_view getModule() noexcept override {
        return "analytics-hub";
    }
};

const HaylenHandle added = autoloads.add(analyticsAutoload.getClient(), owner);
```

### Objects of registered types

Scripts reach every object of a type of the type registry without a binding of its own, such as the objects of a module of objects. Such an object is a userdata of its type, whose properties a script reads and writes by their names and whose methods it calls with `:`, while every value crosses through the kinds of the type registry. The type checks whether each object is still usable before each access, so a script that keeps an object after its plugin let go of it gets an error with the name of the type instead of reaching freed memory, and only a type that tells when its objects stop being usable hands them to scripts. A value of a property or an event that refers to an object of a type without a binding of its own, such as a type of a plugin of C++, reaches scripts as a table of the properties of the object, since such a value only reads it.

```lua
local maps = require('maps')
maps.view.zoom = 2
local zoom = maps.view:zoomBy(1.5)
print(maps.view)
```

### Services for scripts

A plugin of any language publishes an object of a registered type for scripts through the registry `haylen.lua.Services` of the plugin contract. The service is an object that implements the interface `Service`, whose `getInstance` returns the object, and `add` takes it with a name and an owner, whose end removes it. The name is the id of the plugin with what it offers, such as `maps.Geocoder`, and the prefix `haylen.` belongs to the engine. Scripts reach it with [`plugins.service(name)`](../lua-api/plugins.md#pluginsservicename). A Lua plugin publishes a table under a name through the `provides` of its [plugin file](../platform/plugins.md#the-plugin-file), in the same order as the objects of other plugins. Several plugins may publish one name, and the one published last answers, so a plugin replaces what scripts reach under a name, while the end of its owner hands the name back to the service published before it.

```cpp
class GeocoderService final : public haylen::lua::ServiceProvider {
  public:
    explicit GeocoderService(HaylenInstance object) : instance(object) {}

    HaylenInstance getInstance() noexcept override {
        return instance;
    }

  private:
    HaylenInstance instance;
};

const HaylenHandle added = services.add("maps.Geocoder", geocoderService.getClient(), owner);
```

```lua
local plugins = require('haylen.plugins')

local geocoder = plugins.service('maps.Geocoder')
if geocoder then
    print(geocoder:lookup('Lisbon'))
end
```

### Rules for extensions

- Every hook and binding runs on the frame thread. Long work goes to `engine.getJobs()`, as the [architecture guide](architecture.md#threads-and-async) describes.
- C++ keeps a Lua callback in a `lua::Reference`, calls it on the main Lua thread and runs it inside `lua::Runtime::runReporting`. So a failure reaches the error screen instead of the native code that triggered it.
- The plugin releases every `lua::Reference` it holds in `stop`, because the Lua state closes before plugins are destroyed.
- Project modules use a namespace of their own, such as `app.score`, and leave `haylen.` to the engine.
