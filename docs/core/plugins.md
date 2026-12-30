# 🧩 Plugins

This guide explains plugins: how a plugin describes itself in a definition, how the plugin set of an engine or of the process is built and checked, how plugins provide, require and wrap services, the two scopes with the launch phases of the process, and how an app replaces a built-in part. It is written for C++ developers who extend the engine and for people who write plugins in C or another language. [Extending the engine](extending.md) builds a plugin from start to end and lists every extension point. The [contract reference](../reference/contract.md) lists the services of the kernel, and the [contract guide](../tools/contract.md) explains the description that the C and C++ layers come from.

## What a plugin is

Four words come back on this page:

- A service is a set of functions with a name, such as `haylen.storage.Preferences`. A plugin provides a service for others to call, requires one that it calls, or wraps one, which means that it stands in front of it and sees every call.
- The host is the program that runs plugins, such as the player with its engine.
- The kernel is the part of the host that hands a plugin the services it asks for.
- An owner is what everything that a plugin adds belongs to, such as a listener or an entry of a registry. Once the owner ends, all of it leaves.

Every part of the engine is a plugin, and a plugin of an app, of a port or of a closed library is one in exactly the same way. A plugin reaches the engine through the plugin contract, a C interface whose version is `HAYLEN_CONTRACT_VERSION` of `haylen/contract/c/HaylenContractVersion.h`, so a plugin built in C, C++ or any language that calls C works with every build of the engine of the same contract version.

A plugin describes itself in a `HaylenPluginDefinition`:

