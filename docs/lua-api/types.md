# 📖 `haylen.types`

The module `haylen.types` reads the type registry of the engine. It lists every registered type and describes each one with its category, its base, its properties and its methods, so a tool written in Lua, such as an editor or an inspector, works on any type of the app. The [types guide](../core/types.md) explains how C++ types register and what the marks of a property mean. This page lists the functions and the fields of a description.

```lua
local types = require('haylen.types')
```

## Functions

### types.list()

Returns a list with the name of every registered type, in the order the types registered.

```lua
local types = require('haylen.types')

for _, name in ipairs(types.list()) do
    print(name)
end
```

### types.describe(name)

Returns the description of the type named `name`, such as `'Camera2D'`, or `nil` when no type has that name. The description lists only the properties and methods that the type declares itself, and its field `base` names the type whose members it takes too.

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the type, the same in C++ and in Lua. |
| `category` | string | `'object'` for something that lives in the app, or `'event'` for something that the event bus publishes. |
| `base` | string or nil | The name of the base type, or `nil` for a type without one. |
| `eventName` | string or nil | For an event, the name that listeners use, the name of the type with a lowercase first letter. |
| `properties` | table | A list of [properties](#properties). |
| `methods` | table | A list of [methods](#methods). |

```lua
local types = require('haylen.types')

local function printMembers(name)
    local type = types.describe(name)
    while type do
        for _, property in ipairs(type.properties) do
            print(type.name .. '.' .. property.name .. ': ' .. property.kind)
        end

        type = type.base and types.describe(type.base)
    end
end
```

### Properties

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the property. |
| `kind` | string | The kind of its value: `'null'`, `'boolean'`, `'integer'`, `'number'`, `'string'`, `'vec2'`, `'vec3'`, `'vec4'`, `'dvec3'`, `'quat'`, `'color'`, `'object'`, `'list'` for values in order, `'map'` for values by name, or `'enum'` for an integer that names the values of an enum. |
| `readOnly` | boolean | Whether the property has no setter. |
| `nullable` | boolean | Whether the property also holds `nil`, such as a value that may be missing. |
| `serialize` | boolean | Whether the property is saved with the object. |
| `animate` | boolean | Whether tweens and tracks animate the property. |
| `inspect` | boolean | Whether the inspector shows and edits the property. |
| `asset` | boolean | Whether the text of the property names an asset of the package, which a saved node keeps by the [id of the asset](../content/loading.md#asset-ids) where it has one. |
| `range` | table or nil | The values that a number takes, `{min, max, step}`, where a `step` of `0` takes any value between the ends. |
| `unit` | string or nil | The unit that people read next to the value, such as `'meters'`. |
| `defaultValue` | any | The value that a new object of the type starts with, such as `1` or `'linear'`, or `nil` for a property without one. |
| `options` | table or nil | For an enum, the names of its values in order, such as `{'nearest', 'linear'}`, and for a text that takes only some values, those values. |
| `group` | string or nil | The group of properties that tools show it in, such as `'Physics'`. |
| `hint` | string or nil | The sentence that tools show next to it, such as a tooltip. |

### Methods

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the method. |
| `arity` | integer | How many arguments the method takes. |

## Errors

| Message | Cause |
| --- | --- |
| `bad argument #1 to 'describe' (string expected, got ...)` | The name is not a string. |
