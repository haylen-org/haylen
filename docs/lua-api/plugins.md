# 📖 `haylen.plugins`

The module `haylen.plugins` tells scripts which plugins the engine of the app runs and returns the services that plugins publish for scripts. The [plugins guide](../core/plugins.md) explains the plugin set, and the [Lua guide](../core/lua.md#services-for-scripts) explains how a plugin of any language publishes a service.

```lua
local plugins = require('haylen.plugins')
```

## Functions

### plugins.list()

Returns a new list of the plugins of the engine of the app, in the order of the [plugin set](../core/plugins.md). The plugins that the `engine.remove` of `haylen.json` leaves out are not in it. Each entry is a table with these fields.

| Field | Meaning |
| --- | --- |
| `id` | The id of the plugin, such as `'haylen.audio'`. |
| `name` | The name that the plugin gives itself. |
| `version` | The version of the plugin. |
| `scope` | The value `'engine'` for a plugin of the engine of the app, or `'process'` for a plugin that outlives every engine of the process. |
| `started` | Whether the plugin started. |

```lua
local plugins = require('haylen.plugins')

for _, plugin in ipairs(plugins.list()) do
    print(plugin.id .. ' ' .. plugin.version)
end
```

### plugins.service(name)

Returns the service that a plugin publishes for scripts under the string `name`, such as `'maps.Geocoder'`, or `nil` when no plugin publishes one. The name is the id of the plugin with what it offers. A service is an object of a registered type, whose properties a script reads and writes by their names and whose methods it calls with `:`, as the [Lua guide](../core/lua.md#objects-of-registered-types) describes, or the table that the [plugin file](../platform/plugins.md#the-plugin-file) of a Lua plugin provides. Several plugins may publish one name, and the one published last answers, so a plugin replaces what scripts reach under a name. Call the function again after a plugin ends, since the service of a plugin that ended stops being usable.

```lua
local plugins = require('haylen.plugins')

local geocoder = plugins.service('maps.Geocoder')
if geocoder then
    print(geocoder:lookup('Lisbon'))
end
```

### plugins.section(name)

Returns a new table of the section of `haylen.json` under the string `name` that a plugin of the app reads, such as `'maps'`, or `nil` when `haylen.json` has no section of that name. A plugin reads a section when the `sections` of its [`plugin.json`](../reference/plugin-json.md#sections) describe it or its definition names it, and the [plugins guide](../platform/plugins.md#sections-of-haylenjson) explains how the tooling checks it. The Lua part of a plugin reads its settings this way.

```lua
local plugins = require('haylen.plugins')

local settings = plugins.section('maps') or {}
local style = settings.style or 'light'
```

## Errors

| Message | Cause |
| --- | --- |
| `bad argument #1 to 'section' (string expected, got <type>)` | The name of `plugins.section` is not a string. |
| `bad argument #1 to 'service' (string expected, got <type>)` | The name of `plugins.service` is not a string. |
| `The service "<name>" holds an object of a type that the app never registered.` | The plugin that published the service handed an object of a type that is not in the type registry. |
| `The "<type>" is no longer usable, since whoever made it let go of it. Stop using it once it ends.` | A script used a service after its plugin let go of the object. |
