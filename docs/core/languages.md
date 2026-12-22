# 🗣️ Language runtimes

A language runtime runs apps written in a language other than Lua and C++, such as C#, JavaScript or a small language of a plugin. This page says how a runtime joins the engine as a plugin of the process, how an app names its language, how the tooling packages and checks its sources, and where a runtime cannot run.

## What a runtime is

A runtime is a plugin of the process scope, as the [plugins guide](plugins.md#scopes) describes. It starts once with the process and adds the kind of its apps to the registry `haylen.core.Applications` of the plugin contract. The kind is a name of lowercase letters and digits that starts with a letter, such as `csharp`. The kinds `lua` and `cpp` belong to the program of the process, which makes their applications itself.

When the player loads a package, it reads the `kind` of its `haylen.json`. An app of the kind `lua` or `cpp` gets the application of the program, and an app of any other kind gets the application that the registry makes for the runtime of that kind. That application reads the entry of the app from the package and hands its bytes to the `start` of the runtime, and it calls `stop` when the app stops or restarts. An app whose kind no runtime of the process added fails to load with a sentence that names the kind.

The runtime reaches everything else of the engine through the services of the contract, like any other plugin. The [binding modules guide](bindings.md) says what the bindings of a language give the core and take from it.

## A runtime of C

A runtime of C requires `haylen.core.Lifetimes` and `haylen.core.Applications`, makes an owner in its `startProcess` and adds its kind with that owner. Ending the owner in `stopProcess` removes the kind.

```c
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"

static HaylenResult tinyStart(void* self, HaylenBytes entry, HaylenError* error) {
    // Runs the bytes of the entry of the app, and writes the error of a failure.
    return HAYLEN_RESULT_OK;
}

static void tinyStop(void* self) {}

static HaylenResult tinyStartProcess(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenCoreApplicationTable table = {tinyStart, tinyStop};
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

## Testing a runtime

The engine tests hold the runtime `c-tiny`, written in C11 in `engine/tests/data/contract/c-plugin/TinyLanguage.c`. It runs the lines of the entry `source/tiny/main.tiny` of an app of the kind `tiny`: `log <text>` writes the text to the log, and `fail <text>` fails the start of the app with the text, which the error screen shows. The tests `ApplicationsTest` play such apps on the headless platform through the registry.
