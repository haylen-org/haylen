# 📖 `haylen.log`

The module `haylen.log` writes messages to the engine log, each with a level that tells how serious it is, and hands the lines of the log to the sinks that an app adds. Lines from scripts, from the engine and from the `log` module of Varn go through one logger, so they appear together in one place on every platform. Use it for messages that help you follow what the app does. To stop the app and show the error screen instead, use [`haylen.reportError`](haylen.md#haylenreporterrormessage).

```lua
local log = require('haylen.log')
```

## Functions

### log.debug(...)

Writes a message at the level `'debug'`. The function converts every argument with `tostring`, so `__tostring` metamethods apply, and joins the parts with tab characters, the way `print` joins them. Nothing is written while the current level is above `'debug'`. The arguments are converted even then, so check [`log.level()`](#loglevel) first when a message is costly to build.

```lua
local log = require('haylen.log')

local player = {x = 120, y = 48}
log.debug('The player is at', player.x, player.y)
```

### log.info(...)

Writes a message at the level `'info'`, with the arguments handled like [`log.debug`](#logdebug).

```lua
local log = require('haylen.log')

log.info('The level loaded:', 'forest', 3)
```

### log.warning(...)

Writes a message at the level `'warning'`, with the arguments handled like [`log.debug`](#logdebug).

```lua
local log = require('haylen.log')

local coins = -5
if coins < 0 then
    log.warning('The coins went negative:', coins)
end
```

### log.error(...)

Writes a message at the level `'error'`, with the arguments handled like [`log.debug`](#logdebug). It only writes. The app keeps running, and no Lua error is raised.

```lua
local log = require('haylen.log')

local ok, failure = pcall(function() error('The spawn point is missing.') end)
if not ok then
    log.error('The level could not start:', failure)
end
```

### log.level()

Returns the current level, one of `'debug'`, `'info'`, `'warning'` or `'error'`.

```lua
local log = require('haylen.log')

if log.level() == 'debug' then
    log.debug('Every enemy position:', table.concat({'10,20', '40,8', '72,64'}, ' '))
end
```

### log.setLevel(level)

Sets the current level, one of `'debug'`, `'info'`, `'warning'` or `'error'`. It applies to the lines of scripts, of the engine and of the `log` module of Varn alike. The level belongs to the process, so it stays the same when the app restarts. Any other value raises an error that names it, such as `bad argument #1 to 'setLevel' (unknown value 'loud')`.

```lua
local log = require('haylen.log')
local haylen = require('haylen')

-- Phones keep only the problems.
if haylen.platform == 'android' or haylen.platform == 'ios' then
    log.setLevel('warning')
end
log.debug('This line shows only on other platforms.')
log.warning('This line shows everywhere.')
```

### log.format()

Returns the format of the lines of the platform log, `'text'` or `'jsonLines'`.

```lua
local log = require('haylen.log')

log.info('The log writes ' .. log.format() .. '.')
```

### log.setFormat(format)

Sets the format of the lines of the platform log, `'text'`, the default, or `'jsonLines'`, as [formats](#formats) describes. The format belongs to the process, so it stays the same when the app restarts. Any other value raises an error that names it, such as `bad argument #1 to 'setFormat' (unknown value 'xml')`.

```lua
local log = require('haylen.log')

-- A server whose host collects its log reads every field of a line.
log.setFormat('jsonLines')
log.info('The match started.')
```

### log.addSink(fn, options)

Adds a sink that hears the lines that the log writes, from scripts, from the engine and from other threads alike, and returns its [`Connection`](signal.md). The log writes lines on any thread, so the sink keeps them and calls `fn(lines)` once in each frame that has new lines, on the frame thread. The list `lines` holds every line since the last call, in the order the log wrote them, each a table with its `level` and its `message`. A sink suits a log screen inside the app or a script that sends its errors on to a server.

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | The default owner | The table or userdata whose end ends the sink. |
| `level` | `'debug'` | The lowest level that the sink hears. The current level of the log still drops the lines below it first. |

A sink that is blocked through its connection drops the lines that arrive meanwhile. The function runs on the frame thread like the rest of the app, so it may write to the log, and the lines it writes reach it in the next frame.

```lua
local log = require('haylen.log')

-- The newest twenty problems, which a screen of the app lists.
local console = {problems = {}}
log.addSink(function(lines)
    for _, line in ipairs(lines) do
        table.insert(console.problems, line.level .. ': ' .. line.message)
        if #console.problems > 20 then
            table.remove(console.problems, 1)
        end
    end
end, {owner = console, level = 'warning'})
```

### Levels

The log has four levels, from the lowest to the highest: `'debug'`, `'info'`, `'warning'` and `'error'`. The current level is the lowest level that the log writes, and it drops every message below it. It starts at `'info'`, so `log.debug` writes nothing until the app lowers the level.

### Where the lines go

Every line carries its time and its level, such as `[2026-01-02 10:00:00.123] [info] Ready`. Each platform writes the lines to its usual place.

| Platform | Place |
| --- | --- |
| macOS, Windows and Linux | The standard output, with warnings and errors on the standard error. |
| iOS, iPadOS, tvOS and Mac Catalyst | The unified log of the system, with the bundle identifier of the app as the subsystem and `haylen` as the category. |
| Android | Logcat, with the tag `haylen`. |
| Web | The console of the browser, with warnings through `console.warn` and errors through `console.error`. |

### Formats

The format `'text'` writes each line as its time, its level and its message, as above. The format `'jsonLines'` writes each line as one JSON object, which the collectors of logs of servers and containers read field by field: `time`, the time in UTC in the form of RFC 3339 with milliseconds, `level`, one of `debug`, `info`, `warn` and `error`, `name`, which is `haylen`, and `message`. A line that `print` wrote has no `level`, and bytes of a message that are not UTF-8 become the character `U+FFFD`. Only the platform log changes: the sinks of `log.addSink`, the developer console and the files of the log keep the text. The [dedicated server](../network/dedicated-server.md) writes JSON when its option `--log-format` asks for it.

```json
{"time":"2026-01-02T10:00:00.123Z","level":"info","name":"haylen","message":"The match started."}
```

The command [`haylen app run`](../reference/commands.md) shows these lines while the app runs, and [`debug.recentLog(count)`](debug.md#debugrecentlogcount) returns the newest ones inside the app.

## Errors

| Message | Cause |
| --- | --- |
| `bad argument #1 to 'setLevel' (unknown value '<value>')` | The level of `log.setLevel` is not one of the four names. |
| `Unknown option "<key>".` | The options of `log.addSink` hold a key that it does not take. |
| `'__tostring' must return a string` | A `__tostring` metamethod of an argument returned something other than a string. |
