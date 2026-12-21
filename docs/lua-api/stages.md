# 📖 `haylen.stages`

The module `haylen.stages` runs functions of scripts in the stages of the frame, placed among the hooks of the plugins of the engine by their `before` and `after`. The [plugins guide](../core/plugins.md#stages-of-the-frame) lists the stages and explains how their hooks are ordered.

```lua
local stages = require('haylen.stages')
```

## Functions

| Function | Returns | Section |
| --- | --- | --- |
| `stages.add(stage, fn, options)` | `Connection` | [stages.add](#stagesaddstage-fn-options) |

### stages.add(stage, fn, options)

Runs the function `fn` in every run of the stage named by the string `stage`, such as `'haylen.stage.update'` or a stage that a plugin adds, and returns a [`Connection`](signal.md#connection) that removes it. The function receives the seconds of the step: the fixed step in `haylen.stage.fixedUpdate`, and the scaled seconds of the frame in every other stage. The functions of scripts belong to the plugin `haylen.lua`, so the hooks of other plugins name them with that id. A function that is added or removed while its stage runs takes effect from the next run of the stage, and a removed function runs no more, also within the run of its stage. An error in the function shows the error screen, as an error of any other code of the app does.

The table `options` takes these keys, and any other key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `before` | list of strings | `{}` | The ids of the plugins whose hooks of the stage run after the function, such as `'haylen.timers'`. |
| `after` | list of strings | `{}` | The ids of the plugins whose hooks of the stage run before the function. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Removes the function when the owner ends. |

Without `before` and `after`, the function runs after the other hooks of `haylen.lua` in the stage, in the order the functions were added. A function that an order needs earlier runs just ahead of the hook that needs it, and every other hook keeps its place.

```lua
local stages = require('haylen.stages')

local Battle = {}

function Battle:enter()
    -- Moves the ships after the timers of the frame fired, so a timer that spawned a ship moves it in the same frame.
    self.moving = stages.add('haylen.stage.update', function(seconds)
        Fleet.move(seconds)
    end, {after = {'haylen.timers'}, owner = self})

    -- Steps the simulation of the battle in every fixed step.
    stages.add('haylen.stage.fixedUpdate', function(step)
        Fleet.step(step)
    end, {owner = self})
end

function Battle:freezeShips()
    self.moving:disconnect()
end

return Battle
```

## Errors

| Message | Cause |
| --- | --- |
| `The plugin "haylen.lua" hooks the stage "<stage>", which the frame does not have. Hook a stage of the frame or a stage that a plugin of the app adds.` | The stage is not a stage of the frame or of a plugin of the app. |
| `The plugins "<id>" and "<id>" order their hooks of the stage "<stage>" before and after one another, so none of them can run first. Remove one of the plugins from the "before" or "after" of another.` | The `before` and `after` of the function contradict the order of the other hooks of the stage. |
| `Unknown option "<key>".` | The table `options` holds a key that the function does not take. |
| `bad argument #2 to 'add' (function expected, got <type>)` | The function `fn` is not a function. |
