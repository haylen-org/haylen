# 🗣️ Language runtimes

A language runtime runs apps written in a language other than Lua and C++, such as C#, JavaScript or a small language of a plugin. This page says how a runtime joins the engine as a plugin of the process, how an app names its language, how the tooling packages and checks its sources, and where a runtime cannot run.

## What a runtime is

A runtime is a plugin of the process scope, as the [plugins guide](plugins.md#scopes) describes. It starts once with the process and adds the kind of its apps to the registry `haylen.core.Applications` of the plugin contract. The kind is a name of lowercase letters and digits that starts with a letter, such as `csharp`. The kinds `lua` and `cpp` belong to the program of the process, which makes their applications itself.

When the player loads a package, it reads the `kind` of its `haylen.json`. An app of the kind `lua` or `cpp` gets the application of the program, and an app of any other kind gets the application that the registry makes for the runtime of that kind. That application reads the entry of the app from the package and hands its bytes to the `start` of the runtime with the kernel of the engine of the app, and it calls `stop` when the app stops or restarts. An app whose kind no runtime of the process added fails to load with a sentence that names the kind.

The runtime is a plugin of the process, so the services it requires as it starts are those of the process. The kernel that `start` hands it finds every service of the engine of the app as well, such as `haylen.core.StageHooks`, which runs the code of the app in the stages of each frame, and `haylen.platform.DebugChannel`. The kernel stays valid until `stop`. The [binding modules guide](bindings.md) says what the bindings of a language give the core and take from it.

## A runtime of C

A runtime of C requires `haylen.core.Lifetimes` and `haylen.core.Applications`, makes an owner in its `startProcess` and adds its kind with that owner. Ending the owner in `stopProcess` removes the kind.

```c
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"

static HaylenResult tinyStart(void* self, HaylenBytes entry, const HaylenKernel* engine, HaylenError* error) {
    // Runs the bytes of the entry of the app, finds the services of its engine through the kernel, and writes the error of a failure.
    return HAYLEN_RESULT_OK;
}

static HaylenResult tinyReload(void* self, HaylenString path, HaylenBytes source, uint32_t* change, HaylenError* error) {
    // Takes a saved source of the app in development.
    *change = HAYLEN_CORE_APPLICATION_CHANGE_IN_PLACE;
    return HAYLEN_RESULT_OK;
}

static void tinyReceiveDebugMessage(void* self, HaylenString message) {}

static void tinyDisconnectDebugger(void* self) {}

static bool tinyIsHalted(void* self) {
    return false;
}

static void tinyStop(void* self) {}

static HaylenResult tinyStartProcess(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenCoreApplicationTable table = {tinyStart, tinyReload, tinyReceiveDebugMessage, tinyDisconnectDebugger, tinyIsHalted, tinyStop};
    TinyState* state = (TinyState*)self;
    const HaylenCoreApplicationsTable* applications = (const HaylenCoreApplicationsTable*)state->applications.table;
    HaylenCoreApplicationsDescription description;
    HaylenObject application = {&table, state};
    HaylenHandle added = 0;

    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_CORE_APPLICATIONS_DESCRIPTION_TYPE;
    description.kind = (HaylenString){"tiny", 4};
    description.entry = (HaylenString){"source/tiny/main.tiny", 21};
    return applications->add(state->applications.self, &description, application, state->owner, &added, error);
}
```

A runtime of C++ adds its kind to `core::Applications` of the kernel, which `Kernel::getApplications` returns, with a function that makes the `core::Application` of each app.

```cpp
haylen::core::Connection added = kernel.getApplications().add("tiny", [] { return std::make_unique<TinyApplication>(); }, getLifetime());
```

## The app of a runtime

An app names the kind of its runtime in `kind` and lists the plugin of the runtime in `plugins`:

```json
{
    "name": "Haylen Tiny",
    "kind": "tiny",
    "plugins": {
        "tiny": {}
    }
}
```

The plugin declares its runtime with a `languageRuntime` contribution in its `plugin.json`, which the [reference of `plugin.json`](../reference/plugin-json.md#types-of-the-core) lists:

```json
{
    "type": "languageRuntime",
    "platforms": ["macos", "windows", "linux", "ios", "android", "web"],
    "kind": "tiny",
    "folder": "source/tiny",
    "extensions": [".tiny"],
    "entry": "source/tiny/main.tiny",
    "modes": ["interpreted"]
}
```

The tooling reads the contribution on every platform:

- An app of a kind that no plugin of the app declares stops the build with the kind and the kinds that its plugins declare.
- The sources of an app lie in `source`, like the Lua modules of a Lua app, so the package of the app carries `source` and hot reload watches it. The `folder` of the runtime is a folder inside `source`, and the `entry` lies inside that folder.
- The verification of a Release build fails when the product holds a file with one of the `extensions` of a runtime, since a release ships the sources of a language only inside its protected release.
- A runtime whose `modes` hold only `justInTime` compiles the code of an app into machine code as it runs, so it needs the capability `executableMemory` of the system. A build for a target whose SDK lacks the capability, such as iOS, tvOS and visionOS, stops with the reason. A runtime that also interprets or compiles ahead of time runs there.

An app of the kind of a runtime builds as a Lua app does, through the player of the engine, which asks the runtime of its kind for its application.

## Reloading sources

In development, the application of a runtime watches the folder of its entry, such as `source/tiny`, as a handler of hot reload. When the developer saves a file of that folder, the engine reads its bytes from the package and hands them to `reload` of the runtime with the path of the file. The runtime answers what it did, which the report of the save shows:

- The answer `inPlace` means the runtime took the change while the app runs, such as a function that it compiled again.
- The answer `nextLoad` means the app reads the file the next time it loads it.
- The answer `restart` means the change needs the app to start again, which the whole batch does.

A failure, such as a source that does not compile, rejects the file with the sentence of the runtime and keeps the app as it was until the next save. A removed file restarts the app without a call, since the runtime cannot tell what the code of the app still needs from it. The [reload handlers](lua.md#reload-handlers) describe the rules that the handler of the runtime goes before.

## Debugging a runtime

The editor attaches to the debugger of a runtime the same way it attaches to the debugger of Lua, through the port of `haylen app run --debugger-port` and the development server. While an app of the runtime plays, the messages of the client reach `receiveDebugMessage` of the runtime as the JSON text of requests of the Debug Adapter Protocol, such as `setBreakpoints` and `continue`, in the place of the debugger of Lua. The runtime answers through the service `haylen.platform.DebugChannel` of the engine, which `start` finds through its kernel:

- The function `send` hands the client the JSON text of a response or an event, such as the event `stopped` of a breakpoint.
- The function `canHalt` tells whether the frames may halt, which a web page and an app outside development never do.
- The function `pumpHalted` keeps the platform responsive while the runtime holds the app halted, hands the runtime the messages of the client that arrived and waits a few milliseconds. The runtime calls it in a loop until the client lets the app go on, or until the call answers that the halt must end, such as when the window closes.

The function `isHalted` tells the engine whether the runtime holds the app halted, and `disconnectDebugger` tells the runtime that the client left, so it forgets its breakpoints and lets a halt go.

```c
static HaylenResult tinyHalt(TinyState* state, HaylenError* error) {
    static const char stopped[] = "{\"type\":\"event\",\"event\":\"stopped\",\"body\":{\"reason\":\"breakpoint\",\"threadId\":1}}";
    const HaylenPlatformDebugChannelTable* channel = (const HaylenPlatformDebugChannelTable*)state->channel.table;
    const HaylenString event = {stopped, sizeof stopped - 1};
    bool ending = false;
    HaylenResult result = HAYLEN_RESULT_OK;
    if (!channel->canHalt(state->channel.self)) {
        return HAYLEN_RESULT_OK;
    }

    state->resumed = 0;
    result = channel->send(state->channel.self, event, error);
    while (!state->resumed && !ending && result == HAYLEN_RESULT_OK) {
        result = channel->pumpHalted(state->channel.self, &ending, error);
    }
    return result;
}
```

## Testing a runtime

The engine tests hold the runtime `c-tiny`, written in C11 in `engine/tests/data/contract/c-plugin/TinyLanguage.c`. It runs the lines of the entry `source/tiny/main.tiny` of an app of the kind `tiny`: `log <text>` writes the text to the log, and `fail <text>` fails the start of the app with the text, which the error screen shows. In development a saved entry runs again in place, and its debugger halts the entry at the lines of the breakpoints of the client until the client sends `continue`. The tests `ApplicationsTest` play such apps on the headless platform through the registry, reload a saved entry and halt it at a breakpoint of a debugger client that talks to the app through a development server.