- `contractVersion`, the version of the contract that the plugin was built for, which comes first, so the engine refuses another version before it reads anything else.
- `scope`, which says whether the plugin starts with each engine or once for the process, as [scopes](#scopes) describes.
- `id`, `name` and `version`. The id names the plugin in every sentence of the engine, such as `haylen.ui` or `my-studio.leaderboards`, and follows the grammar of [ids](#ids).
- `provisions`, the services that the plugin provides or wraps, and `requirements`, the services that it uses.
- `configSections`, the sections of `haylen.json` that the plugin reads, which the engine keeps for it instead of refusing them. They are the sections of parts of the engine, such as `physics2d`, which a plugin that takes the place of the part reads as JSON text through `getSection` of the service `haylen.core.AppConfig`. What a plugin of the app takes for itself are its [settings](../platform/plugins.md#settings-of-a-plugin), which stand in its entry of `plugins`.
- `stages`, the hooks that run in the stages of each frame, and `launchHooks`, the hooks of the launch phases of the process.
- `start` and `stop`, and for a plugin of the process `startProcess` and `stopProcess`.
- `self`, the object of the plugin, which every function of the definition receives, and `release`, which frees it, as [the object of a definition](#the-object-of-a-definition) describes.

A plugin enters through one function of C named after its id, whose dashes and dots become underscores, which makes the object of the plugin, fills the definition and does nothing else. Every declaration of the entry carries `HAYLEN_PLUGIN_EXPORT` of `HaylenContract.h`, which exports it from the library that holds it, whichever symbols the build of the library hides, so a player that loads the library finds the entry by its name.

```c
// The id "c-counter" makes the symbol haylen_plugin_c_counter.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_counter(const HaylenKernel* kernel, HaylenPluginDefinition* definition);
```

### Two ways to write one

| | A plugin in the sources of a C++ app | The engine part of a plugin folder |
| --- | --- | --- |
| It is | A class that derives from `core::Plugin`. | A function of C that fills the definition, with the rest in C, C++ or any language that calls C. |
| It reaches | Every class of the engine, such as `core::SceneManager`, and every service of the contract. | The services of the contract alone. |
| It runs in | The one C++ app that compiles it. | Every app that lists the plugin, Lua apps too, and it may ship as a prebuilt binary. |
| It starts from | `haylen app new meadow --kind cpp`, as [a plugin of C++](#a-plugin-of-c) shows. | `haylen plugin new wind`, as [a native plugin](extending.md#a-native-plugin) builds in C++ and [a plugin of C](#a-plugin-of-c-1) in C. |

Write an engine part when other apps should have the plugin, and a class in the app when only this app needs it.

### The object of a definition

The entry runs once for every engine that takes the plugin, and once for the process for a plugin of the process scope. Two engines of one process hold the same plugin at the same time when an app [embeds another app](../platform/embedded-apps.md) that lists it, so the entry makes a new object for each definition and the plugin keeps nothing outside that object, no global and no `static` that changes. What has to outlive an engine, such as the session of a store, belongs to a plugin of the [process scope](#scopes), which the plugin of the engine reaches through a service.

The function `release` frees the object. The host calls it exactly once for each definition that the entry filled with `HAYLEN_RESULT_OK` and whose version it accepts:

- It runs after `stop`, or `stopProcess`, of a plugin that started, once every plugin let go of the objects of the others and the last callback that holds `self` ended.
- It also runs when the host refuses the set or another plugin fails to start, for a plugin that never started. The host calls `stop` only on a plugin that started, so `release` also ends the owner that a failed `start` left.
- The services of the engine are gone by then, besides `haylen.core.Lifetimes`, so threads of the plugin end in `stop`.
- Every pointer of the definition stays valid until `release`, so the texts, the services and the hooks may live in the object.

A plugin with nothing to free, such as one of constant tables alone, leaves `release` null. A plugin of C++ needs none, since the plugin set owns its `core::Plugin`.

## A plugin of C++

The command `haylen app new meadow --kind cpp` makes a C++ app whose code lies in `src/App.cpp`. This whole file takes the place of that one. Its plugin counts the frames, and the app reads the count and shows nothing, so the command `haylen app run meadow` opens an empty window and the log says `The app starts at the frame 0.` and then a line every 60 frames:

```cpp
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"

namespace app {

// Counts the frames that the app played, which other parts of the app read through the service of the class.
class FrameCounter final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "app.frames.FrameCounter";

    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("app.frames");
        definition.setName("Frame counter");
        definition.setVersion("1.0.0");
        definition.provide(*this);
        definition.hook<&FrameCounter::update>(haylen::core::Stages::kUpdate);
    }

    void update(haylen::core::Engine&, const StageContext& stage) {
        frames = stage.frame;
        if (frames % 60 == 0) {
            haylen::core::Log::info("The app played {} frames.", frames);
        }
    }

    [[nodiscard]] std::uint64_t getFrames() const noexcept {
        return frames;
    }

  private:
    std::uint64_t frames = 0;
};

class App final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override {
        set.add(std::make_unique<FrameCounter>());
    }

    void start(haylen::core::Engine& engine) override {
        haylen::core::Log::info("The app starts at the frame {}.", engine.getService<FrameCounter>().getFrames());
    }
};

} // namespace app

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<app::App>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}
```

A plugin of C++ derives from `haylen::core::Plugin` of `haylen/core/Plugin.hpp` and fills its definition in `define` through a `core::PluginDefinition`, which keeps every text and list that the definition points to. The face of C++ fills the lifecycle with its own virtual functions, `start`, `stop`, `startProcess` and `stopProcess`, and hooks member functions to stages with `hook`, which receive the engine and the context of the stage. A plugin that holds objects of other plugins, such as a runtime of scripts, lets go of them in `releaseObjects`, which runs after every plugin of its scope stopped and before the first one is destroyed.

The face of C++ runs these on the frame thread besides its hooks:

| Function | When it runs |
| --- | --- |
| `start(core::Engine&)` | Once, when the engine starts, after the plugins that provide what the plugin requires. |
| `stop(core::Engine&)` | Once, when the engine stops, in reverse order of the starts. |

`Plugin::getLifetime` returns the lifetime of the plugin in the engine that runs it, which ends right before `stop`, or as soon as its `start` fails. A plugin hands it as the owner of what it registers from its `start`, so every registration ends with the plugin. A plugin of the [process scope](#scopes) has one lifetime for the process and one for each engine. The questions of the frame are pushes of the plugin, so the engine asks no plugin anything in a frame:

| A plugin that | Does this |
| --- | --- |
| Hears the input of the player, keys, text, the mouse and touches | Listens with `engine.getService<haylen::input::Input>().on(listener, getLifetime())` from its `start`. The listeners hear each input in the stage `haylen.stage.input` of the next frame, in the order it arrived. Every other fact of the platform reaches the plugin as an event of the bus. |
| Takes the back button of the platform, such as the UI while a popup is open | Listens to `core::Engine::BackRequested` at `EventBus::kBeforeApp` and consumes it, so the press never leaves the app and reaches it as input. Android and the Apple TV ask the question in every frame, so a listener only answers, and a question never asks an app that redraws on change for a frame. |
| Draws something that changes by itself, without input, such as the UI while a list glides | Asks for the next frame with `engine.getFrames().requestFrame(getLifetime())` in every frame while it moves, as [redraw on change](architecture.md#redraw-on-change) describes. |
| Draws something that changes at a known moment and rests until then, such as a caret that blinks | Asks for the frame of that moment with `engine.getFrames().requestFrameAfter(getLifetime(), seconds)`, so the frames between draw nothing, as [redraw on change](architecture.md#redraw-on-change) describes. |
| Drew something that still loads, such as the UI while a picture has not arrived | Calls `engine.getFrames().markIncomplete()` from a stage that draws, so the splash screen stays over that frame and the next frame draws. |
| Rebuilds what it built from files outside the asset cache, such as the texts of localization and the themes of the UI | Listens to `core::Engine::PackageChanged`, which development publishes with the changed paths of the package after the assets read from them reloaded. |

```cpp
void Spinner::define(haylen::core::PluginDefinition& definition) {
    definition.setId("app.spinner");
    definition.setName("Spinner");
    definition.hook<&Spinner::requestFrames>(haylen::core::Stages::kPlatform);
}

void Spinner::start(haylen::core::Engine& engine) {
    engine.getService<haylen::input::Input>().on([this](const haylen::platform::Event& event) { spinning = event.type == haylen::platform::Event::Type::KeyDown; }, getLifetime());
}

void Spinner::requestFrames(haylen::core::Engine& engine, const StageContext&) {
    if (spinning) {
        engine.getFrames().requestFrame(getLifetime());
    }
}
```

A failure of a function of a plugin of C++ goes on with its own type, so an error of a script keeps its stack, and a plugin that fails to start shows the error screen with its reason.

## Stages of the frame

Each frame runs its stages in this order, and every hook of a stage runs once per frame unless the table says otherwise. The [architecture guide](architecture.md#the-frame) lists what the engine does in each stage.

| Stage | When its hooks run |
| --- | --- |
| `haylen.stage.platform` | At the start of every frame, after the news of the window, the events of the process and the replies of the platform arrived. A plugin asks for frames here, which count for this frame. |
| `haylen.stage.input` | In every frame, after the input of the player reached the listeners of the input, and the gamepads, the action map and the gestures updated. |
| `haylen.stage.preUpdate` | In every frame that is not in the background, after the event loop ran and before any update. |
| `haylen.stage.fixedUpdate` | Zero or more times per frame, once per fixed step, with the step in `StageContext::step`. |
| `haylen.stage.update` | Once per frame, with the scaled frame time in `StageContext::delta`. The scenes plugin updates the scenes after the hooks of the other plugins. |
| `haylen.stage.lateUpdate` | Once per frame after every update, so a plugin works on what the app changed before anything draws. |
| `haylen.stage.prepareRender` | Once per frame that draws, before any view draws. The scenes plugin works out the views of the frame here. |
| `haylen.stage.render` | Once per view of the frame, with the view in `StageContext::view`, after the scenes of the view drew their world. The frame reads its views through the service `haylen.scenes.Views`, and without a provider it has one view of the current scenes. A frame has several views during a transition, and while a loading view covers scenes that keep running, so a hook whose drawing belongs to the current scenes draws only in the view whose `current` is true, or it draws once in each view. |
| `haylen.stage.ui` | After the scenes of each view of the frame draw their UI, once per view, with the view in `StageContext::view`. Under a loading view and in a transition too, a hook whose UI belongs to the current scenes draws only in the view whose `current` is true. |
| `haylen.stage.overlay` | Once per frame that draws, above everything else, scene transitions and the error screen included. |
| `haylen.stage.endFrame` | Once per frame, last of all, even while the error screen shows. In a frame that draws, it runs after the frame is submitted. `StageContext::drawing` tells whether the frame draws, which one in the background or on a [dedicated server](../network/dedicated-server.md#what-the-server-is) does not, so a hook that finishes a picture returns without it and one that finishes other work, such as the network, always runs. |

The names of the stages are constants of the contract: `core::Stages` in C++, such as `core::Stages::kUpdate`, and `HAYLEN_STAGE_UPDATE` and its siblings in C. A plugin of C receives a `HaylenStageContext` whose header names its type, `HAYLEN_STAGE_CONTEXT_TYPE`, with the number of the frame, the seconds of the frame and of the fixed step, the view, a `HaylenScenesViewsView` of `haylen.scenes.Views` in the stages `render` and `ui` and none in the others, whether the frame draws and the stage that runs.

The hooks of one stage run in the order of the plugin set, which puts the built-in plugins first, unless a hook names other plugins in its `before` or `after`. A hook runs after the hooks of every plugin that its `after` names and before those of every plugin that its `before` names, built-in or not, and the hooks of one plugin keep the order of its definition. A hook that an order needs earlier runs just ahead of the hook that needs it, and every other hook keeps its place. An order that contradicts itself fails the check of the set with both plugins named.

```cpp
// The physics of the app steps its world before the built-in nodes of 3D read the transforms in the same frame.
definition.hook<&Physics::step>(haylen::core::Stages::kUpdate, {.before = {"haylen.nodes"}, .after = {}});
```

A plugin adds a stage of its own with `addStage`, which runs as one step inside a stage of the frame or inside another added stage, in the place that its `before` and `after` give it among the hooks of its parent. Other plugins hook it by its name, as they hook the stages of the frame. The check of the set fails on a stage that two plugins add, on a parent that does not exist and on a hook of a stage that no plugin adds.

```cpp
// Steps the world inside the fixed update, after the hooks of the nodes, and lets other plugins hook the step.
definition.addStage("app.physics.step", haylen::core::Stages::kFixedUpdate, {.before = {}, .after = {"haylen.nodes"}});
definition.hook<&Physics::step>("app.physics.step");
```

### Hooks added while the app runs

A plugin also adds hooks to a stage while the app runs, through the registry `haylen.core.StageHooks` of the contract, such as a tool that a person turns on or a system of a level that comes and goes with it. The function `add` takes the name of the stage, the placement with the id of the plugin and its `before` and `after`, the object of the hook, which implements `haylen.core.StageHook`, and an owner, whose end removes the hook. The hook takes its place among the hooks of the definitions by its own `before` and `after`, and otherwise runs after the other hooks of its plugin, or after every hook of the stage for a plugin that is not in the set. A stage takes the hooks that were added or removed since its last run when it next runs, so its order never changes while it runs, and a hook that leaves runs no more, also within the run of its stage. A stage that the frame does not have and an order that contradicts the other hooks fail with `invalid` and a sentence that names the plugins. Its function `run` receives the stage, the frame, the seconds of the frame and the fixed step. Scripts add their hooks with [`haylen.stages`](../lua-api/stages.md), as the plugin `haylen.lua`.

```cpp
// Moves the agents of a tool along their paths after the built-in navigation updates, while the person keeps the tool on.
class AgentTool final : public haylen::core::StageHookProvider {
  public:
    void run(const haylen::core::StageHookClient::Context& context) override {
        steer(context.delta);
    }
};

const haylen::core::StageHooksClient hooks(engine.findObject(haylen::core::Names::intern(haylen::core::StageHooksClient::kName)));
const std::array<HaylenString, 1> after{haylen::core::ContractValues::toC("haylen.navigation")};
const HaylenHandle handle = hooks.add(haylen::core::Stages::kUpdate, {.plugin = "app.tools", .before = {}, .after = after, .next = nullptr}, tool.getClient(), owner);
```

## A plugin of C

A plugin of C fills the definition with its own tables and functions, and keeps everything that the definition points to in its object until `release` frees it. This plugin is whole: it requires the log, provides a service of its own and hooks the update stage.

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

// The table of the service "c-counter.Counter", which other plugins call.
typedef struct CounterTable {
    uint64_t (*getUpdates)(void* self);
} CounterTable;

// What the plugin keeps for one engine. The definition points into it.
typedef struct CounterState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[1];
    HaylenStageHook stages[1];
    HaylenObject log;
    uint64_t updates;
} CounterState;

static HaylenString counterText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static uint64_t counterGetUpdates(void* self) {
    return ((const CounterState*)self)->updates;
}

// Runs once in each frame, and writes a line every 60 frames through the log that the engine handed over.
static HaylenResult counterUpdate(void* self, const HaylenStageContext* context, HaylenError* error) {
    CounterState* state = (CounterState*)self;
    const HaylenCoreLogTable* log = (const HaylenCoreLogTable*)state->log.table;
    char message[64];
    HaylenCoreLogRecord record;
    (void)context;

    state->updates += 1;
    if (state->updates % 60 != 0) {
        return HAYLEN_RESULT_OK;
    }

    snprintf(message, sizeof message, "The counter saw %llu frames.", (unsigned long long)state->updates);
    memset(&record, 0, sizeof record);
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
    record.message = counterText(message);
    return log->write(state->log.self, &record, error);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_counter(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

HaylenResult haylen_plugin_c_counter(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const CounterTable table = {counterGetUpdates};
    CounterState* state = (CounterState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = counterText("c-counter.Counter");
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = counterText(HAYLEN_CORE_LOG_SERVICE);
    state->requirements[0].resolved = &state->log;
    state->stages[0].stage = counterText(HAYLEN_STAGE_UPDATE);
    state->stages[0].run = counterUpdate;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = counterText("c-counter");
    definition->name = counterText("Counter of C");
    definition->version = counterText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 1;
    definition->stages = state->stages;
    definition->stageCount = 1;
    definition->self = state;
    definition->release = free;
    return HAYLEN_RESULT_OK;
}
```

Four things to know as you read it:

- A `HaylenObject` is a pair of pointers, `table`, the functions of a service, and `self`, the object that each of them takes first. So a call reads `log->write(state->log.self, ...)`.
- The engine writes the object of each requirement through its `resolved` before the plugin starts, so the hook finds the log ready.
- Every struct that a function of the contract takes starts with a `header`, whose `type` names the struct. Zero the struct and set the type before you fill the rest.
- A function that may fail returns a `HaylenResult` and writes its sentence into the `HaylenError` that it received.

To play it, make a folder with `haylen plugin new c-counter`, keep only `CMakeLists.txt` in its folder `engine/` and put the file there as `CounterPlugin.c`. The CMake project then compiles that one file:

```cmake
cmake_minimum_required(VERSION 3.28...4.4)
project(c-counter-engine LANGUAGES C CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-c-counter CounterPlugin.c)
target_link_libraries(haylen-plugin-c-counter PRIVATE haylen::native)
set_target_properties(haylen-plugin-c-counter PROPERTIES C_STANDARD 11 C_VISIBILITY_PRESET hidden)
```

In `plugin.json`, the engine part names this entry alone, `"engine": {"cmake": "engine", "entry": "haylen_plugin_c_counter"}`, and the folder `tests/` goes, since it tests the code that left. After `haylen plugin add c-counter my-app` and `haylen app run my-app`, the log says `The counter saw 60 frames.` soon after the start.

The test plugin of the engine in `engine/tests/data/contract/c-plugin/CounterPlugin.c` is a larger one, which also registers a type, publishes an event and counts its memory.

A C++ app that compiles the file into its own sources adds it to its plugin set by its id and its entry instead, as [the plugin set](#the-plugin-set) shows.

## Ids

A plugin id is words of lowercase letters, digits and dashes that start with a letter, joined by dots, such as `camera-scanner` or `my-studio.leaderboards`. The plugins of the engine take the prefix `haylen.` with their context, such as `haylen.audio` or `haylen.development`, and the name of a second plugin of a context after it, such as `haylen.platform.return-hold` and `haylen.lua.execution-budget`. Only the engine takes that prefix: `plugins::BuiltInPlugins` and the Lua layer add their plugins with `PluginSet::addBuiltIn`, and `PluginSet::add` refuses an id with the prefix, of a plugin of C++ or of an entry of C, with the problem `Reserved`. A plugin that replaces a part of the engine still provides or wraps the `haylen.` service of that part under an id of its own, as [replacing a built-in](#replacing-a-built-in) shows. The [API policy](../tools/api-policy.md#ids-and-names) lists the grammar of every other name of the contract.

```cpp
set.add(std::make_unique<Leaderboards>()); // An id such as "my-studio.leaderboards" joins the set.
set.add(std::make_unique<Audio>());        // An id such as "haylen.audio" throws "PluginSet::Error" with the problem "Reserved".
```

## The plugin set

The plugins of an engine form one `core::PluginSet`, which `Engine::createPlugins` builds before any plugin starts: the built-in plugins of the engine first, in the order that `plugins::BuiltInPlugins` adds them, then the [plugins of the app](#plugins-of-the-app) through their entries, then the plugins that the application adds in `Application::configurePlugins`, and then the removals and choices of the `engine` section of `haylen.json`. There the application adds plugins, removes built-ins and chooses the provider of a service that several plugins provide.

```cpp
class App final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override {
        set.add(std::make_unique<FrameCounter>());
        set.add("c-counter", &haylen_plugin_c_counter);
        set.remove("haylen.video");
    }

    void start(haylen::core::Engine& engine) override {
        const FrameCounter& counter = engine.getService<FrameCounter>();
        haylen::core::Log::info("The app starts at the frame {}.", counter.getFrames());
    }
};
```

The engine checks the whole set before the first plugin starts, and refuses it with `PluginSet::Error`, whose sentence names both sides of the problem and whose `getProblem` tells which one it is:

| Problem | What is wrong |
| --- | --- |
| `Entry` | The entry of a plugin failed to fill its definition or defined another plugin, or a plugin of C++ defines no id. |
| `Version` | A plugin was built for another version of the contract. |
| `Duplicate` | Two plugins have the same id. |
| `Unknown` | The app removed a plugin that the set does not hold. |
| `Choice` | The app chose a provider that the set does not hold or that does not provide the service. |
| `TwoProviders` | Two plugins provide one service and the app chose none of them. |
| `Missing` | Nothing provides a service that a plugin requires or wraps, or the set belongs to an [embedded app](../platform/embedded-apps.md), which does not reach it. |
| `EngineService` | A plugin of the process requires or wraps a service that only an engine or its plugins provide. |
| `Cycle` | Plugins require each other, or their wrappers stand before and after each other. |
| `Scope` | A plugin of the process is in the set of an engine, or a plugin of an engine in the set of the process. |
| `ProcessService` | A plugin of an engine provides or wraps a [service of the process](#services-of-the-process), which the engine takes before its plugins start. |
| `Stage` | A plugin hooks a stage or a launch phase that does not exist, or a plugin of an engine hooks a launch phase. |
| `Id` | A plugin id breaks the grammar of [ids](#ids). |
| `Reserved` | A plugin outside the engine takes the prefix `haylen.`, or a plugin that the engine adds as a built-in lacks it. |

### Removing and choosing plugins

An app removes plugins of the engine, adds the ones that are off by default and chooses providers in the `engine` section of `haylen.json` too, which the engine reads before any Lua runs, so a Lua app leaves out what it never uses without a line of C++. The plugins of `add` join the set at their places among the built-ins. The engine applies the rest of the section after `Application::configurePlugins`: it removes every plugin of `remove` and then chooses the plugin of each service of `choose`.

```json
{
  "engine": {"remove": ["haylen.physics3d", "haylen.video"], "choose": {"my-studio.Telemetry": "my-studio.cloud-telemetry"}}
}
```

A removal takes along the optional built-in plugins that build on the plugin, such as `haylen.physics2d.box2d`, the backend of Box2D, with `haylen.physics2d`. A choice keeps every provider of the service in the set, since the plugin that the app does not choose may provide other services, so an app that replaces a plugin of the engine removes it, and its program then holds none of its code. A removal of a plugin that neither the engine nor the app adds stops the app with a sentence that names `engine.remove`, and a choice of a plugin that does not provide the service fails the check of the set with the problem `Choice`. The Lua module of a removed plugin is left out with it, so `require('haylen.video')` in an app that removes `haylen.video` raises an error that names the plugin. When the app removed another plugin that this one builds on, the error names that one too, such as `The Lua module "haylen.graphics3d" needs the plugin "haylen.graphics3d", which builds on "haylen.gltf", and this app leaves both out. Take "haylen.gltf" out of "engine.remove" in "haylen.json".`, and `Engine::findPluginRemoval` tells C++ the same. Scripts read the section as `haylen.config.engine`, and the [manifest reference](../reference/haylen-json.md#content-native-libraries-the-engine-and-plugins) lists its keys.

A built-in plugin that cannot work without another one requires a service of it, so an app that removes only the other one stops at the check of the set, before any plugin starts, with a sentence that names both. The interface, for example, lays out its texts with the fonts of `haylen.text`, so an app that removes `haylen.text` removes `haylen.ui` and the other plugins that write text too. Every other built-in plugin works without what the app removes and leaves out only the part that needed it: the interface plays no sounds without `haylen.audio`, a video plays as a file without a sound track, the statistics count no voices, and an app without `haylen.scenes` draws its GUIs alone.

### Optional built-in plugins

Some built-in plugins carry code and libraries that many apps never use, so each one is a static library of its own that the app links only while it keeps the plugin. An app of 2D removes `haylen.gltf`, which the 3D renderer, the animation, the physics, the particles and the terrains of 3D build on, and `haylen.navigation3d`, so it ships without the rest of 3D and Jolt Physics, as every new app of `haylen app new` does without `--dimension 3d`, and an app that brings its own physics backend removes `haylen.physics2d.box2d` and ships without Box2D.

| Plugin | What it holds | Builds on |
| --- | --- | --- |
| `haylen.animation3d` | The skeletons, clips and animators of 3D. | `haylen.gltf` |
| `haylen.audio.miniaudio` | The decoders of WAV, FLAC and MP3 files. | `haylen.audio` |
| `haylen.audio.opus` | The decoder of Ogg Opus files. | `haylen.audio` |
| `haylen.audio.vorbis` | The decoder of Ogg Vorbis files. | `haylen.audio` |
| `haylen.gltf` | The reader of glTF files. | Nothing |
| `haylen.gltf.draco` | The encoder of Draco for the [exported 3D models](../3d/models.md#writing-nodes-into-a-glb-file). It is off by default. | `haylen.gltf` |
| `haylen.graphics3d` | The 3D renderer. | `haylen.gltf` and `haylen.animation3d` |
| `haylen.navigation2d` | The navigation meshes, paths and agents of 2D with the registry of the backends of navigation meshes. | Nothing |
| `haylen.navigation2d.delaunay` | The backend `delaunay` of 2D navigation, with its constrained Delaunay triangulation. | `haylen.navigation2d` |
| `haylen.navigation3d` | The navigation of 3D with its registry of backends. | Nothing |
| `haylen.navigation3d.recast` | The backend `recast` of 3D navigation, with Recast and Detour. | `haylen.navigation3d` |
| `haylen.net.webrtc` | The WebRTC connections of the [WebRTC sessions](../network/architecture.md#webrtc) of `haylen.net` on every platform but the web, whose browser brings its own, with the library of data channels. | Nothing |
| `haylen.particles2d` | The particles of 2D. | `haylen.physics2d` |
| `haylen.particles3d` | The particles and the trails of 3D. | `haylen.graphics3d`, `haylen.physics3d` and `haylen.procedural3d` |
| `haylen.physics2d` | The 2D physics worlds and their registry of backends. | Nothing |
| `haylen.physics2d.box2d` | The backend `box2d` of 2D physics, with Box2D. | `haylen.physics2d` |
| `haylen.physics3d` | The 3D physics worlds and their registry of backends. | `haylen.gltf` and `haylen.animation3d` |
| `haylen.physics3d.jolt` | The backend `jolt` of 3D physics, with Jolt Physics. | `haylen.physics3d` |
| `haylen.procedural3d` | The [generators of 3D content](../3d/procedural.md), such as solids of any form that players dig. | `haylen.graphics3d` |
| `haylen.procedural3d.manifold` | The [booleans of 3D meshes](../3d/procedural.md#cutting-and-joining-meshes), with the library Manifold. It is off by default. | `haylen.procedural3d` |
| `haylen.terrain3d` | The [terrains](../3d/terrain.md) of 3D with their level of detail, their component and their files, and the [tile maps](../3d/tile-maps.md) of 3D. | `haylen.graphics3d` |

A plugin that few apps need is off by default, and only an app that names it in `engine.add` links it and runs it. The players hold it like every optional plugin and start it only for such an app, so an app behaves the same in a player and once it is built. The reader of glTF files opens a model that Draco compressed in every app that keeps `haylen.gltf`, since the plugin holds the encoder alone:

```json
{
    "engine": {
        "add": ["haylen.gltf.draco"]
    }
}
```

The list takes nothing else: a plugin that the app has without it, a plugin that the engine does not have and one that `remove` names too each stop the build or the start of the app with a sentence that names it.

A program adds the optional plugins that it links through `core::AppPlugins::getBuiltIns`, which it defines once, as it defines `Application::create`, and a program that runs Lua adds their Lua modules through `lua::AppModules::getEntries`. Each entry makes its plugin with `AppPlugins::createBuiltIn<T>` or its module with `AppModules::create<T>`, and the engine places each plugin at its place among the built-ins. The generated project of an app defines both in its `HaylenAppPlugins.cpp` with the plugins that the `remove` of its `engine` section keeps and the ones that `add` names, so the link of the app takes none of the others and only the functions of their subsystems that a plugin it keeps calls, such as the shapes of 3D physics that the terrains hand to a physics world, and `haylen project inspect` lists them. The players, the tests and the benchmarks of a build of the engine link every optional plugin of the build. A Lua module of an optional plugin that the program does not link answers `require` with the error that names the plugin, as the module of a removed plugin does. A CMake project that builds its app itself names the plugins in [`PLUGINS`](../tools/embedding.md#the-plugins-of-an-app) of `haylen_add_app`, which writes both lists. A project that links plugins of its own defines the list itself:

```cpp
#include <array>
#include <span>

#include <haylen/2d/physics/Physics2DPlugin.hpp>
#include <haylen/2d/physics/box2d/Box2DPlugin.hpp>
#include <haylen/core/AppPlugins.hpp>

std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns() {
    static constexpr std::array<BuiltIn, 2> kBuiltIns{{{"haylen.physics2d", &createBuiltIn<haylen::physics2d::Physics2DPlugin>}, {"haylen.physics2d.box2d", &createBuiltIn<haylen::physics2d::box2d::Box2DPlugin>}}};
    return kBuiltIns;
}
```

An app that replaces a backend removes the built-in plugin that brings it and lists the plugin that brings its own. A plugin `acme-physics` whose engine part adds the backend `acme` to the registry `haylen.physics2d.Backends2D` replaces Box2D, and the app ships without Box2D:

```json
{
    "engine": {
        "remove": ["haylen.physics2d.box2d"]
    },
    "physics2d": {
        "backend": "acme"
    },
    "plugins": {
        "acme-physics": {"git": "https://example.com/acme-physics.git", "ref": "main"}
    }
}
```

The removal takes along every optional plugin that builds on the removed one, so removing `haylen.physics2d` removes `haylen.physics2d.box2d` and `haylen.particles2d` too, and removing `haylen.physics3d` removes `haylen.physics3d.jolt` and `haylen.particles3d`. The navigation and the terrains of 3D stay without the physics: the paths and the ground work as before, and the ground and the tiles then collide with nothing. Removing `haylen.procedural3d` removes `haylen.particles3d` as well, since the particles collide with the distance fields of `haylen.procedural3d`. A plugin that the set keeps and that requires a service of a removed plugin stops the start of the app with a sentence that names both plugins and the service, such as `The plugin "acme-water" requires the service "haylen.physics2d.Physics2D", which the plugin "haylen.physics2d" provides, and the app removes "haylen.physics2d". Keep "haylen.physics2d", or add a plugin that provides the service.`. A choice in `engine.choose` only picks which plugin provides a service, so the plugin that the app does not choose still links and keeps its other services, and only `engine.remove` takes the code of a plugin out of the app.

An app replaces a whole renderer the same way. It removes `haylen.graphics3d`, and a plugin draws the frames through [`haylen.graphics.FrameSources`](../graphics/rendering.md#frame-sources-of-plugins-of-any-language), with the images of `haylen.graphics.Textures` and `haylen.graphics.RenderTargets`. The plugin gives scripts its own `haylen.graphics3d` with the function `replace` of [`haylen.lua.Modules`](lua.md#a-module-of-a-plugin-of-any-language), so the scripts of the app keep the name that they require. The interface and the debug windows draw through the 2D renderer, so an app that removes `haylen.graphics2d` removes `haylen.ui` and `haylen.debug` too.

Each optional plugin builds while its CMake option `HAYLEN_PLUGIN_<ID>` is on, which it is by default, such as `HAYLEN_PLUGIN_PHYSICS3D_JOLT` for `haylen.physics3d.jolt`, as the [build guide](../tools/build.md) lists, and every SDK that `haylen sdk build` makes holds them all.

### Plugins of the app

A plugin of the app brings a plugin of the contract through the [`engine` part](../reference/plugin-json.md#parts) of its `plugin.json`, `{"cmake": "engine", "entry": "haylen_plugin_<id>"}`, whose CMake project in the folder `engine/` of the plugin builds it with its entry `haylen_plugin_<id>`. Every app links these parts in statically and lists them in `core::AppPlugins`, whose `getEntries` the executable defines once, as it defines `Application::create`, and every engine of the app adds them with `PluginSet::add` after the built-ins and before `Application::configurePlugins`. So the `remove` and `choose` of the `engine` section apply to them as to every plugin. The generated project of an app defines `getEntries` in its `HaylenAppPlugins.cpp` from the engine parts of its plugins, and a C++ project that builds its app itself defines it next to `create`:

```cpp
#include "haylen/core/AppPlugins.hpp"
#include "CounterPlugin.h"

std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    static constexpr std::array<Entry, 1> kEntries{Entry{.id = "c-counter", .entry = &haylen_plugin_c_counter}};
    return kEntries;
}
```

The players of the SDK, `haylen` and `haylen-headless`, link no plugin of an app, so their `getEntries` lists none. On the desktops they load the engine parts of the plugins of the app as shared libraries instead, from the file that `--plugins` names, which [`haylen app run`](../reference/commands.md#app-run) writes into the build folder of the app and [`haylen app build`](../reference/commands.md#app-build) reports with the target `player`:

```json
{"plugins": [{"id": "c-counter", "library": "libraries/libplugin-test.dylib", "entry": "haylen_plugin_c_counter", "scope": "engine", "chooses": [], "parameters": {"step": 2}}]}
```

A `library` without a folder of its own is relative to the folder of the list. The player loads each library when it starts, before the first launch phase, keeps it loaded for the rest of the process and adds the plugin of its entry to every engine after the plugins that the executable links in, or to the plugins of the process for an entry of the [process scope](#scopes). The kernel keeps what the program gives the process and the engines of its apps in `core::Kernel::Program`, the optional built-ins, the entries of the process scope and those of the engine scope, each those that the executable links in and then those of the libraries that the player loaded, and the [embedded apps](../platform/embedded-apps.md#development-and-plugins) of an app take from it the entries of the plugins that they list. A library that does not load, or that lacks its entry, stops the player with a sentence that names the plugin and the file. A release build links its plugins in and ignores `--plugins` with a warning.

Plugins start after the plugins that provide what they require, and otherwise in the order of the set, and they stop in reverse. A provider that stands later in the set, such as a plugin of the app that brings the audio output, starts right before the first plugin that requires it, and every other plugin keeps its place. So a plugin declares with `require` every service that its `start` reaches. The engine publishes `pluginStarted` with the id of each plugin after it started and `pluginStopped` after it stopped, so a plugin that started earlier hears the plugins that start after it.

## Services

A service is an object with a table of functions, named by a qualified name such as `haylen.core.Log`. A plugin provides a service with `provide`, and requires one with `require`, whose object the engine writes before the plugin starts. A required service without a provider fails the set, and an optional one, `PluginDefinition::Need::Optional`, leaves the object empty.

```cpp
void define(haylen::core::PluginDefinition& definition) override {
    definition.setId("app.analytics");
    definition.require(haylen::core::LogClient::kName, log);
    definition.require("my-studio.Telemetry", telemetry, haylen::core::PluginDefinition::Need::Optional);
}
```

The C++ layer gives every service of the contract a client class that calls its table and a provider class that implements it, such as `core::LogClient` and `core::LogProvider`. A plugin of C++ takes the client of a service of the engine with `Engine::getClient<T>()`, such as `engine.getClient<haylen::storage::ResumeStoreClient>()`, which throws when no plugin provides the service. A plugin of C++ also provides the object of a class as a source-only service named by the `kService` of the class, which only plugins built from the source of the engine find, through `Engine::getService<T>()`, which throws when no plugin provides it, or `Engine::findService<T>()`, which returns a null pointer. A plugin that finds a service which its definition does not declare copes with every answer, since the provider may start later than the plugin or be missing from the app, and it looks the service up when it uses it. Every built-in plugin is such a service, named after what it offers and never after the plugin, such as `haylen.graphics2d.Graphics2D`, which `engine.getService<haylen::graphics2d::Graphics2DPlugin>()` finds. A Lua binding reaches the engine of its state through `lua::Runtime::getEngine(L)` and finds a service from there.

Many services take objects of the plugin, such as a type of scenes, a layer of the UI or a module of particles, whose interface the plugin implements. A plugin writes only the functions that it has something to say about. The [contract reference](../reference/contract.md) marks each function that a provider may leave out as optional, with what the engine goes on with then, so a type of scenes that only draws holds one function:

```cpp
class CreditsScene final : public haylen::scenes::SceneTypeProvider {
  public:
    void render(HaylenHandle) override {
        painter.drawCredits();
    }

  private:
    CreditsPainter painter;
};
```

A provider in C leaves the pointer of such a function null, and one in Lua has no method of that name. The service refuses an object that lacks a function that it needs, of C and of Lua alike, with a sentence that names the function, as the [contract guide](../tools/contract.md) explains.

The kernel provides these services, which no plugin removes:

| Service | What it offers |
| --- | --- |
| `haylen.content.KeyProviders` | Adds providers of content keys under an owner, which every protected release of the process asks after the keys of its bootstrap, and removes them by their handles, as [keys that arrive later](../content/content.md#keys-that-arrive-later) describes. |
| `haylen.content.Stores` | Adds the stores of plugins under an owner, the last of which opens the files of the content store of the release that ships with the app in place of the store of the platform, and removes them by their handles, as [a store of a plugin](../content/content.md#a-store-of-a-plugin) describes. |
| `haylen.core.Applications` | Adds the kinds of apps that language runtimes run under an owner, which the `kind` of `haylen.json` names, and removes them by their handles, as [language runtimes](languages.md#a-runtime-of-c) describes. |
| `haylen.core.BackgroundTasks` | Adds the tasks that the system runs the app for in the background under an owner, each with an object of `haylen.core.BackgroundTask` that tells the system how the app finished it, holds the engine for them and expires them by their handles, as [background tasks](lifecycle.md#background-tasks) describes. |
| `haylen.core.Kernel` | The kernel of the process itself, for the plugins of C++. |
| `haylen.core.Lifetimes` | Makes the owners of the registrations of plugins and ends them, with every owner it made under them, and calls a callback of `addEndAction` once when an owner ends, so a registry ends the entries of the owner with it, while `removeEndAction` takes an action out before. A plugin that runs new code in the place of old code, such as one that brings another script language, marks the owner of the old code with `retire`, so the registries let the new code take its names, and with `cancelRetirement` when the new code failed and the old one stays. A registry of a plugin asks `isRetiring` for the owner of an entry before it refuses the name of the entry. |
| `haylen.core.Log` | Writes records into the log of the engine from any thread, with the plugin that writes them when it chains a `Context`, and hands every line to the sinks of plugins until their owners end. |
| `haylen.core.Memory` | Counts the memory that plugins allocate themselves by category, with its usage and its peak, which the statistics of the engine and `debug.stats` show. |
| `haylen.core.PluginParameters` | Answers the values of the parameters of the plugins whose engine parts the program holds, from the start of the process and before any package opens, as [the parameters of an engine part](../platform/plugins.md#the-parameters-of-an-engine-part) describe. |
| `haylen.core.Plugins` | The plugins of the set of the process and of the engine, in the order they start. |
| `haylen.core.Process` | Ends the process while it launches, as [the early exit](#the-early-exit) describes. |
| `haylen.gpu.DeviceRequests` | Adds the requesters of the GPU device under an owner, which the player asks for extensions, features, layers, the adapter and libraries before it creates the device of each graphics API, as [the creation of the device](../graphics/rhi.md#the-creation-of-the-device) describes. |
| `haylen.gpu.Devices` | Adds the factories of the GPU devices of a graphics API under an owner, over the devices of the build, so a plugin of the process brings a device of its own or wraps the one under it, as [a device of a plugin](../graphics/rhi.md#a-device-of-a-plugin) describes. |

Each engine provides these services to the plugins of the engine:

| Service | What it offers |
| --- | --- |
| `haylen.assets.Assets` | Loads, preloads and releases the assets of any type by path under an owner, makes one from bytes in memory, defines, loads and unloads groups of assets, and reads the value of an asset of a type of a plugin, as [asset types of plugins](../content/loading.md#asset-types-of-plugins) describes. |
| `haylen.assets.Types` | Adds the asset types of a plugin under an owner, each of which decodes a file into an asset on the task pool, names the assets it needs, finishes the asset on the frame thread and reloads it in place, hands out objects of the plugin or [textures of the engine](../content/loading.md#objects-of-the-engine-from-a-plugin), takes the place of a type of another plugin or of the engine, adds extensions that load as a type and converters that turn the files of other formats into those that a type reads, and removes them by their handles, as [asset types of plugins](../content/loading.md#asset-types-of-plugins) and [files of other formats](../content/loading.md#files-of-other-formats) describe. |
| `haylen.content.PackSources` | Adds the sources of packs of plugins under an owner, which the content manager asks for a pack that the device lacks before the content server, and removes them by their handles, as [packs](../content/content.md#packs) describes. |
| `haylen.core.App` | Quits, restarts, pauses and slows down the app, launches another one from it, and lists its launch arguments, as [the app from a plugin](lifecycle.md#the-app-from-a-plugin) describes. |
| `haylen.core.AppConfig` | Reads the [settings](../platform/plugins.md#settings-of-a-plugin) that `haylen.json` gives a plugin and the sections that the definitions of plugins read, each as JSON text. |
| `haylen.core.ErrorScreens` | Adds the screens of plugins under an owner, the last of which shows the error that stopped the app in place of the screen of the engine, and removes them by their handles, as [the error screen](architecture.md#the-error-screen) describes. |
| `haylen.core.Events` | Hears the events of the event bus by the ids of their types, with an owner, a priority and a channel, consumes the event that reaches a listener and publishes the events of the types of the plugin. |
| `haylen.core.Frames` | Asks for frames in an app that redraws on change, marks a frame incomplete and reads the marker of the frame and the stage that runs. |
| `haylen.core.Jobs` | Runs work on the task pool and the I/O pool, after other jobs or on serial queues, and hands how each job ended to its completion on the frame thread. |
| `haylen.core.Profiler` | Opens and closes the zones of a plugin in the profiler of the engine, and hands every zone that closes to the sinks of plugins. |
| `haylen.core.Snapshots` | Adds the parts of a plugin to the snapshots of a simulation under an owner, each of which saves, restores and discards its own state by step, saves, restores and compares the steps and marks the steps that play again, as [the pieces of a network model](../network/architecture.md#the-pieces-of-a-network-model) describe. |
| `haylen.core.SnapshotStores` | Makes snapshots for the further simulations of a plugin under an owner, each with parts and steps of its own, as [the snapshots of a closed model](../network/architecture.md#the-snapshots-of-a-closed-model) shows. |
| `haylen.core.StageHooks` | Adds hooks to the stages of the frame while the app runs under an owner, placed among the hooks of the definitions by their `before` and `after`, and removes them by their handles, as [hooks added while the app runs](#hooks-added-while-the-app-runs) describes. |
| `haylen.core.StartHolds` | Holds the start of the app with an owner, a reason and a bound, as [the start holds](architecture.md#resource-ownership) describe. |
| `haylen.core.Types` | Registers the types of a plugin with their properties, methods and events, and reads, writes and calls the members of any registered type, as [the types guide](types.md#types-of-plugins) describes. |
| `haylen.graphics.Presenter` | Brings each frame of the app onto the swapchains of its surfaces: it hears the markers of the frame, waits before the input of the next frame, takes the image of the screen and spare images where it asks for them, presents frames of its own and presents the frame, as [presenters](../graphics/rendering.md#presenters) describe. |
| `haylen.io.FileSystems` | Mounts the file systems of plugins by scheme under an owner, each of which reads the files of the addresses of its scheme, such as a file that the person picked, which load as assets by their addresses, and removes them by their handles, as [file systems of plugins](architecture.md#file-systems-of-plugins) describes. |
| `haylen.io.Files` | Reads the files of the app and of its plugins in ranges from any thread, with the mounts and the file systems over them, as [reading files from a plugin](architecture.md#reading-files-from-a-plugin) describes. |
| `haylen.io.Mounts` | Mounts packages of plugins, or folders and zip files of the disk by their paths, over the package of the app under an owner, such as a mod or the content that a user made, whose files cover the files of the same paths, and removes them by their handles, as [mounted packages](architecture.md#mounted-packages) describes. |
| `haylen.platform.Displays` | Adds, changes and removes the displays that a plugin shows the app on, such as the car display of CarPlay, which last for the whole process, and hands the engine their input, as [displays from plugins](../platform/displays.md#displays-from-plugins) describes. |
| `haylen.platform.SafeArea` | Reads the insets of the safe area of the window in framebuffer pixels, the safe area of the device or of its simulation widened by the edges that native views of plugins reserve, and publishes `SafeAreaChanged` once for every change that a frame finds. |

The built-in plugins provide these services to the plugins of the engine:

| Service | Plugin | What it offers |
| --- | --- | --- |
| `haylen.ai.BehaviorNodes` | `haylen.ai` | Adds kinds of behavior nodes by name under an owner, whose nodes keep their progress in the memory that their trees hold for them and tick their children through `haylen.ai.BehaviorTrees`, and removes them by their handles, as [kinds of nodes and shapes of curves](ai.md#kinds-of-nodes-and-shapes-of-curves) describes. |
| `haylen.ai.BehaviorTrees` | `haylen.ai` | Makes behavior trees from descriptions and the values of their blackboards under an owner, ticks and resets them, reads and writes their blackboards, and lets a node of a plugin tick its children and share the blackboard of its tree while it ticks, as [AI from plugins](ai.md#ai-from-plugins) describes. |
| `haylen.ai.CurveShapes` | `haylen.ai` | Adds shapes of response curves by name under an owner, which the considerations of utility selectors of every language name as their shape, and removes them by their handles, as [kinds of nodes and shapes of curves](ai.md#kinds-of-nodes-and-shapes-of-curves) describes. |
| `haylen.ai.InfluenceMaps` | `haylen.ai` | Makes influence maps under an owner, reads and writes their cells, samples them between cell centers, stamps, spreads, scales, fills and adds up their influence and finds the highest and the lowest cell around a point, as [AI from plugins](ai.md#ai-from-plugins) describes. |
| `haylen.ai.Perceptions` | `haylen.ai` | Makes the perceptions of agents under an owner, reports what their senses found, updates them by the time that passed and writes the targets that they perceived, lost and forgot and the records that they remember into sinks, and moves those records with the origin of a world, as [AI from plugins](ai.md#ai-from-plugins) describes. |
| `haylen.ai.StateMachines` | `haylen.ai` | Makes state machines under an owner whose states are objects of the plugin, changes and updates them and tells their current and previous states and the time in the current one, as [AI from plugins](ai.md#ai-from-plugins) describes. |
| `haylen.ai.UtilitySelectors` | `haylen.ai` | Makes utility selectors under an owner with a tolerance and a seed, takes their options and considerations with the shapes of the engine and of plugins, sets the inputs of the considerations, and scores and chooses, as [AI from plugins](ai.md#ai-from-plugins) describes. |
| `haylen.animation.BlendNodes` | `haylen.animation` | Adds blend nodes by name under an owner, which set the weights of the layers of the animators that blend with them in every update from the parameter of each animator through a view of their weights, and removes them by their handles, as [tracks and blend nodes of plugins](../2d/animation.md#tracks-and-blend-nodes-of-plugins) describes. |
| `haylen.animation.StateGraphPlayers` | `haylen.animation` | Makes the players of the characters that plugins animate by themselves, sets the parameters and fires the triggers of the players of state graphs on the characters of both dimensions, moves them, enters states and travels to them, tells where they stand and calls listeners on their changes of state, as [state graphs from plugins](animation.md#state-graphs-from-plugins) shows. |
| `haylen.animation.StateGraphs` | `haylen.animation` | Makes the state graphs of plugins from the JSON of an `.animgraph` file, tells their states and parameters, takes those of scripts and of files by handles and hands them to scripts, as [state graphs from plugins](animation.md#state-graphs-from-plugins) shows. |
| `haylen.animation.Tracks` | `haylen.animation` | Adds tracks by name under an owner, whose keys the clips of characters carry and which receive the value of each of their targets that every animator mixed in every update, and removes them by their handles, as [tracks and blend nodes of plugins](../2d/animation.md#tracks-and-blend-nodes-of-plugins) describes. |
| `haylen.animation2d.Animators2D` | `haylen.animation2d` | Reaches the animators of the 2D nodes by the keys of their trees and nodes: gives them their skeletons, adds, fades and removes their layers and skeleton modifiers, sets their blend with its parameter, makes the players of [state graphs](animation.md#state-graphs-from-plugins), hands over the bones of their skeletons, reads their poses in one call and makes the part of the [snapshots](../network/architecture.md#the-snapshots-of-a-closed-model) that saves one, as [animators from plugins](../2d/animation.md#animators-from-plugins) shows. |
| `haylen.animation2d.SkeletonModifiers2D` | `haylen.animation2d` | Adds the kinds of 2D skeleton modifiers of plugins by name under an owner, which the descriptions of `animator:addModifier` name and which move the bones of a character after its clips, and removes them by their handles, as [animators from plugins](../2d/animation.md#animators-from-plugins) shows. |
| `haylen.animation2d.Skeletons2D` | `haylen.animation2d` | Makes the 2D skeletons of plugins from the JSON of a `.skeleton2d` file over an atlas, takes those of scripts and of files by handles and hands them to scripts, as [animators from plugins](../2d/animation.md#animators-from-plugins) shows. |
| `haylen.animation2d.SpriteAnimators2D` | `haylen.graphics2d` | Plays the sprite animations of atlases by name, moves them by seconds or ticks, shows their frames in the `sprite2d` components of nodes or tells the frame to a plugin that draws it, hands over its boxes and points, tells of its frames, events and ends, and makes the players of [state graphs](animation.md#state-graphs-from-plugins), as [sprite animators from plugins](../2d/animation.md#sprite-animators-from-plugins) shows. |
| `haylen.animation2d.SpriteAtlases2D` | `haylen.animation2d` | Makes the sprite atlases of plugins from a texture, frames and animations, takes those of scripts and of files by handles and hands them to scripts, as [animators from plugins](../2d/animation.md#animators-from-plugins) shows. |
| `haylen.animation3d.Animators3D` | `haylen.animation3d` | Reaches the animators of the 3D nodes by the keys of their trees and nodes: gives them their skeletons and clips, crossfades between the clips, adds, fades and removes layers and skeleton modifiers, slows and speeds them up evenly, sets the blend and the root motion, makes the players of [state graphs](animation.md#state-graphs-from-plugins), hands over the bones, reads the poses in one call and makes the part of the [snapshots](../network/architecture.md#the-snapshots-of-a-closed-model) that saves one, as [animators from plugins](../3d/animation.md#animators-from-plugins) shows. |
| `haylen.animation3d.Clips3D` | `haylen.animation3d` | Makes the 3D clips of plugins from tracks and events in memory, takes those of scripts by handles and hands them to scripts, as [animators from plugins](../3d/animation.md#animators-from-plugins) shows. |
| `haylen.animation3d.SkeletonModifiers3D` | `haylen.animation3d` | Adds the kinds of skeleton modifiers of plugins by name under an owner, which the descriptions of `animator:addModifier` name and which move the bones of a character after its clips, and removes them by their handles, as [modifiers of plugins](../3d/animation.md#modifiers-of-plugins) shows. |
| `haylen.animation3d.Skeletons3D` | `haylen.animation3d` | Makes the 3D skeletons of plugins from their bones, takes those of scripts and of models by handles and hands them to scripts, as [animators from plugins](../3d/animation.md#animators-from-plugins) shows. |
| `haylen.animation3d.TimelinePlayers3D` | `haylen.animation3d` | Plays the timelines of cinema scenes on the nodes under a root: plays, pauses, stops and moves them to a time, sets their speed and their loop, tells the camera of the moment and calls listeners on their events, their end and their cuts, as [timelines from plugins](../3d/animation.md#timelines-from-plugins) shows. |
| `haylen.animation3d.Timelines3D` | `haylen.animation3d` | Makes the timelines of plugins from the JSON of a `.timeline` file, replaces their content while they play, reads everything that a timeline holds, takes those of scripts and of files by handles and hands them to scripts, as [timelines from plugins](../3d/animation.md#timelines-from-plugins) shows. |
| `haylen.audio.Decoders` | `haylen.audio` | Adds the decoders of sound formats of plugins under an owner, which answer before the decoders of the engine, removes them by their handles and opens a file as a stream of frames through every decoder, as [the mixer for plugins of any language](../audio/audio.md#the-mixer-for-plugins-of-any-language) describes. |
| `haylen.audio.Effects` | `haylen.audio` | Makes the effects of the engine, such as a reverb, an echo or a filter, by the names of their kinds and options, lends them to the mixer, hands them out as objects whose options `haylen.core.Types` sets and tweens animate, and reads the spectrum of an analyzer, as [effects of the engine from plugins](../audio/audio.md#effects-of-the-engine-from-plugins) shows. |
| `haylen.audio.Mixer` | `haylen.audio` | Plays the sounds of plugins and of the engine, changes voices, buses, limits, the listener and the spatialization, adds effects, puts a spatializer and a head for binaural sound in place, reads the output and opens taps of the mix, as [the mixer for plugins of any language](../audio/audio.md#the-mixer-for-plugins-of-any-language) describes. |
| `haylen.audio.Session` | `haylen.audio` | Combines the requests of owners, such as a plugin that plays a call or a video of its own, into the one audio session of the app, tells the session that holds and how far the mixer yields, and removes a request by its handle, as [the audio session](../audio/audio.md#the-audio-session) describes. |
| `haylen.audio.Sounds` | `haylen.audio` | Turns the value of a `sound` asset into the object that the mixer plays, makes sounds, decoded or streamed, of files that a plugin holds, and hands sounds out as objects of the type `Sound`, as [sound files from plugins](../audio/audio.md#sound-files-from-plugins) shows. |
| `haylen.content.Downloads` | `haylen.content` | Tells whether an asset or a preload group is on the device, brings assets before the app needs them and checks for, installs and applies the updates of the content, as [the downloads from a plugin](../content/content.md#the-downloads-from-a-plugin) describes. |
| `haylen.content.Transport` | `haylen.content.http` | Downloads whole files and byte ranges of the content for the content manager, which reports each download through a callback on the frame thread and which a plugin of the network of its platform provides in its place, as [a transport of a plugin](../content/content.md#a-transport-of-a-plugin) describes. |
| `haylen.content.UpdateScreens` | `haylen.content` | Adds the screens of plugins under an owner, the last of which shows the content that the start of the app waits for in place of the screen of the engine, and removes them by their handles, as [the update screen](../content/content.md#the-update-screen) describes. |
| `haylen.conversation.Conversations` | `haylen.conversation` | Walks through conversations under an owner from the text of their documents, reads their lines, choices and variables, the node that they stand in and how often they came to one, advances and chooses, takes the commands they ran and saves and restores them by their handles. |
| `haylen.conversation.Functions` | `haylen.conversation` | Adds the functions that the expressions of conversations call by name under an owner, and removes them by their handles. |
| `haylen.conversation.StepTypes` | `haylen.conversation` | Adds the kinds of steps that conversations name by their keys under an owner, which run in their places in the walks and set variables, and removes them by their handles. |
| `haylen.debug.Console` | `haylen.debug` | Runs a line of the [developer console](../tools/developer-tools.md#the-developer-console) and gives what it answers. |
| `haylen.debug.ConsoleCommands` | `haylen.debug` | Adds the commands of the developer console by name with their arguments under an owner, and removes them by their handles, as [the developer console](../tools/developer-tools.md#the-developer-console) describes. |
| `haylen.debug.Drawings` | `haylen.debug` | Adds the drawers of debug drawings by name under an owner, turns drawings on and off and tells whether one is on, as [debug drawings](../tools/developer-tools.md#debug-drawings) describes. |
| `haylen.debug.Inspector` | `haylen.debug` | Shows and hides the inspector, lists the values under a path and edits one, as [the inspector](../tools/developer-tools.md#the-inspector) describes. |
| `haylen.debug.InspectorRoots` | `haylen.debug` | Adds the roots of plugins to the inspector by name under an owner, each of which lists and edits the values under it, such as those of the runtime of another language, and removes them by their handles, as [the inspector](../tools/developer-tools.md#the-inspector) describes. |
| `haylen.debug.Monitors` | `haylen.debug` | Adds the numbers that the [statistics](../tools/developer-tools.md#statistics) sample once in every frame by name under an owner, and removes them by their handles. |
| `haylen.debug.Statistics` | `haylen.debug` | Hands a plugin the numbers of the [statistics](../tools/developer-tools.md#the-statistics-of-a-plugin), such as the draw calls and the memory of the GPU, each with its name and its unit. |
| `haylen.debug.Windows` | `haylen.debug` | Adds windows of the debug tools, which show above the GUIs of the app next to the statistics and the inspector, under an owner, and removes them by their handles. |
| `haylen.gltf.Extensions3D` | `haylen.gltf` | Adds the extensions of glTF that plugins read themselves by name under an owner, each with a reader that receives its data in every file that uses it and unpacks bytes into the accessors of the file, and removes them by their handles, as [extensions that hold packed data](../3d/gltf.md#extensions-that-hold-packed-data) shows. |
| `haylen.gpu.Device` | `haylen.graphics` | Reads the graphics API that the GPU device of the app draws through, the shader language it runs, what it can do and the tool that captures its frames, and hands out the device itself, on which a plugin makes objects and records passes, draws and dispatches in the frames of the app, as [the device of the app](../graphics/rhi.md#the-device-of-the-app) shows. |
| `haylen.gpu.NativeInterop` | `haylen.graphics` | Reads the objects of the graphics API behind the GPU device and its images and buffers, and opens native scopes between the passes of a frame or inside a pass, whose commands of the graphics API a plugin records itself, as [native scopes](../graphics/rhi.md#native-scopes) describes. |
| `haylen.graphics.FrameSources` | `haylen.graphics` | Adds the frame sources of plugins under an owner, whose entries the frame composer orders with the canvases of 2D and the views of 3D and hands back to them in the passes of the frame, and removes them by their handles, as [frame sources of plugins of any language](../graphics/rendering.md#frame-sources-of-plugins-of-any-language) describes. |
| `haylen.graphics.ImageDecoders` | `haylen.graphics` | Adds the decoders of image formats of plugins under an owner, which answer before the decoders of the engine for the files whose first bytes they recognize, removes them by their handles, and reads the size and decodes the pixels of a file through every decoder, as [image formats of plugins](../graphics/rendering.md#image-formats-of-plugins) describes. |
| `haylen.graphics.OutputTaps` | `haylen.graphics` | Adds the taps of plugins under an owner, which hear the image of every output of every frame as an id of the native interop before it reaches its surface, and removes them by their handles, as [taps of outputs](../graphics/rendering.md#taps-of-outputs) describes. |
| `haylen.graphics.Readbacks` | `haylen.graphics` | Copies the pixels of a texture or of a render target back to the CPU and hands them to a callback in a later frame, as [textures of plugins](../graphics/rendering.md#textures-of-plugins-of-any-language) describe. |
| `haylen.graphics.RenderTargets` | `haylen.graphics` | Makes the render targets of plugins under an owner, whose colors and depth draws sample as textures, and hands them to scripts and back, as [textures of plugins](../graphics/rendering.md#textures-of-plugins-of-any-language) describe. |
| `haylen.graphics.Textures` | `haylen.graphics` | Makes the textures of plugins under an owner from pixels, from the files of images or as views, changes their pixels by regions, shows buffers of the platform in them and hands them to scripts and back, as [textures of plugins](../graphics/rendering.md#textures-of-plugins-of-any-language) describe. |
| `haylen.graphics.VectorFormats` | `haylen.graphics` | Adds the formats of vector images of plugins under an owner, which answer before the reader of SVG of the engine for the files that they recognize, and removes them by their handles, as [vector formats of plugins](../2d/graphics.md#vector-formats-of-plugins) describes. |
| `haylen.graphics.VideoDecoders` | `haylen.video` | Adds the decoders of video formats of plugins under an owner, which open the files whose first bytes they recognize before the decoders of the platform, removes them by their handles, and opens a reader of any video file through every decoder, as [video formats of plugins](../graphics/video.md#video-formats-of-plugins) describes. |
| `haylen.graphics.Videos` | `haylen.video` | Plays the videos of the app into textures under an owner, with their sound, their state and what they tell, as [videos from a plugin](../graphics/video.md#from-a-plugin) describes. |
| `haylen.graphics2d.AnimatedBatches2D` | `haylen.graphics2d` | Makes crowds of sprites of one texture that play the animations of atlases, adds, moves and removes their sprites in bulk through floats, moves them by seconds or ticks, draws them into the open canvas in one call, tells which animations ended and makes the players of [state graphs](animation.md#state-graphs-from-plugins) of single sprites, as [animated batches from plugins](../2d/animation.md#animated-batches-from-plugins) shows. |
| `haylen.graphics2d.Canvases2D` | `haylen.graphics2d` | Begins the canvases of plugins in the 2D renderer, of the screen, of a world through a camera or of a render target of `haylen.graphics.RenderTargets`, and draws a draw list into the canvas that is open in one call, in the order it recorded or as one thing in the order and the light of the canvas, as [draw lists of plugins of any language](../2d/graphics.md#draw-lists-of-plugins-of-any-language) describes. A canvas of a world or of a target may be lit, with the lights and the occluders of the plugin. |
| `haylen.graphics2d.DrawLists2D` | `haylen.graphics2d` | Makes the draw lists of plugins under an owner, command buffers that record shapes, glass, boxes with their borders and shadows, polygons, lines, the paths of `haylen.graphics2d.Paths2D`, texts, textures of `haylen.graphics.Textures`, meshes and the newest frames of the video streams of plugins with the clips, fades and filters around them once, and clears and releases them by their handles. |
| `haylen.graphics2d.Drawables2D` | `haylen.graphics2d` | Gives the components of plugins in the group `drawable2d` of 2D nodes the draw list that each one shows, which its tree replays in the order of the nodes with the culling, the picks and the pointers of the built-in ones, as [drawings of components](../2d/nodes.md#drawings-of-components) describes. |
| `haylen.graphics2d.Materials2D` | `haylen.graphics2d` | Makes the materials of plugins from their own shaders under an owner, sets their uniforms and textures by name and releases them, which the shapes, images and meshes of `haylen.graphics2d.DrawLists2D` take by their handles, as [draw lists of plugins of any language](../2d/graphics.md#draw-lists-of-plugins-of-any-language) describes. |
| `haylen.graphics2d.Paths2D` | `haylen.graphics2d` | Makes the paths of plugins from lists of moves, lines, curves, arcs and closes under an owner, which `haylen.graphics2d.DrawLists2D` fills and strokes by their handles and which keep their triangles between draws, replaces their outlines, traces polygon shapes into them, tells their bounds, writes their outlines as lines and releases them, as [paths of plugins](../2d/graphics.md#paths-of-plugins) describes. |
| `haylen.graphics2d.PolygonShapes2D` | `haylen.graphics2d` | Makes the rounded polygons of plugins and the morphs between them under an owner, which the shapes and boxes of `haylen.graphics2d.DrawLists2D` take as their form by their handles, moves the progress of a morph, tells whether a point lies inside one, and releases them, as [rounded polygons and morphs](../2d/graphics.md#rounded-polygons-and-morphs) describes. |
| `haylen.graphics2d.TileMaps2D` | `haylen.graphics2d` | Draws the maps that a plugin holds through `haylen.tiled.Maps2D` into the open canvas, whole or by layer, with their animated tiles, and follows every change of a cell, as [maps from plugins](../2d/tiled.md#maps-from-plugins) shows. |
| `haylen.graphics3d.Antialiasings3D` | `haylen.graphics3d` | Adds antialiasing methods of plugins under a name and an owner, which the cameras that name them run on the light of their views between its passes with the images of the view as ids of the native interop, and removes them by their handles. |
| `haylen.graphics3d.BehaviorOperations3D` | `haylen.graphics3d` | Adds the operations of the glTF extensions of plugins under an owner, which the nodes of the behavior graphs of models run in every copy, and removes them by their handles, as [operations of plugins](../3d/behaviors.md#plugins-of-any-language) describes. |
| `haylen.graphics3d.CameraControls3D` | `haylen.graphics3d` | Adds kinds of camera control of plugins under a name and an owner, which apps make by their names and which move their cameras from the input of each frame, and removes them by their handles, as [controls of plugins](../3d/cameras.md#controls-of-plugins) describes. |
| `haylen.graphics3d.Cameras3D` | `haylen.graphics3d` | Makes the cameras of plugins under an owner, starting from the camera of the app, moves and changes them, and hands them to scripts and back, as [scenes of plugins](../3d/rendering.md#scenes-of-plugins) describe. |
| `haylen.graphics3d.GuiPanels3D` | `haylen.graphics3d` | Returns the surface of the panel of a 3D node, where plugins mount GUIs, and goes between the points of the surface and of the world, as [panels on nodes](../3d/world-guis.md#on-nodes) describes. |
| `haylen.graphics3d.Materials3D` | `haylen.graphics3d` | Makes the materials of 3D of plugins under an owner, with a surface shader or a raw shader from its bytes or with the standard surface and its textures, changes them while they draw, sets the uniforms and the textures of their shaders by name, and hands them to scripts and back, as [scenes of plugins](../3d/rendering.md#scenes-of-plugins) describe. |
| `haylen.graphics3d.Meshes3D` | `haylen.graphics3d` | Makes the meshes of plugins under an owner from their vertices and indices, with levels of detail and morph targets, changes the ranges of dynamic ones, joins, welds and simplifies them and gives them levels of detail on worker threads, and hands them to scripts and back, as [scenes of plugins](../3d/rendering.md#scenes-of-plugins) describe. |
| `haylen.graphics3d.Models3D` | `haylen.graphics3d` | Makes the models of plugins under an owner from meshes and materials or from the bytes of a glTF file, places them in trees of nodes, and hands them to scripts and back, as [scenes of plugins](../3d/rendering.md#scenes-of-plugins) describe. |
| `haylen.graphics3d.Parameters3D` | `haylen.graphics3d` | Sets the parameters of the scene, which the uniform blocks `scene_<collection>` of the shaders of 3D read, as [parameters that materials share](../3d/surfaces.md#parameters-that-materials-share) describes. |
| `haylen.graphics3d.Passes3D` | `haylen.graphics3d` | Adds passes under a name and an owner, which draw the mesh instances of their layers once more with a material of `haylen.graphics3d.Materials3D`, and removes them by their handles, as [plugins of any language](../3d/rendering.md#plugins-of-any-language) describes. |
| `haylen.graphics3d.PickSources3D` | `haylen.graphics3d` | Adds sources of picks under a name and an owner, which tell the inspector where the instances that a plugin drives stand and move them, and removes them by their handles, as [places that a script or a plugin keeps](../3d/gizmos.md#places-that-a-script-or-a-plugin-keeps) describes. |
| `haylen.graphics3d.PostEffects3D` | `haylen.graphics3d` | Adds effects of the post chain under a name and an owner, each a shader from its bytes that runs at a stage of the chain of the cameras that name it, sets their uniforms by name and removes them by their handles. |
| `haylen.graphics3d.RenderWorlds3D` | `haylen.graphics3d` | Makes render worlds under an owner, or takes the one of a tree of nodes, puts meshes, models and lights into them, moves many instances in one call, and changes and removes them by their handles, as [scenes of plugins](../3d/rendering.md#scenes-of-plugins) describe. |
| `haylen.graphics3d.ToneMappings3D` | `haylen.graphics3d` | Adds tone mappings under a name and an owner, each a shader from its bytes that the cameras that name it map their light with, and removes them by their handles. |
| `haylen.graphics3d.ViewEffects3D` | `haylen.graphics3d` | Adds effects of the screen of plugins under a name and an owner, which the views whose cameras name them run on their surfaces before those light themselves, and removes them by their handles, as [effects of plugins of any language](../3d/post-processing.md#effects-of-plugins-of-any-language) describes. |
| `haylen.graphics3d.Views3D` | `haylen.graphics3d` | Draws a render world with a camera of a plugin into the screen or into a render target of `haylen.graphics.RenderTargets`, as [scenes of plugins](../3d/rendering.md#scenes-of-plugins) describe. |
| `haylen.input.ActionMaps` | `haylen.input` | Makes action maps under an owner, reaches the default map of the app under the handle 0, the maps of users and those that scripts hand over, loads, defines and saves their actions, contexts and devices, reads one action or every action in one call, plays playbacks into them and calls listeners as actions go down and up, as [action maps from plugins](../input/input.md#action-maps-from-plugins) describes. |
| `haylen.input.ActionSources` | `haylen.input` | Adds the sources of actions of plugins under an owner, each standing in for the bindings of an action to the controls of some layouts of devices, which the input reads in every frame before the action maps, and removes them by their handles, as [sources of actions](../input/input.md#sources-of-actions) describes. |
| `haylen.input.Devices` | `haylen.input` | Adds input devices of a layout, such as a wheel or a pair of pedals, with their named controls under an owner, takes the values of their controls from any thread and runs their rumble, and removes them by their handles, as [devices of plugins](../input/input.md#devices-of-plugins) describes. |
| `haylen.input.Filters` | `haylen.input` | Adds filters under an owner, which hear each key, character, movement of the mouse, scroll and finger as it arrives, before the input, the UI and the app read it, keep the presses they take until their release, and leave by their handles, as [the order of the input](../input/input.md#the-order-of-the-input) describes. |
| `haylen.input.GamepadMappings` | `haylen.input` | Adds mappings under an owner that tell how the gamepads of a maker, or of one product of it, label their face buttons from their USB ids, before the labels that their system reports, and removes them by their numbers, as [gamepads](../input/input.md#gamepads) describes. |
| `haylen.input.GlyphSets` | `haylen.input` | Adds sets of glyphs under an owner, which answer the image of a control for the binding and the gamepad that a prompt names, from the set added last to the first, and finds the image of a control for a prompt that the plugin draws itself, as [prompts for the last device](../input/input.md#prompts-for-the-last-device) describes. |
| `haylen.input.Playbacks` | `haylen.input` | Makes playbacks of the recordings of plugins under an owner, tells where each one stands with the buttons of its players and the hash of the step, moves it to the next step or to any other, and releases it by its handle, as [recording and replay](../input/input.md#recording-and-replay) describes. |
| `haylen.input.Recognizers` | `haylen.input` | Adds recognizers of gestures under an owner, which read the fingers and the mouse of every frame in the units of the design and emit the gestures of the types they name, which join the taps, swipes and pinches of the engine in the gestures that the app reads, and calls listeners for every gesture, as [gestures](../input/input.md#gestures) describes. |
| `haylen.input.Recordings` | `haylen.input` | Makes recordings of the buttons of every player on every fixed step under an owner, writes their steps with an optional hash of the state of the app, turns them into bytes and back, and releases them by their handles, as [recording and replay](../input/input.md#recording-and-replay) describes. |
| `haylen.input.Settings` | `haylen.input` | Changes the dead zone of the gamepads, the speed of the scrolls, the limits of the gestures and whether the mouse and a finger stand in for each other under an owner, over the values of the app until the owner ends, tells the values that act now and which kind of device the player used last, as [settings for a while](../input/input.md#settings-for-a-while) describes. |
| `haylen.input.Triggers` | `haylen.input` | Adds the triggers of plugins by name under an owner, which the actions of the action maps name as the type of their trigger and which turn the bindings of each action into its presses in every update with one number that the map keeps for the action, and removes them by their handles, as [triggers and contexts](../input/input.md#triggers-and-contexts) describes. |
| `haylen.input.Users` | `haylen.input` | Adds the users of a local multiplayer app under an owner, each paired with the keyboard, the mouse, one gamepad and the virtual controls that no other user holds, pairs them again, tells which user holds a gamepad and publishes `UserDeviceLost` and `UserDeviceRegained` when the gamepad of a user leaves and comes back, as [local multiplayer](../input/input.md#local-multiplayer) describes. |
| `haylen.input.VirtualGamepads` | `haylen.input` | Adds virtual gamepads under an owner, which the app reads as any gamepad at the first free index, takes the whole state of each from any thread, hands it the rumbles that the app sends and removes them by their handles, as [virtual gamepads](../input/input.md#virtual-gamepads) describes. |
| `haylen.lighting2d.Lighting2D` | `haylen.graphics2d` | Tells the light that the `light2d` components of a 2D node tree leave at a point behind its `occluder2d` components. |
| `haylen.lighting3d.LightProbes3D` | `haylen.graphics3d` | Makes the baked light of the probes of a grid under an owner from the numbers of a plugin, gives it to the component of a grid and hands it to scripts and back, as [baked light of plugins](../3d/light-probes.md#baked-light-of-plugins) describes. |
| `haylen.lighting3d.LightProfiles3D` | `haylen.graphics3d` | Makes the profiles of lights under an owner from the shares of a plugin or from the text of an IES file and hands them to scripts and back, as [baked light of plugins](../3d/light-probes.md#baked-light-of-plugins) describes. |
| `haylen.localization.CatalogSources` | `haylen.localization` | Adds sources of texts under an owner, which the engine asks for every language that becomes the current or the fallback language and whose delivered texts lie over the texts of the package, and removes them by their handles. |
| `haylen.localization.Catalogs` | `haylen.localization` | Adds languages, reads the current and the fallback language and the added languages, picks a language or follows the system again, tells the direction of a language, fills the text of a key with its arguments, finds the file of an asset in the current language, counts the revision of the texts and publishes `LanguageChanged` with every change of the current language. |
| `haylen.localization.PluralRules` | `haylen.localization` | Adds the plural rules of languages under an owner, which pick the plural forms of the texts of the language and of the languages under it in place of the rules of the engine, and removes them by their handles. |
| `haylen.lua.Autoloads` | `haylen.lua` | Adds the Lua modules of plugins that live as long as the app under an owner, and removes them by their handles, as [autoloads of plugins](lua.md#autoloads-of-plugins) describes. |
| `haylen.lua.Modules` | `haylen.lua` | Adds the Lua modules of plugins, of Lua source or of objects of registered types, by name under an owner, puts one in front of a module of the engine, which it calls, and removes them by their handles, as [a module of a plugin of any language](lua.md#a-module-of-a-plugin-of-any-language) describes. |
| `haylen.lua.Searchers` | `haylen.lua` | Adds the searchers that `require` asks for a module that nothing else has under an owner, and removes them by their handles, as [searchers of modules](lua.md#searchers-of-modules) describes. |
| `haylen.lua.Services` | `haylen.lua` | Publishes objects of registered types for scripts by name under an owner, and removes them by their handles, as [services for scripts](lua.md#services-for-scripts) describes. |
| `haylen.navigation2d.Agents2D` | `haylen.navigation2d` | Reaches the agents of the 2D nodes by the keys of their trees and nodes: sends them to a point, steers and stops them, lets them go on over a link, sets their filter and tells what they do, as [meshes of the app from plugins](../2d/navigation.md#meshes-of-the-app-from-plugins) shows. |
| `haylen.navigation2d.Backends2D` | `haylen.navigation2d` | Adds the backends of 2D navigation of plugins by name under an owner, which the key `navigation2d.backend` of `haylen.json` picks for new meshes, finds a backend by its name, the built-in `delaunay` among them, and removes a backend, whose meshes keep working, as [backends](../2d/navigation.md#backends) describes. |
| `haylen.navigation2d.NavMeshes2D` | `haylen.navigation2d` | Finds the mesh and the crowd that a world of nodes holds under a name, gives a world a mesh, shares the meshes and the crowds of 2D that somebody hands a plugin as objects of the registered types `NavMesh2D` and `Crowd2D`, such as the asset of a `.navmesh2d` file, and hands out the ones that the plugin made as such objects, as [meshes of the app from plugins](../2d/navigation.md#meshes-of-the-app-from-plugins) shows. |
| `haylen.navigation3d.Agents3D` | `haylen.navigation3d` | Reaches the agents of the 3D nodes by the keys of their trees and nodes: sends them to a point, steers and stops them, lets them go on over a link, sets their filter and tells what they do, as [meshes and agents of the app from plugins](../3d/navigation.md#meshes-and-agents-of-the-app-from-plugins) shows. |
| `haylen.navigation3d.Backends3D` | `haylen.navigation3d` | Adds the backends of 3D navigation of plugins by name under an owner, which the key `navigation3d.backend` of `haylen.json` picks for new meshes, finds a backend by its name, the built-in `recast` among them, and removes a backend, whose meshes keep working, as [backends](../3d/navigation.md#backends) describes. |
| `haylen.navigation3d.NavMeshes3D` | `haylen.navigation3d` | Finds the mesh, the crowd and the origin that a world of nodes holds under a name, gives a world a mesh, shares the meshes and the crowds of 3D that somebody hands a plugin as objects of the registered types `NavMesh3D` and `Crowd3D`, such as the asset of a `.navmesh3d` file, and hands out the ones that the plugin made as such objects, as [meshes and agents of the app from plugins](../3d/navigation.md#meshes-and-agents-of-the-app-from-plugins) shows. |
| `haylen.net.Authenticators` | `haylen.net` | Adds the ways to sign the player in by name under an owner, finds one by its name and removes them by their handles, as [authenticators of plugins](../network/architecture.md#authenticators-of-plugins) describes. |
| `haylen.net.ConnectTokens` | `haylen.net` | Makes the keys of a backend and signs and verifies the tokens that let a player join a UDP server, as [connect tokens](../network/architecture.md#connect-tokens) describes. |
| `haylen.net.Http` | `haylen.net` | Sends HTTP requests on the event loop with a callback that hears the answer, changes, holds or answers a request from an interceptor and cancels one, as [networking](../network/networking.md) describes. |
| `haylen.net.HttpInterceptors` | `haylen.net` | Adds the interceptors of the HTTP requests of the app, those of its plugins, its scripts and its content, by name under an owner, finds one by its name and removes them by their handles, as [interceptors](../network/networking.md#interceptors) describes. |
| `haylen.net.Lobbies` | `haylen.net` | Connects a player to the lobby server of a game under a name and opens such a server, as [the lobby server](../network/architecture.md#the-lobby-server) describes. |
| `haylen.net.Matchmakers` | `haylen.net` | Adds the places where players meet before a match by name under an owner, finds one by its name and removes them by their handles, as [matchmakers of plugins](../network/architecture.md#matchmakers-of-plugins) describes. |
| `haylen.net.Peers` | `haylen.net` | Shares the peers of the app and of its plugins by name under an owner, finds one by its name and removes them by their handles, as [shared peers](../network/architecture.md#shared-peers) describes. |
| `haylen.net.Sessions` | `haylen.net` | Opens the sessions of players of the engine over UDP, WebSockets, WebRTC, WebTransport and direct connections, as a server, a client or a member, as [sessions of plugins](../network/architecture.md#sessions-of-plugins) describes. |
| `haylen.net.Sockets` | `haylen.net` | Opens WebSockets, TCP connections and UDP sockets, publishes the connections of every WebSocket and tells how many sockets of the engine are open, as [sockets of plugins](../network/networking.md#sockets-of-plugins) describes. |
| `haylen.net.Transports` | `haylen.net` | Adds the transports that carry the messages of matches by name under an owner, finds one by its name and removes them by their handles, as [transports of plugins](../network/architecture.md#transports-of-plugins) describes. |
| `haylen.nodes.ComponentTypes` | `haylen.nodes` | Adds component types of nodes of both dimensions by name under an owner, whose objects make the values of each component, run the components of each tree once for each phase with their nodes as objects of the registered types `Node2D` and `Node3D`, and tell whether one moves by itself, removes them by their handles, tells the events of their components, lists the types that nodes take and lists the events of every type, as [component types of plugins](../2d/nodes.md#component-types-of-plugins) describes. |
| `haylen.nodes.Origins3D` | `haylen.nodes` | Reads and moves the origin of a tree of 3D nodes in 64 bits, moves it with a node that it follows and publishes `OriginShifted` with every move, as [worlds of many kilometers](../3d/world-cells.md#worlds-of-many-kilometers) describes. |
| `haylen.nodes.PrefabKinds` | `haylen.nodes` | Adds the kinds of prefab of asset types under an owner, whose objects build nodes from the assets of a plugin, so descriptions name those assets in `prefab`, and removes them by their handles, as [prefabs from plugins](../2d/nodes.md#prefabs-from-plugins) describes. |
| `haylen.nodes.Prefabs` | `haylen.nodes` | Builds the nodes of prefabs, models and the assets of `haylen.nodes.PrefabKinds` in a tree, at once or over frames under an owner, and tells how each build over frames ended, as [prefabs from plugins](../2d/nodes.md#prefabs-from-plugins) describes. |
| `haylen.nodes.Trees` | `haylen.nodes` | Makes, finds, moves and destroys the nodes of both dimensions by the keys of their trees and their own, builds and saves them from descriptions, adds, reads and removes their components and tags, moves and reads many nodes in one call, calls listeners on the events of a node and of its components and makes the part of the [snapshots](../network/architecture.md#the-snapshots-of-a-closed-model) that saves a tree, as [nodes from plugins](../2d/nodes.md#nodes-from-plugins) describes. |
| `haylen.nodes.Worlds` | `haylen.nodes` | Makes worlds beside those of the scenes under an owner, gives the keys of their trees, pauses and resumes them, and shares worlds with scripts as objects of the registered type `World`, as [nodes from plugins](../2d/nodes.md#nodes-from-plugins) describes. |
| `haylen.particles2d.Emitters2D` | `haylen.particles2d` | Reaches the particles of the 2D nodes by the keys of their trees and nodes: plays an effect in them, spawns a burst, starts, stops, restarts and clears their emitters, and counts their particles, as [emitters of nodes from plugins](../2d/particles.md#emitters-of-nodes-from-plugins) shows. |
| `haylen.particles2d.Modules2D` | `haylen.particles2d` | Adds the modules of 2D particles by name under an owner, which change the particles of the emitters that name them in every update through views of their arrays, and removes them by their handles, as [modules of plugins](../2d/particles.md#modules-of-plugins) describes. |
| `haylen.particles3d.Cloths3D` | `haylen.particles3d` | Makes the cloths of plugins under an owner from their meshes, moves them with a wind, a gravity, obstacles and a solid, tells where their vertices stand, and hands them to scripts and back, as [cloths and liquids of plugins](../3d/particles.md#cloths-and-liquids-of-plugins) shows. |
| `haylen.particles3d.Emitters3D` | `haylen.particles3d` | Reaches the particles of the 3D nodes by the keys of their trees and nodes: plays an effect in them, spawns a burst, starts, stops, restarts and clears their emitters, and counts their particles, as [emitters of nodes from plugins](../3d/particles.md#emitters-of-nodes-from-plugins) shows. |
| `haylen.particles3d.Fluids3D` | `haylen.particles3d` | Makes the liquids of plugins under an owner, pours their particles into a box, moves them around obstacles and a solid, tells where the particles are, and hands the liquids to scripts and back, as [cloths and liquids of plugins](../3d/particles.md#cloths-and-liquids-of-plugins) shows. |
| `haylen.particles3d.Modules3D` | `haylen.particles3d` | Adds the modules of 3D particles by name under an owner, which change the particles of the emitters that name them in every update through views of their arrays, and removes them by their handles, as [modules of plugins](../3d/particles.md#modules-of-plugins) describes. |
| `haylen.physics2d.Backends2D` | `haylen.physics2d` | Adds the backends of 2D physics of plugins by name under an owner, which the key `physics2d.backend` of `haylen.json` picks for new worlds, finds a backend by its name, the built-in `box2d` among them, and removes a backend with the worlds that it simulates, as [backends of the plugin contract](../2d/physics.md#backends-of-the-plugin-contract) describes. |
| `haylen.physics2d.Bodies2D` | `haylen.physics2d` | Finds the body of a node and the node of a body, reads and sets where a body stands and how it moves, pushes it with forces, impulses and torques, and hands it to scripts, as [worlds and bodies from plugins](../2d/physics.md#worlds-and-bodies-from-plugins) describes. |
| `haylen.physics2d.Characters2D` | `haylen.physics2d` | Makes characters that walk through a 2D physics world under an owner, lists those that the app made, moves them, takes what they hit out of their velocity, lets them fall through one-way platforms, tells the ground, the walls and the ceilings that they touch and hands them to scripts, as [joints and characters from plugins](../2d/physics.md#joints-and-characters-from-plugins) describes. |
| `haylen.physics2d.ForceFields2D` | `haylen.physics2d` | Adds force fields to a 2D physics world under an owner, with the regions that they leave out, changes, reads and removes them, as [force fields from plugins](../2d/physics.md#force-fields-and-occlusions-of-sounds-from-plugins) describes. |
| `haylen.physics2d.Joints2D` | `haylen.physics2d` | Adds joints between the bodies of a 2D physics world under an owner and removes them, lists the joints of a body, reads what they do, drives their motors, limits and springs, and hands them to scripts, as [joints and characters from plugins](../2d/physics.md#joints-and-characters-from-plugins) describes. |
| `haylen.physics2d.Ragdolls2D` | `haylen.physics2d` | Adds ragdolls to a 2D physics world under an owner and removes them, lists those that the app made, finds the one that a body belongs to, names the body and the joint of each part and hands them to scripts, as [vehicles and ragdolls from plugins](../2d/physics.md#vehicles-and-ragdolls-from-plugins) describes. |
| `haylen.physics2d.Shapes2D` | `haylen.physics2d` | Makes the shapes that plugins cast and overlap through the worlds under an owner and releases them, and reads the geometry of the shapes that the worlds lend the backends of plugins: the kind and size of a shape, the points of a polygon or a chain, the pieces of a polygon and the children of a compound with their materials, filters and sensor flags. |
| `haylen.physics2d.SoundOcclusions2D` | `haylen.physics2d` | Muffles the voices of the mixer that the bodies of a 2D physics world hide from the listener, as [occlusions of sounds from plugins](../2d/physics.md#force-fields-and-occlusions-of-sounds-from-plugins) describes. |
| `haylen.physics2d.Vehicles2D` | `haylen.physics2d` | Adds vehicles seen from the side and from above to a 2D physics world under an owner and removes them, lists those that the app made, drives them, reads how they move and hands them to scripts, as [vehicles and ragdolls from plugins](../2d/physics.md#vehicles-and-ragdolls-from-plugins) describes. |
| `haylen.physics2d.Worlds2D` | `haylen.physics2d` | Lists the 2D physics worlds of the app with their backends and finds the world of a tree of nodes, reads and sets its gravity, casts rays and shapes through it, one by one and many at once, finds the bodies in an area, tells the events of each step in one list, broken joints included, steps the world, makes the part of the [snapshots](../network/architecture.md#the-snapshots-of-a-closed-model) that saves it, and adds the step hooks, the contact filters and the helpers of plugins under an owner, as [worlds and bodies from plugins](../2d/physics.md#worlds-and-bodies-from-plugins) describes. |
| `haylen.physics3d.Backends3D` | `haylen.physics3d` | Adds the backends of 3D physics of plugins by name under an owner, which the key `physics3d.backend` of `haylen.json` picks for new worlds, finds a backend by its name, the built-in `jolt` among them, and removes a backend with the worlds that it simulates, as [backends of the plugin contract](../3d/physics.md#backends-of-the-plugin-contract) describes. |
| `haylen.physics3d.Bodies3D` | `haylen.physics3d` | Finds the body of a node and the node of a body, reads and sets where a body stands and how it moves, pushes it with forces, impulses and torques, and hands it to scripts, as [worlds and bodies from plugins](../3d/physics.md#worlds-and-bodies-from-plugins) describes. |
| `haylen.physics3d.Characters3D` | `haylen.physics3d` | Makes characters that walk through a 3D physics world and rigid ones that the world throws around, both under an owner, lists those that the app made, sets their velocity, their place and their shape, tells the ground that they stand on and hands them to scripts, as [joints and characters from plugins](../3d/physics.md#joints-and-characters-from-plugins) describes. |
| `haylen.physics3d.ForceFields3D` | `haylen.physics3d` | Adds force fields to a 3D physics world under an owner, with the regions that they leave out, changes, reads and removes them, as [force fields from plugins](../3d/physics.md#force-fields-and-occlusions-of-sounds-from-plugins) describes. |
| `haylen.physics3d.Joints3D` | `haylen.physics3d` | Adds joints between the bodies of a 3D physics world under an owner and removes them, lists the joints of a body, reads what they do, disables them, drives their motors, limits and axes, and hands them to scripts, as [joints and characters from plugins](../3d/physics.md#joints-and-characters-from-plugins) describes. |
| `haylen.physics3d.Ragdolls3D` | `haylen.physics3d` | Adds ragdolls to a 3D physics world under an owner and removes them, lists those that the app made, finds the one that a body belongs to, poses them, drives their motors toward a pose, joins them to the animator of a node and hands them to scripts, as [vehicles and ragdolls from plugins](../3d/physics.md#vehicles-and-ragdolls-from-plugins) describes. |
| `haylen.physics3d.Shapes3D` | `haylen.physics3d` | Makes the shapes that plugins cast and overlap through the worlds, with the selected backend, under an owner, lends them as objects and releases them. |
| `haylen.physics3d.SoundOcclusions3D` | `haylen.physics3d` | Muffles the voices of the mixer that the bodies of a 3D physics world hide from the listener, as [occlusions of sounds from plugins](../3d/physics.md#force-fields-and-occlusions-of-sounds-from-plugins) describes. |
| `haylen.physics3d.Vehicles3D` | `haylen.physics3d` | Adds vehicles on wheels and on tracks to a 3D physics world under an owner and removes them, lists those that the app made, finds the one of a node, drives them, shifts their gears, reads their wheels and hands them to scripts, as [vehicles and ragdolls from plugins](../3d/physics.md#vehicles-and-ragdolls-from-plugins) describes. |
| `haylen.physics3d.Worlds3D` | `haylen.physics3d` | Lists the 3D physics worlds of the app with their backends and finds the world of a tree of nodes, reads and sets its gravity, casts rays and shapes through it, one by one and many at once, finds the bodies in an area, tells the events of each step in one list, broken joints included, steps the world, makes the part of the [snapshots](../network/architecture.md#the-snapshots-of-a-closed-model) that saves it, and adds the step hooks and the contact filters of plugins under an owner, as [worlds and bodies from plugins](../3d/physics.md#worlds-and-bodies-from-plugins) describes. |
| `haylen.platform.DebugChannel` | `haylen.development` | Hands the messages of the debugger of a language runtime to the debugger client of `haylen app run --debugger-port`, tells whether the frames may halt and keeps the platform and the client responsive while the runtime halts the app, as [debugging a runtime](languages.md#debugging-a-runtime) describes. |
| `haylen.platform.ReloadHandlers` | `haylen.development` | Adds the handlers of hot reload of plugins by folder and extension under an owner, which decide how the saved files they take reload, apply in place, wait for the next load or restart the app, and removes them by their handles, as [reload handlers](lua.md#reload-handlers) describes. |
| `haylen.platform.AppOutputs` | `haylen.platform` | Opens outputs on displays other than the one of the window, tells how they show and hands out their render targets, as [the outputs of plugins](../platform/displays.md#c) describes. |
| `haylen.platform.Bridge` | `haylen.platform` | Calls the methods of plugins, opens their screens and hears their events for code that is no script, as [calls from a plugin](../platform/platform-bridge.md#calls-from-a-plugin) describes. |
| `haylen.platform.EmbeddedApps` | `haylen.platform` | Runs apps inside the app under an owner, each over a surface whose texture draw lists and scripts show, with their messages, their input and what they tell, as [embedded apps from a plugin](../platform/embedded-apps.md#from-a-plugin) describes. |
| `haylen.platform.HostApp` | `haylen.platform` | Exchanges messages with the app that runs this one inside it, in an embedded app alone, as [embedded apps from a plugin](../platform/embedded-apps.md#from-a-plugin) describes. |
| `haylen.platform.WindowRequests` | `haylen.platform` | Asks for fullscreen, the mode of the mouse, a cursor, an orientation lock, a status bar, a navigation bar, a screen that stays on or a frame rate on behalf of an owner other than the app, and gives the value of the app back once the request leaves. |
| `haylen.procedural2d.Generators2D` | `haylen.procedural2d` | Makes the grids of 2D maps from a seed, caves, winding caves, dungeons with their rooms and mazes, fills grids with the tiles of a sample and gives the cells of a terrain the variants of an autotile, as [generators from plugins](../2d/procedural.md#generators-from-plugins) describes. |
| `haylen.procedural3d.Booleans3D` | `haylen.procedural3d` | Adds the booleans of plugins that join, cut and intersect closed meshes under an owner, gives the one added last, the one of `haylen.procedural3d.manifold` in an app that adds it, and removes one, as [booleans from plugins](../3d/procedural.md#booleans-from-plugins) describes. |
| `haylen.procedural3d.Generators3D` | `haylen.procedural3d` | Wears grids of heights with rain and slides, fills boxes with tiles by the names on their sides, a sample or pairs, turns heights into boxes of blocks with layers and veins, and makes the meshes of buildings, trees, blocks and solids and the plans of cities as plain lists, all on the workers with an answer on the frame thread, as [generators from plugins](../3d/procedural.md#generators-from-plugins) shows. |
| `haylen.scenes.Effects` | `haylen.scenes` | Adds the factories of transition effects by name under an owner, which make the transitions that the engine or a plugin draws, which a change names and `makeEffect` of `haylen.scenes.Scenes` asks, and removes them by their handles. |
| `haylen.scenes.SceneTypes` | `haylen.scenes` | Adds types of scenes by name under an owner, whose objects hear every hook of the scenes of the type with the handle of the scene, load over as many frames as they need and answer when a scene runs and whether the scenes below it show, and removes them by their handles. |
| `haylen.scenes.Scenes` | `haylen.scenes` | Pushes, replaces, pops, preloads and clears scenes of the added types and the scenes that the engine lends, such as those of scripts, with their parameters, a transition effect by name with its seconds and easing curve or a custom transition, which a plugin may draw itself, a loading view chained in `Loading`, and a callback that hears how the change ended. It ends the loads of the scenes of plugins and takes their progress, makes a scene of a type to preload it, lends and describes the scenes of the stack, and gives the owner of each scene, which ends when it unloads, and the keys of the trees of its nodes. The Lua module `haylen.scene` plays every change through it. |
| `haylen.scenes.Views` | `haylen.scenes` | Tells the frame how many views it draws in each frame, opens each view before the stages `haylen.stage.render` and `haylen.stage.ui` run in it, capturing the image of a view that a transition draws, and closes it after them, so a plugin that provides it decides how the scenes of a frame reach the screen. The scenes that the app runs and the GUIs draw in the view of such a plugin that is `current`, without the effect of a transition. |
| `haylen.spatial2d.Indexes2D` | `haylen.spatial2d` | Makes spatial indexes of 2D under an owner, a dynamic tree of boxes, a spatial hash, a k-d tree of circles or a quadtree, sets and removes their entries by ids of the plugin one by one or in batches and writes what areas, circles, points, rays and nearest queries find into sinks, as [indexes from plugins](../2d/spatial.md#indexes-from-plugins) describes. |
| `haylen.spatial3d.Indexes3D` | `haylen.spatial3d` | Makes spatial indexes of 3D under an owner, a dynamic tree of boxes, a spatial hash, a k-d tree of spheres or a loose octree, sets and removes their entries by ids of the plugin one by one or in batches and writes what boxes, spheres, points, the frustum of a camera, rays and nearest queries find into sinks, as [indexes from plugins](../3d/spatial.md#indexes-from-plugins) describes. |
| `haylen.storage.Files` | `haylen.storage` | Reads, writes, removes and lists the files that the app keeps for the person on the I/O pool, with answers on the frame thread, as [services of the contract](storage.md#services-of-the-contract) describes. |
| `haylen.storage.Preferences` | `haylen.storage` | Reads and writes the [preferences](storage.md) of the app by their dotted paths. |
| `haylen.storage.ResumeStore` | `haylen.storage` | Keeps the state that brings the app back where it was, in named sections, as [the resume state](storage.md#the-resume-state) describes. |
| `haylen.storage.CloudSaves` | `haylen.storage` | Pushes, pulls, lists and removes the save slots of the app in the backends that plugins added, as [copies on other devices](storage.md#copies-on-other-devices) describes. |
| `haylen.storage.SaveBackends` | `haylen.storage` | Adds the save backends of plugins by name under an owner, the stores of save slots outside the device that the app pushes its slots to and pulls them from, and finds them by name, as [copies on other devices](storage.md#copies-on-other-devices) describes. |
| `haylen.storage.SaveSlots` | `haylen.storage` | Writes, reads, removes and lists the save slots of the app, with their data as JSON text, and exports and imports a slot as bytes. |
| `haylen.storage.SettingsSections` | `haylen.storage` | Adds the sections of the settings that subsystems and plugins keep in the preferences under an owner, captures and applies them all, and removes them by their handles, as [settings of the subsystems](storage.md#settings-of-the-subsystems) describes. |
| `haylen.terrain3d.Terrains3D` | `haylen.terrain3d` | Makes the terrains of plugins under an owner or takes the one of the component of a node, reads and writes regions of their heights, holes, weights and density values through data views, applies brushes, answers heights, normals and rays, and hands them to scripts and back, as [terrains of plugins](../3d/terrain.md#terrains-of-plugins) describes. |
| `haylen.terrain3d.TileMaps3D` | `haylen.terrain3d` | Makes the tile maps of plugins under an owner or takes the one of the component of a node, reads and writes the tiles of regions of their cells through data views, answers rays, gives them to the components of nodes, and hands them to scripts and back, as [tile maps of plugins](../3d/tile-maps.md#tile-maps-of-plugins) describes. |
| `haylen.terrain3d.TileSources3D` | `haylen.terrain3d` | Adds under an owner the sources that fill the terrain tiles of a large world on the workers, which an app streams around its viewer by their names, and removes one, as [sources of tiles](../3d/terrain.md#sources-of-tiles) describes. |
| `haylen.terrain3d.Tilesets3D` | `haylen.terrain3d` | Makes the tilesets of plugins under an owner from the meshes, materials and models of plugins, adds and replaces their tiles and finds them by name, and hands them to scripts and back, as [tile maps of plugins](../3d/tile-maps.md#tile-maps-of-plugins) describes. |
| `haylen.text.Effects` | `haylen.text` | Adds the effects of plugins under the name of their tag and an owner, which move, color and hide the glyphs of the tag in place in one call for each frame, and removes them by their handles, as [effects of plugins](../graphics/text.md#effects-of-plugins) describes. |
| `haylen.text.FontFamilies` | `haylen.text` | Loads the fonts of the families of plugins from their paths and adds each family to the font library under a name and an owner, `default` and `monospace` included, and removes them by their handles, as [default fonts](../graphics/text.md#default-fonts) describes. |
| `haylen.text.FontFormats` | `haylen.text` | Adds the formats of font files of plugins under an owner, which read the files that they recognize before the engine, the fonts of the system included, and removes them by their handles, as [font formats of plugins](../graphics/text.md#font-formats-of-plugins) describes. |
| `haylen.text.Icons` | `haylen.text` | Adds the icons of plugins, each of an image that it loads from its path or of a texture of `haylen.graphics.Textures`, under a name and an owner, which `[icon=name]` shows in rich text, and removes them by their handles, as [icons of plugins](../graphics/text.md#icons-of-plugins) describes. |
| `haylen.text.LanguageSegmenters` | `haylen.text` | Adds segmenters under an owner, which change the scripts, the characters and the line breaks of every text by the rules of a language, and removes them by their handles, as [language segmenters](../graphics/text.md#language-segmenters) describes. |
| `haylen.text.Shapers` | `haylen.text` | Adds the shapers of plugins under an owner, which turn the runs of text that they take into glyphs before the shaper of the engine, and removes them by their handles, as [shapers of plugins](../graphics/text.md#shapers-of-plugins) describes. |
| `haylen.tiled.Maps2D` | `haylen.tiled` | Loads Tiled maps by their paths under an owner, reads their sizes, cells, objects and properties, puts tiles into their cells and converts between cells and positions of the world, as [maps from plugins](../2d/tiled.md#maps-from-plugins) describes. |
| `haylen.timers.Timers` | `haylen.timers` | Starts timers that fire once after a delay or at every interval on the frame thread, on scaled or real time and by a process mode, which a timer of the mode `inherit` takes from the `haylen.core.ProcessModeSource` of its parent, with an owner whose end cancels them, pauses, resumes and cancels them by their handles and tells whether each one lives and is paused. Every timer of `haylen.timer` runs through it. |
| `haylen.tweens.Easings` | `haylen.tweens` | Adds easing curves by name under an owner, which tweens and the transitions of scenes take next to the standard curves, and removes them by their handles. |
| `haylen.tweens.Interpolators` | `haylen.tweens` | Adds interpolators by name under an owner, which blend the start and the end of the values of the tweens that name them in place of the blend of their kind, and removes them by their handles. |
| `haylen.tweens.Motions` | `haylen.tweens` | Adds factories of motions by name under an owner, which make for each value of a tween that names them, with the parameters of the tween, the way that the value travels and how far, and removes them by their handles. |
| `haylen.tweens.Tweens` | `haylen.tweens` | Plays tweens of the properties that registered types mark with `animate`, with a callback that hears how each one ends and a `haylen.core.ProcessModeSource` that a tween of the mode `inherit` follows, plays the whole tweens of `haylen.tweens.Tween` that the engine made, such as every tween of `haylen.tween`, makes one the only tween of its fields with `overwrite`, animates the tracks of plugins, which write the progress of the tween on targets of their own, and cancels, completes, pauses and resumes them by their handles, by their tags or all at once. A handle also seeks, restarts and reverses its tween, gives it a speed of its own and tells how far it is. A service of a plugin plays the tweens of scripts through `haylen.tweens.Tween`, which tells their clock, mode and tag and advances them. |
| `haylen.ui.AccessibilityProviders` | `haylen.ui` | Adds the providers of what screen readers read for what a plugin draws without nodes under an owner, and removes them by their handles, as [elements for screen readers](extending.md#elements-for-screen-readers) shows. |
| `haylen.ui.ComponentKinds` | `haylen.ui` | Adds kinds of nodes of GUIs by name under an owner, which may take the place of a built-in kind, removes them by their handles and lists the kinds that trees name, as the [UI guide](../ui/ui.md) describes. |
| `haylen.ui.FilePreviews` | `haylen.ui` | Adds the views that file previews show the files of an asset type with under an owner, and removes them by their handles, as [file previews](../ui/tools.md#file-previews) describes. |
| `haylen.ui.Guis` | `haylen.ui` | Mounts a GUI from the description of its tree under an owner, hears the events of its nodes and those of every GUI of the app, changes and reads their properties, replaces their children, moves the focus, places the GUI by an anchor of the plugin, shows, hides and unmounts it, as the [UI guide](../ui/ui.md) describes. |
| `haylen.ui.LanguageProviders` | `haylen.ui` | Adds the language services of the code editor by the name of a language under an owner, and removes them by their handles. |
| `haylen.ui.Layers` | `haylen.ui` | Adds layers under and over the GUIs of the app under an owner, and removes them by their handles, as [layers and the input router](../ui/ui.md#layers-and-the-input-router) describes. |
| `haylen.ui.MessageStyles` | `haylen.ui` | Adds the styles that messages name under an owner, and removes them by their handles, as [navigation from plugins](../ui/navigation.md#from-plugins) describes. |
| `haylen.ui.Navigation` | `haylen.ui` | Goes back, shows, changes and dismisses messages, tells what the person did with them, tells every screen of the app that appears and disappears and makes the stacks, tabs, splits and presentations of the screens of a plugin under an owner, as [navigation from plugins](../ui/navigation.md#from-plugins) describes. |
| `haylen.ui.NavigationEffects` | `haylen.ui` | Adds the effects that the transitions of screens name under an owner, and removes them by their handles, as [navigation from plugins](../ui/navigation.md#from-plugins) describes. |
| `haylen.ui.PresentationStyles` | `haylen.ui` | Adds the styles that presentations name under an owner, and removes them by their handles, as [navigation from plugins](../ui/navigation.md#from-plugins) describes. |
| `haylen.ui.PropertyEditors` | `haylen.ui` | Adds the editors that inspectors show the values of a type or of one property with under an owner, and removes them by their handles, as [property editors of plugins](../ui/tools.md#property-editors-of-plugins) describes. |
| `haylen.ui.Routers` | `haylen.ui` | Makes routers over the tabs or the stack of a plugin, which open its screens by the links of the app, save the state of the navigation as locations and build it again, as [navigation from plugins](../ui/navigation.md#from-plugins) describes. |
| `haylen.ui.Surfaces` | `haylen.ui` | Makes the surfaces where GUIs mount besides the screen, each a render target with a layout, a focus and an input of its own, hands out its target, takes the pointers that meet it and tells screen readers where it shows, as [GUIs on other surfaces](../ui/ui.md#guis-on-surfaces) describes. |
| `haylen.ui.TextInputSessions` | `haylen.ui` | Adds the text field that a plugin draws itself, which takes the text input of the platform while its session lasts, changes it and removes it, as [a text field of a plugin](extending.md#a-text-field-of-a-plugin) shows. |
| `haylen.ui.Themes` | `haylen.ui` | Adds the themes of plugins from their definitions under an owner, removes them by their handles, picks the theme on screen by its name and tells which one shows and whether it still blends in, as [themes of plugins](../ui/ui.md#themes-of-plugins) describes. |
| `haylen.viewport.Viewport` | `haylen.viewport` | Reads how the design space of the app maps onto the framebuffer, changes the scaling policy and the design size at once, and converts points between the framebuffer and the design space. |
| `haylen.xr.Extensions` | `haylen.xr` | Adds extensions of XR under an owner, which ask the runtimes for the features they need and publish the hands, planes, meshes and anchors that they track into every session, and removes them by their handles, as [extensions](../xr/plugins.md#extensions) describe. |
| `haylen.xr.Runtimes` | `haylen.xr` | Adds runtimes of XR under an owner, which the engine asks for the modes of sessions from the one added last to the first and which open the sessions of the app, and removes them by their handles, as [runtimes of plugins](../xr/plugins.md#runtimes-of-plugins) describe. |
| `haylen.xr.Sessions` | `haylen.xr` | Tells whether a runtime runs a mode of XR and why not, opens a session under an owner, lists the sessions of the app, reads the frame, the views and the spaces of each with the input, the hands, the body, the face, the planes, the meshes and the anchors that it tracks, casts hit tests, fixes anchors, reads the light, the depth and the camera of augmented reality and the models of the controllers, and ends it, as [sessions from plugins](../xr/plugins.md#sessions-from-plugins) shows. |

The runtime of each platform provides the services of the platform, such as `haylen.platform.Window`, `haylen.platform.System` and `haylen.storage.SharedContainer`, and leaves out the ones its system lacks, so a plugin requires them as optional services. The [contract reference](../reference/contract.md#the-context-platform) lists each one with its functions and with what the app gets without it.

## Owners, callbacks and jobs

Everything that a plugin registers through the contract, a listener, a sink, a hold or a job, names an owner of `haylen.core.Lifetimes`, whose end removes it and releases its callback once, on the frame thread. A plugin of C++ passes `getOwner()`, the owner that ends with the plugin, and a plugin of any language makes its own with `create`, as below. What a plugin adds to a service, such as a listener or an asset type, always needs one, since the owner 0 fails it with `invalid`, while a listener of one object, such as a player of clips, takes 0 for the life of that object. An object that the plugin makes and releases itself takes 0 to stay until its `release`. An owner that ended fails a new registration with `stale`. A callback that the engine calls where no caller hears its failure, such as a sink of the log on the thread that writes a line, hands the failure to the frame thread, where it becomes an error of the engine.

A registry refuses what it cannot take, such as a name that another entry holds or an entry that comes before the plugin of the registry started. The client of C++ throws the refusal. In C, `add` answers its result and writes the sentence into the `HaylenError` of the caller, so a plugin reads both and returns the result from its `start`, which stops the app with the sentence. A plugin that passes no `HaylenError` gets the result alone, and the engine writes the sentence to the log as an error.

```cpp
// The plugin requires both services in its definition.
definition.require(haylen::core::LifetimesClient::kName, lifetimesObject);
definition.require(haylen::core::JobsClient::kName, jobsObject);

// Once it starts, it makes an owner and runs a job under it.
const haylen::core::LifetimesClient lifetimes(lifetimesObject);
const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
const haylen::core::JobsClient jobs(jobsObject);
// clang-format off
const HaylenCallback work = haylen::core::ContractCallback::make<haylen::core::JobsClient::Run>([](const haylen::core::JobsClient::Run&) {
    // Runs on the task pool.
});
const HaylenCallback completion = haylen::core::ContractCallback::make<haylen::core::JobsClient::Completion>([](const haylen::core::JobsClient::Completion& ended) {
    // Runs on the frame thread with how the job ended.
});
// clang-format on
const HaylenHandle job = jobs.schedule(work, {.pool = haylen::core::JobsClient::Pool::Task, .queue = 0, .after = {}, .owner = owner, .completion = completion, .next = nullptr});

lifetimes.end(owner);
// The job no longer starts if it had not started, and its completion never runs.
```

A job ends once: `completed`, `failed` with the sentence that its work gave to `fail` or threw, or `cancelled` when `cancel` or the end of its owner came before it started. Both of its callbacks are released on the frame thread once it ended, and the end of the engine releases those of the jobs that never ended.

### Events of components

A plugin hears what a component of a node tells through `listenComponent` of `haylen.nodes.Trees`, whatever the type of the component is: a type of the engine, of a plugin or of a script. It names the node by the keys of its tree and its own, the type and the event, and the listener receives the event with its value, a map of its fields. The code that compiles with the engine hears the same with `nodes::Component::on`, and a script with [`component:on`](../lua-api/nodes.md#componentonevent-listener-options).

<!-- example
struct CratesPlugin {
    void example(HaylenObject treesObject, std::uint64_t tree, std::uint64_t crate, HaylenOwner owner);
    void hurt(std::uint64_t crate);
};
void CratesPlugin::example(HaylenObject treesObject, std::uint64_t tree, std::uint64_t crate, HaylenOwner owner)
-->
```cpp
#include "haylen/core/ContractCallback.hpp"
#include "haylen/nodes/TreesClient.hpp"

// Hurts the crate that hits something at more than 4 meters per second.
using Trees = haylen::nodes::TreesClient;
// clang-format off
Trees(treesObject).listenComponent(tree, crate, "body3d", "hit", haylen::core::ContractCallback::make<Trees::Told>([this, crate](const Trees::Told& told) {
    if (told.value.find("speed")->getNumber() > 4.0) {
        hurt(crate);
    }
}), owner);
// clang-format on
```

The function `getEvents` of `haylen.nodes.ComponentTypes` lists the events of a type. The types of the engine tell these:

| Type | Events | Fields |
| --- | --- | --- |
| `agent2d`, `agent3d` | `arrive` | `position`, where the agent stands, and `partial`, whether no way led to its target. |
| `agent2d`, `agent3d` | `link` | The number of the `link`, its `kind`, and its `start` and `end`. |
| `animator2d`, `animator3d` | `event`, `complete` | The `name`, the `time` in seconds and the `data` of the event of the clip. The `name` of `complete` is the name of the clip. |
| `behavior3d` | The events of its graph by their ids | The values of the event by the ids of their sockets. |
| `body2d`, `body3d` | `contactBegin`, `contactEnd`, `hit` | The handle of the `body`, that of the `other` one and the key of its `node`, which is 0 for a body of no node, with the `normal`, the `speed` and the `points` of the contact, each with its `point`, `separation` and `normalImpulse`. The `body2d` adds the `shape` and the `otherShape` and the `tangentImpulse` of each point, and the `body3d` the `tangentImpulse` of the contact. |
| `body2d`, `body3d` | `sensorBegin`, `sensorEnd` | The handle of the `body`, that of the `other` one and the key of its `node`. |
| `pathFollower3d` | `complete`, `loop` | The `distance` along the path and the `passes`. |
| `pointer2d`, `pointer3d` | `enter`, `move`, `leave`, `press`, `release`, `click`, `longPress`, `dragStart`, `drag`, `dragEnd`, `pinchStart`, `pinch`, `pinchEnd` | The `device`, its `id`, the `button`, the `modifiers`, the key of the `node`, the `point`, the `clicks`, `cancelled`, `travel`, `delta`, `scale` and `rotation`. The `pointer3d` adds the `ray`, and over a mesh the `copy`, `submesh`, `triangle`, `normal`, `smoothNormal`, `uv`, `front`, `cap` and `distance` of what it hit. |
| `visibility3d` | `enter`, `exit` | None. |

No event holds an object, since a listener may keep its value, so a node arrives by its key.

## Wrapping a service

A plugin that changes a detail of a service without replacing all of it wraps the service with `wrap`, which takes the provider of the service that the plugin implements. The engine sets the object that the wrapper stands in front of before the plugin starts, which is the provider or the wrapper inside it, and the wrapper forwards what it does not change through `getInner`. A function that the service lets its providers leave out reaches the provider inside by itself, so a wrapper goes on, and hides nothing, when the service gains a function that it does not know. Wrappers stack in the order of the set, the latest outermost, unless their `before` and `after` name other wrappers: a wrapper that stands `before` another is inside it, and one that stands `after` another is outside it. The services of the kernel and those that each engine itself provides, such as `haylen.core.StageHooks` and `haylen.graphics.Presenter`, can be wrapped too, those of an engine by its own plugins alone.

```cpp
// Counts the records that plugins write into the log before the log writes them.
class LogCounter final : public haylen::core::Plugin, public haylen::core::LogProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("app.log-counter");
        definition.wrap<haylen::core::LogProvider>(*this);
    }

    void write(const haylen::core::LogClient::Record& record) override {
        ++records;
        getInner().write(record);
    }

    void addSink(HaylenCallback sink, const haylen::core::LogClient::SinkOptions& options) override {
        getInner().addSink(sink, options);
    }

  private:
    std::uint64_t records = 0;
};
```

## Replacing a built-in

An app replaces a part of the engine with a plugin of its own that provides or wraps the `haylen.` service of that part under an id of its own, since only the engine takes the prefix `haylen.` and the classes of the built-in plugins are `final`. A plugin that provides the service keeps the built-in in the set, and the app chooses which provider serves it. The plugins of the app always reach the service of the provider or of the wrapper that the set resolves. Who else reaches it depends on what the service is:

- **A part of the engine with one provider.** The engine and the scripts call it through the client that the set resolves too, so the provider or the wrapper of the app answers for the whole app. These are the services that the runtime of a platform provides, such as `haylen.platform.Gamepads`, `haylen.platform.SystemFonts` and `haylen.localization.Formatter`, and `haylen.audio.Mixer`, `haylen.audio.Session`, `haylen.content.Transport`, `haylen.graphics.Presenter`, `haylen.localization.Catalogs`, `haylen.platform.BridgeHandlers`, `haylen.platform.ScreenOpeners`, `haylen.scenes.Views`, `haylen.storage.FileCodec`, `haylen.storage.Preferences`, `haylen.storage.ResumeStore` and `haylen.timers.Timers`.
- **A part whose state the engine keeps.** Scripts call `haylen.scenes.Scenes`, `haylen.tweens.Tweens` and, for the scaling and the design size alone, `haylen.viewport.Viewport` through the client that the set resolves, while the UI, the input, the nodes and the transitions read the scene manager, the tweens and the viewport of the engine itself. So wrap one of these services and forward every call that you do not answer, such as a wrapper that counts the changes of scenes. A provider that forwards nothing hears the calls and changes nothing that the engine shows.
- **A service of the process.** The engine takes some services, such as `haylen.platform.Window`, `haylen.platform.TextInput` and `haylen.core.Executor`, from the process before its own plugins start, so only a plugin of the process provides or wraps them, as [services of the process](#services-of-the-process) lists.
- **A door for code of any language.** The other services hand plugins the objects that scripts and C++ reach through their own modules and classes, such as `haylen.graphics2d.DrawLists2D`, `haylen.nodes.Trees`, `haylen.input.ActionMaps`, `haylen.ui.Guis` and `haylen.core.Log`. The engine draws, moves and asks those objects many times in a frame, so its own code never goes through the contract, and a wrapper hears the calls of plugins alone. A plugin that changes these parts for the whole app adds to the registry of the subsystem, which [every extension point](extending.md#every-extension-point) lists, such as a kind of component, a filter of the input, a sink of the log or an asset type in the place of one of the engine. A plugin that changes what scripts see gives them its own module with the function `replace` of [`haylen.lua.Modules`](lua.md#a-module-of-a-plugin-of-any-language).

```cpp
// The resume store of the app, which keeps the state of the scenes in the storage of the studio.
class StudioResume final : public haylen::core::Plugin, public haylen::storage::ResumeStoreProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("my-studio.resume");
        definition.provide(haylen::storage::ResumeStoreClient::kName, ResumeStoreProvider::getObject());
    }

    void keep(std::string_view section, std::string_view value) override {
        studioStorage.write(section, value);
    }

    [[nodiscard]] haylen::storage::ResumeStoreClient::Restored getRestored(std::string_view section) override {
        return {.value = studioStorage.read(section), .age = studioStorage.getAge(section)};
    }

  private:
    StudioStorage studioStorage;
};

void App::configurePlugins(haylen::core::PluginSet& set) {
    set.add(std::make_unique<StudioResume>());
    set.choose(haylen::storage::ResumeStoreClient::kName, "my-studio.resume");
}
```

Without the `choose`, the set holds two providers of `haylen.storage.ResumeStore` and the engine refuses it with the problem `TwoProviders` and both ids. A plugin that changes one detail of a service wraps it instead, as [wrapping a service](#wrapping-a-service) shows, and needs no choice. An app that leaves a part of the engine out removes its plugin by id, such as `set.remove("haylen.video")`, or names it in `engine.remove` of `haylen.json`.

A Lua app replaces a service of the contract without C++: the [plugin file](../platform/plugins.md#services-of-the-contract-in-lua) of a plugin gives the service from a table when `parts.lua.provides` of its `plugin.json` declares it, and `engine.choose` of `haylen.json` picks it over the provider of the engine.

```json
"engine": {"choose": {"haylen.storage.Preferences": "prefs"}}
```

## Scopes

Every plugin has a scope.

- **The engine scope** is the default. The plugin starts with each engine and stops with it, so it starts again whenever the app restarts, in development and for every app that `haylen.launch` starts.
- **The process scope** belongs to the process, for the SDKs that start once per process and cannot start again, such as a crash reporter or a store client. The plugin starts once, at the earliest point of the platform, and outlives every engine. It sets `definition.setScope(core::PluginDefinition::Scope::Process)` and runs `startProcess` and `stopProcess`.

The plugins of the process come from two places, which the process adds after the plugin of the runtime of its platform as it launches, before any package opens:

- The engine parts of the plugins of the app whose `plugin.json` names a `processEntry` in its [`engine` part](../reference/plugin-json.md#parts), in any language that calls C, which the executable links in through `core::AppPlugins` with their scope, or the player loads from the list of `--plugins`. The `choose` of the `engine` section of `haylen.json` that names such a plugin travels with its process entry, since `haylen.json` is read only once the package opens, so the process gives the plugin the services that the app chooses it for, and every engine leaves those choices to the process.
- `Application::configureProcess`, a static function that the executable defines next to `Application::create`. The Lua player defines it for Lua apps, and a C++ app defines it in its own sources, even when it adds nothing.

```cpp
void haylen::core::Application::configureProcess(haylen::core::PluginSet& set) {
    set.add(std::make_unique<app::CrashReporter>());
}
```

A plugin of the process provides, wraps or takes the services of the platform, which the plugin of the runtime provides, such as `haylen.platform.Window`, `System`, `Clipboard`, `SystemDisplays`, `Desktop`, `UserData`, `AudioRoute` and `Outputs`. It wraps one to change a detail and forward the rest, or provides it and has the app choose it in `haylen.json`:

```json
{
    "plugins": {"studio-clipboard": {}},
    "engine": {"choose": {"haylen.platform.Clipboard": "studio-clipboard"}}
}
```

### Services of the process

The engine takes these services from the process before the plugins of an engine start. A plugin of the engine scope that provides or wraps one would never reach the app, so the plugin set refuses it with the problem `ProcessService` and a sentence that names the plugin and the service. This holds for the engine part of a plugin that names only an `entry`, for a plugin that `Application::configurePlugins` adds and for a Lua plugin whose `parts.lua` of `plugin.json` names one in `provides` or `wraps`. The engine part gives such a service from its `processEntry`, and a C++ app from a plugin that `Application::configureProcess` adds.

- `haylen.core.Executor`.
- `haylen.platform.Accessibility`, `AudioRoute`, `BackgroundAudio`, `Clipboard`, `Desktop`, `DeviceScreen`, `FrameDriver`, `Links`, `NativeCalls`, `Notices`, `Outputs`, `Screens`, `System`, `SystemDisplays`, `SystemState`, `TextInput`, `UserData`, `Window` and `WindowSize`.

The [reference of the contract](../reference/contract.md) says it under each of them. A plugin of the engine scope still requires every one of these services and calls it.

A wrapper of such a service belongs to a plugin of the process too, which then hears the calls of the engine and those of the plugins alike:

```cpp
// Trims every text before the system takes it, whether a script, the UI or a plugin copied it.
class TrimmedClipboard final : public haylen::core::Plugin, public haylen::platform::ClipboardProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("trimmed-clipboard");
        definition.setScope(haylen::core::PluginDefinition::Scope::Process);
        definition.wrap<haylen::platform::ClipboardProvider>(*this);
    }

    void setText(std::string_view text, HaylenCallback answer) override {
        getInner().setText(trim(text), answer);
    }
    std::string_view getText() noexcept override {
        return getInner().getText();
    }
    void readText(HaylenCallback contents) override {
        getInner().readText(contents);
    }

  private:
    [[nodiscard]] static std::string_view trim(std::string_view text);
};

void haylen::core::Application::configureProcess(haylen::core::PluginSet& set) {
    set.add(std::make_unique<TrimmedClipboard>());
}
```

A plugin of the process that provides `haylen.core.Executor` runs the jobs of every engine of the process on its own threads, such as the cores that a console gives each kind of work. The job system of each engine keeps its queues, the order of its jobs and their cancellation, and posts the executor one turn of a pool at a time, which a thread of the pool runs and then releases, and the job system waits for every release before it stops. Without an executor, the job system runs its jobs on threads of its own.

```cpp
class StudioThreads final : public haylen::core::Plugin, public haylen::core::ExecutorProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("studio-threads");
        definition.setScope(haylen::core::PluginDefinition::Scope::Process);
        definition.provide(haylen::core::ExecutorClient::kName, getObject());
    }

    std::uint32_t getWorkerCount(haylen::core::JobsClient::Pool pool) noexcept override {
        return pool == haylen::core::JobsClient::Pool::Task ? kTaskCores : kIoThreads;
    }

    // Runs the turn on a thread of the pool, then releases it there.
    void post(haylen::core::JobsClient::Pool pool, HaylenCallback turn) override {
        queueOf(pool).push(turn);
    }
};
```

The kernel of the process, `core::Kernel`, holds the services of the kernel and the services of the plugins of the process, and each engine makes a registry of its own on top of it, which finds the services of the process. So a plugin of an engine requires a service of the process like any other, while the part of the process of a plugin never reaches a service of an engine, since none may run. A plugin of the process also has a part of the engine: its `start` and `stop` run for every engine of the window, where it hooks stages, registers types and listens to the events of that engine. That part requires the [services of the engine](#services-of-the-engine-in-a-plugin-of-the-process) that its `start` uses, and it starts before the plugins of the engine unless one of them provides such a service. What a plugin of C++ registers with `getOwner()` in `startProcess`, such as a provider of content keys, stays until the process stops it, and what it registers with it from `start` on ends with that engine. An [embedded app](../platform/embedded-apps.md) runs without the parts of the engine of the plugins of the process, and its registry withholds the services of the process that belong to the window, so it finds only the services that every app shares. A service that it withholds counts as missing: a plugin that requires or wraps one stops the embedded app, and one that requires it as optional gets an empty object and runs without it.

A plugin of the process publishes events for the engine of the window with `Kernel::publish`, from any thread. The engine delivers them on its frame thread at the start of the next frame, and events published while no engine runs, such as from `startProcess`, wait for the next engine. The type of the event is registered by the part of the engine of the plugin in its `start`.

```cpp
void CrashReporter::startProcess(haylen::core::Kernel& kernel) {
    install();
    kernel.publish(CrashFound{.pending = countPendingReports()});
}

void CrashReporter::start(haylen::core::Engine& engine) {
    engine.getTypes().add<CrashFound>();
}
```

### Services of the engine in a plugin of the process

The client of a store starts once in the process, while the network that its lobbies join belongs to each engine. The plugin requires such a service with `requireOfEngine`, or in C with the flag `HAYLEN_REQUIREMENT_ENGINE`:

```cpp
void StoreClient::define(haylen::core::PluginDefinition& definition) {
    definition.setId("my-store");
    definition.setScope(haylen::core::PluginDefinition::Scope::Process);
    definition.requireOfEngine(haylen::net::MatchmakersClient::kName, matchmakers, haylen::core::PluginDefinition::Need::Optional);
}

void StoreClient::start(haylen::core::Engine&) {
    if (matchmakers.table != nullptr) {
        haylen::net::MatchmakersClient(matchmakers).add("my-store.Lobbies", lobbies.getClient(), getOwner());
    }
}
```

Every engine writes its own object before it runs the `start` of the plugin, which runs after the plugin of the engine that provides the service started. The object is empty in `startProcess`, in `stopProcess` and between two engines. A service without a provider stops the app with a sentence that names both, unless the requirement is optional, as for any other plugin. An embedded app runs no part of the plugin, so it checks none of these requirements.

## Launch phases

The plugins of the process start, in the order of their set, before the first launch phase runs, and their hooks of each phase run once, in the order of the set:

| Phase | When it runs |
| --- | --- |
| `haylen.launch.early` | Before anything else of the process, for crash reporters and what must come first. |
| `haylen.launch.platform` | Once the application object of the platform exists. |
| `haylen.launch.ready` | Right before the first engine. |

Each platform runs the phases at its own points:

| Platform | Early | Platform |
| --- | --- | --- |
| macOS, Windows, Linux, iOS, iPadOS, Mac Catalyst, tvOS, visionOS and the web | The `main` of the SDL runtime, before the application object of Apple platforms is prepared. | Once SDL started, and on Apple platforms of UIKit when the application delegate will finish launching, before the native plugins load. |
| Android | When the library of the app loads. | When the first activity is created. |
| The Worker mode of the web | When the worker starts its module. | Right after the early phase, since the module of the worker is the application of the platform. |
| The headless player and the engine tests | Before the first engine. | Before the first engine. |

A phase that a platform reaches late runs every phase before it that has not run, so `haylen.launch.ready` always follows the others, and a port that calls only the `launch` of `haylen.core.Embedding` with the ready phase still runs all three. The plugins of the process stop in reverse order where the platform reports the end of the process, such as a quit on the desktops, while phones end processes without notice and a web page lives until it closes, so a plugin never relies on `stopProcess` to keep its data.

A plugin of an engine sometimes keeps something for the whole process, such as the threads of a library that every engine shares. It lets go of it with `Kernel::getLifetime`, which ends once the plugins of the process stopped, after the last engine ended:

```cpp
engine.getKernel().getLifetime().onEnd(&Threads::end);
```

The plugin `haylen.net.webrtc` ends the threads of its connections there. It waits at most two seconds for them, and only in an app that opened a connection.

### The early exit

While the process launches, before its first engine, a plugin of the process may end the process with `haylen.core.Process.exit(status, reason)`, or `Kernel::exit` in C++, such as a store client that restarts the game through itself. The kernel logs the reason, the launch hooks after it do not run, and the platform ends the process with the status before any engine starts. Once the process launched, the call answers `invalid`. Where the system forbids an app to end itself, on iOS, iPadOS, tvOS, visionOS and the web, the call answers `unsupported` with that sentence.

## Checks of the calls

Every build checks that each struct that a call passes into a provider of the engine has the type of its description. A debug build of the engine also checks that a function of the frame thread runs on the frame thread. A failed check fails the call with its sentence, and a function that answers no errors does nothing and writes the sentence to the log instead.
