# 🐞 Debugger

This guide explains the Lua debugger of Haylen: how an editor attaches to an app that runs in development, what breakpoints, steps and the uncaught errors filter do, how the debugger shows values and evaluates code, what happens on the device while the app halts, and what it costs. The reference of `debug.breakpoint` is in [`haylen.debug`](../lua-api/debug.md#debugbreakpoint).

## How it works

The engine runs the debugger itself, inside the development session of the app. An editor talks to it with the Debug Adapter Protocol, the protocol that most editors use for their debuggers. The editor attaches to a TCP port of your machine, and the development server of `haylen app run` carries every message between that port and the app over the connection that also pushes your saved files.

```text
editor ── TCP port 4711 ── haylen app run ── development connection ── app
```

The app answers a request whose field has another type than the protocol gives it with an error that names the field, such as `The key "arguments.breakpoints[0].line" of the request of the debugger needs a whole number, not "3".`, and nothing of that request takes effect.

The same path reaches every platform: the desktop player, the iOS, tvOS and visionOS simulators, Mac Catalyst, the Android emulator through the `adb reverse` that the Android backend already sets up, iPhones, iPads, Apple TVs and Android devices on your network, and the web page. So you never forward a port yourself.

Only an app in development has a debugger. That is an app that `haylen app run` starts in the `Debug` configuration, which passes `--dev-server`, a web page that `haylen app run --target web` serves, or an app that another app launches with the address of a development server in the [`developmentServer`](../lua-api/haylen.md#haylenlaunchpath-options) of `haylen.launch`. A shipped app and a protected release never run in development, so their Lua has no hooks and no port listens for an editor.

## Attach an editor

Start the app with `haylen app run`. The summary of the run names the port that the debugger listens on:

```text
Debugger        Attach an editor to port 4711 of this machine
```

A second run at the same time takes the next free port, such as 4712, and its summary names it, so give the editor that port. The option `--debugger-port` picks a port yourself, and fails when something else uses it:

```bash
haylen app run samples/games/tiny-island --target ios --debugger-port 4712
```

Then attach the debugger of your editor to that port. Every client of the Debug Adapter Protocol needs the same three things: a TCP connection to `127.0.0.1` and the port, the request `attach` and no program to launch, since `haylen app run` already started the app. Use any name for the type of the adapter, since the app answers whatever the editor calls it.

In Neovim with its common Debug Adapter Protocol plugin, the adapter is a server on the port:

```lua
local dap = require('dap')
dap.adapters.haylen = {type = 'server', host = '127.0.0.1', port = 4711}
dap.configurations.lua = {
    {type = 'haylen', request = 'attach', name = 'Attach to the Haylen app'},
}
```

In Emacs with a client of the protocol that connects to a port, the configuration names the host, the port and the request:

```elisp
(add-to-list 'dape-configs
             '(haylen modes (lua-mode lua-ts-mode)
                      host "127.0.0.1" port 4711
                      :request "attach" :type "haylen"))
```

Visual Studio Code attaches through a debug type that an extension registers. Any such type works when the configuration adds `debugServer`, which makes the editor talk to the port instead of starting an adapter of its own:

```json
{
    "name": "Attach to the Haylen app",
    "type": "lua",
    "request": "attach",
    "debugServer": 4711
}
```

The development server takes one editor at a time and turns away another one while an editor is attached. It keeps the breakpoints and the error filter that the editor set and gives them again to every app that connects later, such as an app that you relaunched. Inside a running app, they also outlive every hot reload and every restart of the app, because the debugger belongs to the development session of the process, not to the app. When the app that the editor debugs leaves while it halts, or a second app connects and takes its place, the editor shows that the halt ended, the requests that the app left without an answer fail, and an app that still plays goes on without the editor. The debugger lives in the Lua layer of the engine, in `engine/lua/src/development/`, and the session keeps it in the part of development that Lua brings, as [the architecture guide](../core/architecture.md#development-and-hot-reload) describes.

## Breakpoints

A breakpoint halts the app before its line runs. Lines in the files of `source/` and in the Lua modules of plugins take breakpoints, and the editor shows the file and the line where the app halted. A line goes from 1 to 1048576, and the editor shows a breakpoint on another line as unverified with the reason `The line of a breakpoint is a whole number from 1 to 1048576.`. A line holds one breakpoint, so of two that the editor sets on one line the last one stays, and the first one shows as unverified with the reason `A later breakpoint of the same request takes this line.`. A breakpoint on a line without code, such as a blank line or a line past the end of a file that a hot reload shortened, never halts.

Every breakpoint can also have:

- A condition, a Lua expression that runs in the frame of the line, so it reads its locals. The app halts only when the condition is true. A condition that fails halts the app and writes its error to the console of the editor, so you see why.
- A hit count, which counts the times the line runs while its condition holds. A number alone, such as `5`, halts at that hit, and `>= 5`, `> 5`, `== 5` and `% 5` halt from the fifth hit on, after it, at it and at every fifth hit.
- A log message, which turns the breakpoint into a log point. A log point writes its message to the console of the editor and never halts. Each Lua expression between braces turns into its value, such as `Hit {target.name} for {damage}`.

## Steps and pauses

While the app halts, the editor lets it go on or steps:

| Command | What the app does |
| --- | --- |
| Continue | It runs until a breakpoint, a pause or an error halts it again. |
| Step over | It halts at the next line of the same coroutine, at the same depth of calls or above. |
| Step in | It halts at the next line of the same coroutine, also inside a function that the line calls or a coroutine that it resumes. |
| Step out | It halts at the next line of the same coroutine after the current function returns, which for a function that the engine called is the next line that the engine runs. |
| Pause | It halts at the next line of Lua that runs, in any coroutine. |

Steps follow the coroutine that halted, also across the `await` of a task of the async library. A step over `timer.waitAsync(1):await()` lets every other coroutine and every frame run while the task waits, and halts at the line after the `await` in the frame where the task goes on. When the coroutine of a step ends, also through an error that the app catches, the step goes on in the code that resumed the coroutine. When the engine resumed it, such as a task, the step halts at the next line of Lua that runs in the same frame. When no Lua runs there, the app goes on and the console of the editor says so.

## Uncaught errors

The filter `Uncaught errors` of the editor, which is on by default, halts the app where an error rises that no `pcall` or `xpcall` of the app catches, before its stack unwinds. So the stack, the locals and the upvalues are still there to look at. That covers the errors of every callback of the engine, such as the hooks of a scene, a timer or an event listener, and the errors of the tasks of the async library, also when code that awaits the task handles its failure later. Once you continue, the error goes on to the error screen as usual, and a step after an error continues too, because the stack of the error unwinds.

## Values and evaluations

One answer lists at most 1,000 frames of the stack with the count of all of them, so a runaway recursion shows at once and the editor asks for more as you scroll. Every frame of the stack has three scopes: `Locals`, with the arguments and locals of the function and its extra arguments as `(vararg 1)` and on, `Upvalues`, and `Globals`, which are the globals that the function sees. A table opens into its keys and values, sorted with the integer keys first, and its metatable as `(metatable)`. An object of a bound type, such as a sprite, a camera or a body, opens into its metatable, its user values and the properties that its type declares, which the getters of the engine read, all sorted by name. A function opens into its upvalues. A value whose metatable has the field `__name` shows that name, such as `Sprite: 0x6000...`. A value opens into at most 1,000 lines, and a last line `(more)` tells how many values do not show.

Looking never runs code of the app. The debugger reads every value raw, so no `__index`, `__pairs`, `__len` or `__tostring` metamethod runs, the properties of bound objects come from the native getters of the engine, and the garbage collector holds while the app halts, so no finalizer runs either.

The console, the watches and the hovers of the editor evaluate Lua. An evaluation in a frame sees its locals first, then its upvalues, then its globals, and an assignment to a local or an upvalue of the frame stays in the evaluation, while an assignment to any other name sets a global. An evaluation while the app runs sees the globals, and its value opens until the next evaluation. Every evaluation runs on a coroutine of its own and stops with an error after one second, so a loop that never ends never holds the debugger, and an evaluation that awaits fails, since nothing resumes it while the app halts. A task that an evaluation starts, such as with `async.spawn`, goes on after the evaluation as code of the app, without that bound. Evaluations, conditions and log messages are the only code that the debugger runs, and only because you wrote them.

## From the code of the app

The function `debug.breakpoint()` of `haylen.debug` halts the app at the line that calls it while an editor is attached, and does nothing otherwise, also in an app that ships. It suits a condition that is easier to write in the code than in the editor:

```lua
local debugging = require('haylen.debug')

if enemy.health < 0 then
    debugging.breakpoint()
end
```

## While the app halts

A halt holds the frame thread inside the code of the app until the editor lets it go on, and nothing else of the app runs: no frame, no timer, no event and no callback. The platform stays responsive, so the system never marks the app as hung:

- On the desktops, iOS, iPadOS, tvOS, visionOS and Mac Catalyst, the runtime keeps reading the events of the window and the system. Input, window changes and the moves to the background reach the app in order once it goes on. A quit, from the close button, the menu, Command+Q or the system, lets the app finish its frame without halting, and then the app quits as usual.
- On Android, the activity keeps taking its lifecycle and input on its own thread. When the system ends the window or the activity, which waits for the frame thread, the app finishes its frame without halting and lets the window go.
- Sounds that already play go on, because the mixer plays them on an audio thread of its own, and nothing new starts until the app goes on.

The editor shows the console line `The app goes on to the end of its frame without halting, since the platform asked it to finish.` when the platform ended a halt.

## The web

A web page cannot halt, because the browser runs the app on the one thread that also delivers every message, including the ones of the editor, and that thread delivers nothing until the frame returns. So on the web the debugger keeps the log points, which never halt, turns down every other breakpoint and a pause with that reason, lets `debug.breakpoint()` do nothing, and offers no filter of uncaught errors. Errors still reach the error screen and the page.

An editor that hosts the page itself, such as a playground of a website, reaches the same debugger through the requests of `Module.haylen.editor`, without `haylen app run` and without a port, as [debugging the app](build.md#debugging-the-app) describes. Such an editor can also watch the uncaught errors of the page. The debugger then keeps the frames, the locals and the upvalues of the last error before its stack unwinds, so the editor looks at them and evaluates code in them after the frame ended.

## Cost

An app without breakpoints, log points, steps or the error filter runs with only the count hook of the [execution budget](../core/lua.md#the-execution-budget), as without an editor. While any of them is set, every coroutine reports its calls, its returns too while a breakpoint, a log point or a step is set, and only the functions whose lines hold a breakpoint report their lines, so code far from the breakpoints runs close to full speed. The breakpoints are indexed by file and line, so the check of a line costs one lookup. Turning the error filter off in the editor leaves an app with no breakpoints with that count hook alone again. The hooks of the debugger carry the count of the budget, since Lua keeps one hook for each coroutine, and the budget waits while the app halts.

## Release builds

The debugger exists only in the development session, which only `--dev`, `--dev-server`, the `developmentServer` of a launch, the page of `app run --target web` and the page of an editor in development create. A release build carries the bootstrap of its app, which ignores those options, as the [distribution guide](distribution.md) explains, so no release ever hooks its Lua, and the verification of every Release build by `haylen app build`, `app run`, `app package` and `app verify` keeps proving that no release holds Lua text or files of the package as they are.
