# 📖 `haylen.timer`

The module `haylen.timer` calls a Lua function once after a delay, or again and again at an interval. Use it for cooldowns, delayed effects and checks that repeat. For a value that changes smoothly over time, use [`haylen.tween`](tween.md). For code that reads best as a list of waits, await [`timer.waitAsync`](#timerwaitasyncseconds-options) inside `async.spawn`, which counts on the same clock. The [lifecycle guide](../core/lifecycle.md) explains when timers run in the frame, how the [pause and the process modes](../core/lifecycle.md#pause-and-process-modes) stop them and how [owners](../core/lifecycle.md#subscription-scopes) end them.

```lua
local timer = require('haylen.timer')
```

## Functions

### timer.after(seconds, callback, options)

Calls `callback` once, on the first frame where at least `seconds` have passed. A delay of `0` or less runs the callback the next time the timers advance, and a delay that is NaN or infinite raises `A timer needs a finite number of seconds.`. The table `options` is optional and takes the keys of [Options](#options) except `count`.

Returns the [`Timer`](#timer) handle of the timer. A `seconds` that is not a number raises `bad argument #1 to 'after' (number expected, got <type>)`, and a `callback` that is not a function raises `bad argument #2 to 'after' (function expected, got <type>)`.

```lua
local timer = require('haylen.timer')

local shield = {active = true}
timer.after(3, function()
    shield.active = false
    print('The shield expired.')
end)
```

### timer.every(seconds, callback, options)

Calls `callback` every `seconds`, the first time after one interval. The option `count` limits the number of calls, and a count of `0` raises `A repeating timer needs a positive count, or a negative count to repeat until it is cancelled.`. The table `options` is optional and takes every key of [Options](#options). Returns the [`Timer`](#timer) handle of the timer.

A long frame can cover several intervals. The callback then runs once for each interval in that frame, so no call is lost. A timer runs at most 256 times in one frame, and a timer with an interval that tiny drops the intervals it still owes after that. An interval of `0` or less calls the callback once per frame, and an interval that is NaN or infinite raises `A timer needs a finite number of seconds.`.

```lua
local timer = require('haylen.timer')
local scene = require('haylen.scene')

local countdown = 3
timer.every(1, function()
    print('Starting in ' .. countdown .. '.')
    countdown = countdown - 1
end, {count = 3})

-- The spawner belongs to the level, so it stops when the level unloads.
local level = {enemies = 0}
timer.every(0.5, function() level.enemies = level.enemies + 1 end, {owner = level})
scene.push(level)
```

### timer.waitAsync(seconds, options)

Returns a Varn promise that resolves with `true` on the first frame where at least `seconds` have passed. The wait counts on the clock of the timers, so it stops while the game is paused and follows the time scale, as a timer does, and its `processMode` and `unscaled` options change that. The table `options` is optional and takes the keys of [Options](#options) except `count`.

An owner that ends first, such as the default owner of a module that a [reload](hot-reload.md) replaces, or a cancellation that cancels first stops the wait, and the promise rejects with the code `cancelled` and the message `The call "timer.waitAsync" was cancelled.`, which never stops the app. A delay that is NaN or infinite raises `A timer needs a finite number of seconds.`.

```lua
local async = require('async')
local timer = require('haylen.timer')

async.spawn(function()
    print('Three.')
    timer.waitAsync(1):await()
    print('Two.')
    timer.waitAsync(1):await()
    print('One.')
end)
```

### timer.newScheduler()

Makes a [`TimerScheduler`](#timerscheduler), the timers of a simulation that runs its own steps, such as a match between players. Its timers count only the seconds that [`scheduler:advance`](#scheduleradvanceseconds) hands them in each step, never the frames, so the timers of every player fire in the same step. The scheduler joins the snapshots with [`snapshots.add`](snapshots.md#snapshotsaddname-part-options), so a restore of a step brings its timers back, also the ones that fired their last time or were cancelled since then.

```lua
local timer = require('haylen.timer')
local snapshots = require('haylen.snapshots')

local timers = timer.newScheduler()
snapshots.add('timers', timers)
```

### How timers run

- Timers advance once per frame, after the fixed steps and before tweens and the scene update.
- A timer fires on the first frame where at least its time has passed. Its callback receives no arguments.
- The time that passes is the time of the frames, which [`haylen.elapsed`](haylen.md#haylenelapsed) sums, and every frame after the one that created the timer counts in full. A clock of the system, such as `datetime.now()`, can therefore show a little less than the time of the timer when a slow frame created it. Measure a wait with `haylen.elapsed`.
- A repeating timer counts its next interval from the time that was due, so it never drifts with the frames, also over days. A timer counts only the time that the app runs. While the app is halted, such as in the background, it stands still, so compare dates with `os.time()` for something that is due tomorrow.
- By default a timer counts scaled time. So [`haylen.setTimeScale`](haylen.md) slows it down, and a time scale of `0` freezes it. With `unscaled = true` it counts real time instead.
- By default a timer stops while the game is paused. Its `processMode` option changes that.
- When several timers are due in the same frame, they fire in the order their time ran out. On a tie, the timer created first fires first. So a callback can still cancel another timer that is due later in the same frame.
- A timer created inside a timer callback starts counting on the next frame.
- An error raised inside a callback stops the app and shows the error screen with the message and its stack trace, as [errors](../core/lua.md#errors-and-stack-traces) describes.
- When the app stops or restarts, every timer is dropped.

### Options

The functions `timer.after`, `timer.every` and `timer.waitAsync` take an optional `options` table.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | none | An object, such as a scene, whose end cancels the timer, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. The owner holds the callback, so the callback may refer to the owner without keeping it alive. |
| `processMode` | string | `'inherit'` | When the timer counts while the game is paused: `'inherit'`, `'pausable'`, `'whenPaused'`, `'always'` or `'disabled'`. The default `'inherit'` follows the mode of the owner every frame, and without an owner it counts as `'pausable'`. The [lifecycle guide](../core/lifecycle.md#pause-and-process-modes) explains each mode. |
| `unscaled` | boolean | `false` | Counts real time and ignores the time scale. |
| `count` | integer | `-1` | Only for `timer.every`. The timer stops after this many calls. A negative count repeats until the timer is cancelled. |
| `cancel` | `Cancellation` | none | Only for `timer.waitAsync`. Gives the wait up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first. |

Without an `owner`, a timer that a module creates at its top level in development belongs to that module, so a [reload](hot-reload.md) of the module cancels it.

An unknown key raises `Unknown option "<key>".`, so `count` raises it for `timer.after` and `timer.waitAsync`, and `cancel` for `timer.after` and `timer.every`. A value of the wrong type raises `The option "<key>" of "<function>" is invalid: <reason>.`, such as `The option "processMode" of "after" is invalid: unknown value 'paused'.`. An `owner` that is not a table or a userdata raises `An owner must be a table or a userdata, not <type>.`.

```lua
local timer = require('haylen.timer')

-- A hint for the pause menu counts real seconds, even while the game is paused or in slow motion.
timer.after(2, function() print('Press start to continue.') end, {processMode = 'always', unscaled = true})
```

## Timer

A `Timer`, named `haylen.Timer` in messages, is the handle that `timer.after` and `timer.every` return. Dropping the handle does not stop the timer. Reading a member that it does not have raises `The type "haylen.Timer" has no member "<name>".`, and writing a property that is read-only raises `The type "haylen.Timer" has no writable property "<name>".`.

| Property | Type | Meaning |
| --- | --- | --- |
| `paused` | boolean | Pauses the timer while it is `true`. A paused timer keeps the time it has left and does not count down. Writing `false` resumes it. |
| `active` | boolean, read-only | `true` while the timer is scheduled, also while it is paused, and `false` once it finished, was cancelled or lost its owner. During the last call of its callback, a timer already reads as not active. |

```lua
local timer = require('haylen.timer')

local spawner = timer.every(2, function() print('An enemy appears.') end)

local function openMenu()
    spawner.paused = true
end

local function closeMenu()
    spawner.paused = false
end

openMenu()
closeMenu()

local cooldown = timer.after(0.8, function() end)

local function tryDash()
    if cooldown.active then
        return false
    end
    cooldown = timer.after(0.8, function() end)
    return true
end

print(tryDash()) -- false
```

### handle:cancel()

Stops the timer so its callback never runs again. Cancelling a timer that already finished or was already cancelled does nothing. A callback may cancel its own timer or another one.

```lua
local timer = require('haylen.timer')

local warning = timer.after(10, function() print('Hurry up.') end)

-- The player reached the goal in time.
warning:cancel()
```

## TimerScheduler

A `TimerScheduler`, named `haylen.TimerScheduler` in messages, holds the timers of a simulation that [`timer.newScheduler`](#timernewscheduler) makes. Its timers take the [options](#options) of the module, and those without an `owner` belong to the scheduler, so they end once nothing holds it. The simulation decides when its steps run, so its steps count as the steps of a game that is not paused at a time scale of `1`, and a timer whose process mode is `whenPaused` or `disabled` never runs there. A scheduler offers no `waitAsync`, since the snapshots cannot take back the place where a coroutine waits.

### scheduler:after(seconds, callback, options)

Calls `callback` once, in the first step where at least `seconds` have passed, as [`timer.after`](#timerafterseconds-callback-options) does on frames. Returns the [`Timer`](#timer) handle of the timer.

```lua
timers:after(1.5, function()
    match.state.shieldUp = false
end)
```

### scheduler:every(seconds, callback, options)

Calls `callback` every `seconds` of the steps, as [`timer.every`](#timereveryseconds-callback-options) does on frames. Returns the [`Timer`](#timer) handle of the timer.

```lua
timers:every(2, function()
    match:spawnWave()
end, {count = 5})
```

### scheduler:advance(seconds)

Counts the seconds of one step and calls the timers that are due, in the order their time ran out. Call it once in each step of the simulation, also in the steps that play again after a restore. Seconds that are negative or not finite raise an error, and so does a call from the callback of a timer of the scheduler, whose step still runs then.

```lua
function match:step(inputs)
    self.timers:advance(1 / 60)
    self:move(inputs)
end
```

### Properties

#### scheduler.size

Read-only integer with the timers of the scheduler that have not ended yet.

```lua
print(timers.size)
```

## Errors

| Message | Cause |
| --- | --- |
| `bad argument #1 to 'after' (number expected, got <type>)` | The `seconds` of `timer.after` or `timer.every` is not a number. |
| `bad argument #2 to 'after' (function expected, got <type>)` | The `callback` of `timer.after` or `timer.every` is not a function. |
| `bad argument #3 to 'after' (table expected, got <type>)` | The `options` of `timer.after` or `timer.every` is neither a table nor `nil`. |
| `Unknown option "<key>".` | The options table has a key that the function does not take, such as `count` for `timer.after`. |
| `Option tables only accept string keys.` | The options table has a key that is not a string. |
| `The option "<key>" of "<function>" is invalid: <reason>.` | An option has a value of the wrong type, or `processMode` names no mode. |
| `An owner must be a table or a userdata, not <type>.` | The option `owner` is another type. |
| `A repeating timer needs a positive count, or a negative count to repeat until it is cancelled.` | The option `count` of `timer.every` is `0`. |
| `A timer needs a finite number of seconds.` | The `seconds` of `timer.after` or `timer.every` is NaN or infinite. |
| `A timer scheduler advances by a finite number of seconds of 0 or more.` | The `seconds` of `scheduler:advance` is negative, NaN or infinite. |
| `A timer scheduler advances, saves and restores its timers between its updates, never from the callback of a timer.` | A callback of a timer of a scheduler called `scheduler:advance`, `snapshots.save` or `snapshots.restore`. |
| `bad argument #1 to 'cancel' (haylen.Timer expected, got <type>)` | The method `cancel` was called on something that is not a `Timer`, such as with a dot instead of a colon. |
| `The type "haylen.Timer" has no member "<name>".` | The handle has no member of that name. |
| `The type "haylen.Timer" has no writable property "<name>".` | The property `active` was written. |

The function in each message is the one that was called, such as `'every'` or `'cancel'`.
