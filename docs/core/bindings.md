# 🧬 Binding modules

A binding module brings the engine to a programming language, so apps written in that language reach every part of Haylen. This page says what such a module is made of, what the core gives it and what it gives back to the core, with the Lua layer as the module that exists.

## The shape of a module

A binding module is a library of its own that links `haylen::engine` and reaches the core only through its public headers, as the Lua layer `haylen::lua` does. Nothing in the core knows the language, so an app that does not use the module carries none of it.

The module brings three parts:

- An application, a `core::Application` that adds the plugin of the runtime in `configurePlugins` and runs the entry of the app in `start`, such as `source/main.lua` for Lua.
- The plugin of the runtime, a `core::Plugin` that makes the runtime of the language in its `start`, reads its [settings](../platform/plugins.md#settings-of-a-plugin) through the service `haylen.core.AppConfig`, runs the code of the app in the stages of the frame it hooks and closes the runtime in its `stop`.
- The bindings, one for each context of the engine, which turn the C++ API into the API of the language with the same names and the same vocabulary.

```cpp
#include <memory>
#include <string_view>

#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"

namespace scripts {

class RuntimePlugin final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "scripts.Runtime";

    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("scripts");
        definition.provide(*this);
        definition.hook<&RuntimePlugin::update>(haylen::core::Stages::kUpdate);
    }

    void start(haylen::core::Engine& engine) override {
        // Makes the runtime of the language and installs the bindings of the engine into it.
    }

    void update(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context) {
        // Calls the update of the app.
    }
};

class Application final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override {
        set.add(std::make_unique<RuntimePlugin>());
    }

    void start(haylen::core::Engine& engine) override {
        // Runs the entry of the app from the package.
    }
};

} // namespace scripts
```

Only the engine takes plugin ids that start with `haylen.`, so a module that lives outside the repository names its plugin and its service with an id of its own, as [`plugins.md`](plugins.md) describes.

## What the core gives

The core holds every piece that a binding needs to stay small, so each module adapts values and never rebuilds a mechanism:

| Need | What the core gives |
| --- | --- |
| Owners | `core::Lifetime` of a `core::LifetimeSource`, which every registration, listener, timer and job of the engine takes, so a callback of the language never runs for an owner that is gone. |
| Names of enum values | `core::EnumNames<T>`, the one table of the names of every enum, which the language passes as text. |
| Events | `TypeRegistry::findEvent`, which finds the type of an event by its name, such as `windowResized`, and `EventBus::on` with that type, which hears it with the fields that the type registers. |
| Objects and their properties | The `core::TypeRegistry` of the engine, whose types name their properties, getters, setters and methods, so a binding reads and writes a property by name without code for each one. |
| Work off the frame | `core::JobSystem::run`, which runs the work on a pool and hands its `core::Result`, the value or the failure with its code, to the frame thread, where the module settles the promise or the future of its language. |
| Errors | `core::Engine::PhaseScope`, which tells the engine whether a failure stopped a lifecycle step half way, `Engine::runReporting`, which sends a failure to the error screen, and `Engine::cancel`, which stops an app for good. |
| Cryptography, encodings, dates, XML and zip files | `core::Crypto`, `Uuid`, `Base64`, `Hex`, `DateTime` and `Xml` and `io::ZipFile`, which any C++ code calls, as [`data.md`](data.md) shows. They are plain classes, so nothing registers them and a program links only the ones it calls. |
| Shared memory | The data views of Varn, which the app, the bridge and native code read without a copy. |
| Native code | `platform::Bridge`, which carries the methods and events of native plugins as JSON with the views of their bytes. |

A module that ships as a plugin reaches all of this through the [plugin contract](../tools/contract.md). The service `haylen.core.Types` describes every registered type with `describe`, as [`types.md`](types.md) shows, so the module turns the fields of an event into a table of its language without knowing the event.

The calls of the contract need no code by hand either. The desktop SDK holds the description of the contract, one JSON file for each context, in `share/haylen/contract/`, and a generator reads the services, their functions, enums and structs from there and writes the binding of its language, as the generator of the engine writes the C++ layer.

The heavy work of a context lives in the core too, so every language calls the same code. A search of a grid in the background, for example, is `GridSearch2D::findPathAsync` on the copy of the grid that `NavGrid2D::getSnapshot` shares, and the Lua binding only turns its result into a promise, as [`../2d/navigation.md`](../2d/navigation.md) shows.

## What the module gives the core

The development tools of the engine reach the code of the app through hooks that the runtime of the language fills while the app runs:

| Hook | What it does |
| --- | --- |
| `Engine::addEntryObserver` | Hears every call of the host into the engine, which the execution budget times. |
| `Application::prepareDevelopment` | Gives the session the development tools of the language before an app starts, through `DevelopmentSession::setExtension`, which keeps its debugger for every app that restarts in the session. |
| `HotReloadPlugin::setScripts` | Reloads the code of the files that changed in place, or names why the app restarts. |
| `DebugPlugin::setScriptMemory`, `setScriptSignals` and `setScriptValues` | Give the statistics the memory and the signals of the scripts and the inspector their values. |

The Lua layer fills the hooks from its plugins and its modules, and empties each one when its runtime stops. The engine takes any number of entry observers. Each other hook holds one runtime, and a second one that fills it gets an error. A runtime that runs next to Lua uses the places that take any number:

| Need | Place |
| --- | --- |
| Debug its code from an editor | `DevelopmentSession::setAdapter`, while its app plays. |
| Reload its files | `HotReloadPlugin::addHandler`, or the service `haylen.platform.ReloadHandlers`. |
| Show its memory | The service `haylen.core.Memory`. |
| Show its counts in the statistics | The service `haylen.debug.Monitors`. |
| Show its values in the inspector | The service `haylen.debug.InspectorRoots`. |

The core knows the files of no language. The `getSources` of the extension of the session names them, such as every file that ends in `.lua`, and the package watcher and the development server follow that rule. The `HotReloadPlugin::Scripts` of the language says which file starts the app, so a change of it restarts the app. A file that changed before the rule arrived, such as while the app was built, counts as soon as the rule is there. A protected release knows no language either: the compiler that the content tool hands the release builder names the files that are modules and the format of their bytecode, which the bootstrap of the app records as `moduleAbi`.

## Rules for a module

A binding module follows the rules of every public API, which [`../tools/api-policy.md`](../tools/api-policy.md) lists:

- The code of the language runs on the frame thread alone, and work that blocks runs on the pools of the job system.
- Every call that registers a callback, a task or a job takes an owner, and options come last with a cancellation among them.
- Every failure has one shape, a code, a message and data, and a failure that nobody hears reaches the error screen.
- The names are those of the C++ API in the case of the language, with the accessor prefixes turned into properties where the language has them.
- A hot path crosses the boundary once for many items, through bulk calls and buffers shared with C++, never once for each item.
