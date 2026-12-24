# 🗣️ Language runtimes

A language runtime runs apps written in a language other than Lua and C++, such as C#, JavaScript or a small language of a plugin. This page says how a runtime joins the engine as a plugin of the process, how an app names its language, how the tooling compiles, packages and checks its sources, and where a runtime cannot run.

## What a runtime is

A runtime is a plugin of the process scope, as the [plugins guide](plugins.md#scopes) describes. It starts once with the process and adds the kind of its apps to the registry `haylen.core.Applications` of the plugin contract. The kind is a name of lowercase letters and digits that starts with a letter, such as `csharp`. The kinds `lua` and `cpp` belong to the program of the process, which makes their applications itself.

When the player loads a package, it reads the `kind` of its `haylen.json`. An app of the kind `lua` or `cpp` gets the application of the program, and an app of any other kind gets the application that the registry makes for the runtime of that kind. That application reads the entry of the app from the package and hands its bytes to the `start` of the runtime with what they hold, the source or the [compiled code](#compiled-code), and the kernel of the engine of the app, and it calls `stop` when the app stops or restarts. An app whose kind no runtime of the process added fails to load with a sentence that names the kind. The runtime opens the other sources of the app itself through `haylen.io.Files`, as [reading files from a plugin](architecture.md#reading-files-from-a-plugin) shows.

The runtime is a plugin of the process, so the services it requires as it starts are those of the process. The kernel that `start` hands it finds every service of the engine of the app as well, such as `haylen.core.StageHooks`, which runs the code of the app in the stages of each frame, and `haylen.platform.DebugChannel`. The kernel stays valid until `stop`. The [binding modules guide](bindings.md) says what the bindings of a language give the core and take from it.

## A runtime of C

A runtime of C requires `haylen.core.Lifetimes` and `haylen.core.Applications`, makes an owner in its `startProcess` and adds its kind with that owner. Ending the owner in `stopProcess` removes the kind. [A plugin of C](plugins.md#a-plugin-of-c-1) explains the objects, the tables and the headers that this code uses.

This runtime is whole. Its language has one rule: every line of the source is a text for the log.

```c
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"

// What the runtime keeps while the process lives.
typedef struct TinyState {
    HaylenServiceRequirement requirements[3];
    HaylenObject log;
    HaylenObject lifetimes;
    HaylenObject applications;
    HaylenOwner owner;
} TinyState;

static HaylenString tinyText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Runs an app of the tiny language, whose every line is a text for the log.
static HaylenResult tinyStart(void* self, HaylenBytes entry, uint32_t form, const HaylenKernel* engine, HaylenError* error) {
    const TinyState* state = (const TinyState*)self;
    const HaylenCoreLogTable* log = (const HaylenCoreLogTable*)state->log.table;
    const char* text = (const char*)entry.data;
    size_t begin = 0;
    (void)form;
    (void)engine;

    for (size_t end = 0; end <= entry.size; ++end) {
        if (end == entry.size || text[end] == '\n') {
            HaylenCoreLogRecord record;
            HaylenResult result = HAYLEN_RESULT_OK;
            memset(&record, 0, sizeof record);
            record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
            record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
            record.message = (HaylenString){text + begin, end - begin};
            if (end > begin) {
                result = log->write(state->log.self, &record, error);
            }
            if (result != HAYLEN_RESULT_OK) {
                return result;
            }
            begin = end + 1;
        }
    }

    return HAYLEN_RESULT_OK;
}

// A saved source starts the app again, which is always right. A runtime that can swap code in place answers `HAYLEN_CORE_APPLICATION_CHANGE_IN_PLACE`.
static HaylenResult tinyReload(void* self, HaylenString path, HaylenBytes source, uint32_t* change, HaylenError* error) {
    (void)self;
    (void)path;
    (void)source;
    (void)error;
    *change = HAYLEN_CORE_APPLICATION_CHANGE_RESTART;
    return HAYLEN_RESULT_OK;
}

// This runtime has no debugger, so the three functions of one do nothing.
static void tinyReceiveDebugMessage(void* self, HaylenString message) {
    (void)self;
    (void)message;
}

static void tinyDisconnectDebugger(void* self) {
    (void)self;
}

static bool tinyIsHalted(void* self) {
    (void)self;
    return false;
}

static void tinyStop(void* self) {
    (void)self;
}

static HaylenResult tinyStartProcess(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenCoreApplicationTable table = {tinyStart, tinyReload, tinyReceiveDebugMessage, tinyDisconnectDebugger, tinyIsHalted, tinyStop};
    TinyState* state = (TinyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenCoreApplicationsTable* applications = (const HaylenCoreApplicationsTable*)state->applications.table;
    HaylenCoreLifetimesOptions options;
    HaylenCoreApplicationsDescription description;
    const HaylenObject application = {&table, state};
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_CORE_APPLICATIONS_DESCRIPTION_TYPE;
    description.kind = tinyText("tiny");
    description.entry = tinyText("source/tiny/main.tiny");
    return applications->add(state->applications.self, &description, application, state->owner, &added, error);
}

// Ends the owner, which removes the kind.
static void tinyStopProcess(void* self) {
    TinyState* state = (TinyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

// The process stops only a plugin that started, so the owner that a failed start left ends here.
static void tinyRelease(void* self) {
    tinyStopProcess(self);
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_tiny_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

HaylenResult haylen_plugin_tiny_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    TinyState* state = (TinyState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = tinyText(HAYLEN_CORE_LOG_SERVICE);
    state->requirements[0].resolved = &state->log;
    state->requirements[1].service = tinyText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[1].resolved = &state->lifetimes;
    state->requirements[2].service = tinyText(HAYLEN_CORE_APPLICATIONS_SERVICE);
    state->requirements[2].resolved = &state->applications;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = tinyText("tiny");
    definition->name = tinyText("Tiny");
    definition->version = tinyText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 3;
    definition->startProcess = tinyStartProcess;
    definition->stopProcess = tinyStopProcess;
    definition->release = tinyRelease;
    definition->self = state;
    return HAYLEN_RESULT_OK;
}
```

The plugin is a folder `tiny` with this file in `engine/`, whose `plugin.json` names the entry as `processEntry`, since a runtime starts with the process: `"engine": {"cmake": "engine", "processEntry": "haylen_plugin_tiny_process"}`. The next section shows the app that it runs.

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
- The verification of a Release build fails when the product or its protected release holds a file with one of the `extensions` of a runtime, since a release ships the code of a language only as its compiler writes it, as a Lua app ships bytecode.
- A runtime whose `modes` hold only `justInTime` compiles the code of an app into machine code as it runs, so it needs the capability `executableMemory` of the system. A build for a target whose SDK lacks the capability, such as iOS, tvOS and visionOS, stops with the reason. A runtime that also interprets or compiles ahead of time runs there.

An app of the kind of a runtime holds no Lua. The player of the engine asks the runtime of its kind for its application, so the binary of the app links the engine and the engine parts of its plugins without the Lua layer, on every target. The list of plugins that the tooling writes into every build, `HaylenAppPlugins.cpp`, defines the application of the program, which the player makes only for a Lua or a C++ app, such as one that the app launches, and which fails such an app with a sentence that names the kind of the runtime. The `player` target plays the app in the desktop player of the SDK, which loads the engine part of the runtime from the list of `--plugins`, and its verification looks for the entry or the code that the compiler wrote for it.

With `Hello from the tiny language.` in `source/tiny/main.tiny`, the app writes that line to the log as it starts. Without the plugin, it fails to load with `The app is of the kind "tiny", which no language runtime of this program runs. Add the plugin of the runtime to the app.`.

## Compiled code

A runtime turns the sources of an app into the code it loads with a compiler, a [tool extension](../tools/extensions.md) of its plugin of the kind `compiler`. The `languageRuntime` contribution names the extension in `compiler` and the suffix of the files it writes in `code`:

```json
{
    "contributions": [
        {
            "type": "languageRuntime",
            "platforms": ["macos", "windows", "linux", "ios", "android", "web"],
            "kind": "tiny",
            "folder": "source/tiny",
            "extensions": [".tiny"],
            "entry": "source/tiny/main.tiny",
            "modes": ["aheadOfTime"],
            "compiler": "tinyc",
            "code": ".tinyc"
        },
        {
            "type": "toolExtension",
            "platforms": ["macos", "windows", "linux", "ios", "android", "web"],
            "name": "tinyc",
            "kinds": ["compiler"],
            "files": [".tiny"],
            "python": {"module": "tiny_tools.compiler"}
        }
    ]
}
```

The tooling checks the pair: the compiler is a tool extension of the same plugin whose kinds hold `compiler` and whose `files` hold every suffix of `extensions`, and the `code` is a suffix of its own. The extension compiles every source of the app as the app prepares and every saved source in a development run, and the package carries what it writes, such as `source/tiny/main.tinyc`, in place of the source, in Debug and Release builds alike. The runtime adds the same suffix as the `code` of its description:

- The engine starts the entry with the suffix of the code when the package holds it, and hands `start` the form `compiled`. A folder that the player plays directly holds the sources alone, so the engine hands the entry with the form `source`. A runtime that reads no sources fails such an app with a sentence that says to run it with `haylen app run`.
- In development, the saved sources reach the compiler, and the code it writes again reaches `reload` under its own path.
- The Release build hands the content tool the suffixes of the code of every runtime of the app with `--compiled-code`, so the catalog of the protected release holds those files of `source` as compiled code, encrypted in their shards like every other file, as the [content guide](../content/content.md#compiled-code-of-language-runtimes) describes.

A package that an app downloads, such as an app that another app launches from an address, holds plain files, so a runtime checks its compiled code as it loads it and refuses code that its compiler did not write, as WebAssembly validates a module.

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

The function below halts an app of the runtime above, whose state then also holds `channel`, the object of `haylen.platform.DebugChannel` that `tinyStart` found, and `resumed`, which `tinyReceiveDebugMessage` sets once the client sends `continue`:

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

The engine tests hold the runtime `c-tiny`, written in C11 in `engine/tests/data/contract/c-plugin/TinyLanguage.c`. It runs the lines of the entry `source/tiny/main.tiny` of an app of the kind `tiny`: `log <text>` writes the text to the log, and `fail <text>` fails the start of the app with the text, which the error screen shows. Its compiled code `source/tiny/main.tinyc` is the line `tinyc 1` followed by the source, which it starts in place of the source when the package holds it and refuses without that line. In development a saved entry runs again in place, and its debugger halts the entry at the lines of the breakpoints of the client until the client sends `continue`. The tests `ApplicationsTest` play such apps on the headless platform through the registry, start the compiled code of an app, reload a saved entry and halt it at a breakpoint of a debugger client that talks to the app through a development server. The tests `ReleaseBuilderTest` and `ContentToolTest` mark the compiled code in the catalog of a release.
