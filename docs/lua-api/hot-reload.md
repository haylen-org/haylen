# 📖 `haylen.hotReload`

The module `haylen.hotReload` tells whether the app runs in development, where a saved file reaches the running app. It also lets a module shape how it reloads: a module can keep a value across its reloads, or restart the app instead of reloading, and a handler decides how the files of a folder or an extension reload. Every app has the module, so code that uses it runs unchanged in apps that ship, where nothing reloads. The [Lua guide](../core/lua.md#hot-reload) explains hot reload: what a save reloads, what restarts the app, and what a reload cannot change.

```lua
local hotReload = require('haylen.hotReload')
```

## Functions

### hotReload.active()

Returns `true` while the app runs in development, where saved files reload in place or restart the app. It returns `false` in an app that ships.

```lua
local hotReload = require('haylen.hotReload')

if hotReload.active() then
    print('Save a module to see the change while the app runs.')
end
```

### hotReload.mode()

Returns how a changed module applies in development, which is the value `lua.reload` of `haylen.json`:

- `'module'`, the default, reloads the module in place.
- `'restart'` restarts the app for every changed module that the app loaded.

```lua
local hotReload = require('haylen.hotReload')

print('Changed modules apply by ' .. hotReload.mode())
```

### hotReload.keep(key, create)

Keeps one value of a module across its reloads. The first time, it calls `create()`, keeps the result under the string `key` and returns it. On every later load of the same module, it returns the value that the previous load kept under that key, without calling `create`, also when that value is `nil`. So a reload hands the module the same value, such as a table with signals that other code connected to, and a connection that the new load makes lands on the value that lives on.

What `create()` registers without an `owner`, such as a listener of `haylen.events`, belongs to the kept value, so it outlives the reloads of the module. A load of the module that fails drops the values that it kept first, and ends what they registered. In an app that ships, every call returns a fresh result of `create()`. A global that `create` writes while the module first loads goes away at the next reload, so write the global at the top level of the module, or keep the value and return it.

The function raises these errors:

- A `key` that is not a string raises `bad argument #1 to 'keep' (string expected, got <type>)`.
- A `create` that is not a function raises `bad argument #2 to 'keep' (function expected, got <type>)`.
- In development, a call outside the top level of a module raises `The function "keep" works only while a module loads.`.

```lua
-- The file `source/state/player.lua`.
local hotReload = require('haylen.hotReload')
local signal = require('haylen.signal')

-- The table and its signal survive every reload of this module, so the connection below always lands on the live signal, and the reload ends the connection of the previous load.
local player = hotReload.keep('player', function()
    return {health = 100, healthChanged = signal.newSignal('player.healthChanged')}
end)

player.healthChanged:connect(function(health)
    print('Health ' .. health)
end)

function player:damage(amount)
    self.health = math.max(self.health - amount, 0)
    self.healthChanged:emit(self.health)
end

return player
```

### hotReload.restartOnChange()

Marks the module that runs its top level, so a saved change to its file restarts the app instead of reloading the module. Use it for a module whose state a reload cannot merge. In an app that ships it does nothing. In development, a call outside the top level of a module raises `The function "restartOnChange" works only while a module loads.`.

```lua
-- The file `source/systems/world-builder.lua`.
local hotReload = require('haylen.hotReload')

-- The world builds a native world at load time, which a reload cannot rebuild.
hotReload.restartOnChange()

return {seed = 42}
```

### hotReload.addHandler(rule, fn, options)

Hands the saved files that `rule` names to `fn` before the rules of hot reload, such as the data files of a level editor or the sources of a language that a script runs, and returns the [`Connection`](signal.md#connection) of the handler. The table `rule` holds `folder`, the folder of the files, `source` or `content` of the app or of a plugin or a folder inside one of them, and `extension`, their extension with its dot, such as `'.csv'`, and needs at least one of them: a folder alone takes every file in it, and an extension alone takes the files of that extension in all of those folders. A handler takes the files before the handlers added before it, hot reload watches them, and the development server pushes them by the same rule.

For each saved or removed file, `fn(path)` receives its path in the package and returns its change, `'inPlace'`, `'nextLoad'` or `'restart'`, and the sentence that tells why, which the report of the save shows. The change `'restart'` restarts the app for the whole save. An error that `fn` raises, or a change that is none of these names, rejects the file with its message until the next save, and the app goes on. The method `connection:disconnect()` removes the handler, and while `connection.blocked` is `true` its files go to the handlers before it and to the rules of hot reload. The argument `options` is an optional table whose `owner` removes the handler when the owner ends, as the [owners of `haylen.events`](events.md#owners) describe. Without an `owner`, the handler takes the default owner. In an app that ships no file is ever saved, so `fn` never runs.

```lua
local hotReload = require('haylen.hotReload')

-- The levels come from files that a level editor saves, and a level builds again from its saved file when the player enters it.
local Levels = {changed = {}}

hotReload.addHandler({folder = 'content/levels', extension = '.level'}, function(path)
    Levels.changed[path] = true
    return 'nextLoad', 'The level builds again from the saved file when the player enters it.'
end)

return Levels
```

### How a module reloads

In development, a saved Lua module that the app already loaded runs again, in a staging environment with an owner of its own.

A module whose new code fails to compile, or raises an error while it runs, changes nothing. The other modules of the same save still reload, and the error screen shows the error until a fix is saved.

A module that ran without errors joins its new code to the state of the app:

- Its functions are replaced everywhere: in the module table, in other modules that copied them, in callbacks that the engine holds, such as timers and listeners, and in the methods that classes copied. So the next call runs the new code.
- The variables that its functions capture, such as `local count = 0`, keep their values. The old and new functions share them from then on.
- A field or a variable that holds a number, a string, a boolean or `nil` takes the edited literal, as long as the app never changed it. Otherwise it keeps the value that the app gave it. A field that the new source no longer has goes away, unless the app changed it.
- Tables of the module and classes of `haylen.class` keep their identity and merge field by field, so every instance sees the new methods.
- The table that the module returns merges the same way whatever metatable it has, such as a module that other code calls through `__call`, or the one instance of a class. A plain metatable merges with its table.
- Arrays that `json.decode` of Varn returns, and tables of `json.array` and `json.object`, are tables of data like any other, although Varn marks them with a metatable of its own.
- A field keyed by a table of the module, such as `labels[Kind]`, merges under the live table of its key, whatever the order of the fields.
- An engine object that the module registered at its top level, such as a GUI, a timer, a tween or a world, ends with the last load, as the paragraph below says. So a field or a variable that holds it takes the object of the new load, and goes away when the new load has nothing there.
- A component type that the module adds with [`nodes.addComponentType`](nodes.md#nodesaddcomponenttypetype-options) keeps its components on their nodes, with their values and their `self`, when the new load adds a type of the same name. A new load that changes the properties of the type restarts the app.
- A component kind that the module adds with [`ui.addComponent`](ui.md#uiaddcomponentname-definition-options) keeps its nodes on the screen, with the values of their properties and the focus inside them, when the new load adds a kind of the same name. The nodes take the new `build`, `paint`, `style` and `variants`. A new load that changes the names of the properties, their options, the parts, the states or the style properties restarts the app.
- Everything else that the module adds by a name, such as a transition effect, an effect of 3D views, an easing curve, an asset type, a gesture recognizer, a glTF extension, a part of the snapshots or a function of conversations, passes its name to what the new load adds under it. The names of a load that fails stay with the code that runs.
- Every other engine object, such as a signal, an image or what [`hotReload.keep`](#hotreloadkeepkey-create) keeps, and every instance of a class keep their identity. The ones that the new load created are dropped.
- The globals that the module writes merge into the globals by the same rules.

What the module registered at its top level without an `owner` belongs to the module. So its new load replaces those things and nothing runs twice. That covers worlds of `haylen.nodes`, listeners of `haylen.events`, listeners of the sockets of `haylen.net`, connections of `haylen.signal`, timers, tweens, GUIs of `haylen.ui` and monitors of `haylen.debug`. Two things outlive the reload, because neither runs again:

- What the `create` of [`hotReload.keep`](#hotreloadkeepkey-create) registers belongs to the kept value.
- What the `start` of an autoload that the module adds with `haylen.autoload` registers lives as long as the autoload.

Once every module of a save reloaded, these tables hear the [`reloaded` hook](#the-reloaded-hook), each table once: the reloaded modules and the modules that require them, the autoloads, the scenes from the bottom of the stack to the top, and the instances of the reloaded classes. The event [`moduleReloaded`](#events) reaches the event bus for every module.

### The reloaded hook

A table that defines `reloaded(self, info)` hears it after every save that reloaded modules in place. The table `info` holds `modules`, the names of the reloaded modules, and `paths`, their files.

The `reloaded` of a class of `haylen.class`, or of another table whose `__index` is the table itself, is the hook of its instances. So a module that returns a class does not hear it, while its instances, such as the scenes made from it, do. Each call is protected like a scene hook. So an error in it shows on the error screen until a save reloads without errors and resumes the app.

In this hook a scene rebuilds what it built from code at run time, such as closures that it handed to timers, or the GUIs of its interface. A module recomputes the values that it derived from other modules when it loaded.

```lua
-- The file `source/scenes/level.lua`.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Level = haylen.class('Level')

function Level:enter()
    self.score = 0
    self:buildHud()
end

function Level:buildHud()
    if self.hud then
        self.hud:close()
    end
    self.hud = ui.mount(ui.label{id = 'score', text = 'Score ' .. self.score}, {owner = self})
end

-- Runs after a module reloaded in place, with the new code and the kept state, so the interface takes the new layout and handlers.
function Level:reloaded(info)
    print('Reloaded ' .. table.concat(info.modules, ', '))
    self:buildHud()
end

return Level
```

## Events

Hot reload publishes the event `moduleReloaded` on the [event bus](events.md#engine-events), once for each module of a save that reloaded in place. The event queues for the end of the frame, and its payload is `{module, path}`. Before the modules reload, it publishes `packageChanged` at once with `{paths}`, the files of the save that changed in place, which the UI and the localization hear to read their themes, sounds, fonts and texts again.

```lua
local events = require('haylen.events')

events.on('moduleReloaded', function(reload)
    print('Reloaded ' .. reload.module .. ' from ' .. reload.path)
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `bad argument #1 to 'keep' (string expected, got <type>)` | Raised by `hotReload.keep`, as its section explains. |
| `bad argument #2 to 'keep' (function expected, got <type>)` | Raised by `hotReload.keep`, as its section explains. |
| `The function "keep" works only while a module loads.` | Raised by `hotReload.keep`, as its section explains. |
| `The function "restartOnChange" works only while a module loads.` | Raised by `hotReload.restartOnChange`, as its section explains. |
| `A handler of hot reload needs a folder, an extension or both, such as "source/scripts" and ".cs".` | Raised by `hotReload.addHandler` for a `rule` without `folder` and `extension`. |
| `The folder "<folder>" of a handler of hot reload is not part of the package. Name "source" or "content" of the app or of a plugin, or a folder inside one of them, such as "source/scripts".` | Raised by `hotReload.addHandler` for a folder outside the source and the content. |
| `The extension "<extension>" of a handler of hot reload needs its dot, such as ".cs".` | Raised by `hotReload.addHandler` for an extension without its dot. |
| `The handler of hot reload answered no change for "<path>". Return "inPlace", "nextLoad" or "restart" and the sentence that tells why.` | The report of a save rejects the file whose handler returned no change. |
| `The handler of hot reload answered a reason for "<path>" that is no text. Return the sentence that tells why as a string.` | The report of a save rejects the file whose handler returned a reason that is no string. |
