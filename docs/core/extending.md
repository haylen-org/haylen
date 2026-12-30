# 🌱 Extending the engine

This guide shows how the engine grows through plugins, in 2D and in 3D, without a change to its source. It helps to choose where a feature lives, builds one plugin of Lua and one native plugin from start to end, and lists every extension point with an example. [Plugins](plugins.md) explains how the plugins of an engine work together, and the [guide of native plugins](../platform/plugins.md) explains the folder of a plugin and its parts on each platform.

## Where a feature lives

A plugin is one folder with a `plugin.json`, and it holds up to three kinds of code. Start with the first one that can do the work, since each one below it costs more to write and to test.

| Part | Written in | Pick it when | It cannot |
| --- | --- | --- | --- |
| Lua part, `source/` | Lua | The feature is made of what the Lua API already offers, or it adds entries to a registry whose functions run on the frame thread. | Run on other threads or reach the GPU device. |
| Engine part, `engine/` | C, C++ or any language that calls C | The feature runs for every particle, body or pixel, works on other threads, replaces a part of the engine or serves the desktops. | Call the frameworks of a phone in Swift, Kotlin or JavaScript. |
| Native parts, `apple/`, `android/`, `web/` | Swift, Objective-C, Kotlin, Java, JavaScript | The feature needs an API or an SDK of the system. | Run on Windows and Linux, where the engine part answers instead. |

One plugin may hold all of them, and the app sees one Lua module. A C++ app may also add plugins of its own from its sources, without a folder, as [a plugin of C++](plugins.md#a-plugin-of-c) shows.

Every part meets the engine at the same place, the [plugin contract](../tools/contract.md):

- A **service** is a set of functions with a name, such as `haylen.storage.Preferences`. A plugin uses a service, provides a new one, stands in front of one or takes the place of one.
- A **registry** is a service with an `add`. Each entry has an owner and leaves once its owner ends.
- A **stage** is a moment of the frame, such as `haylen.stage.update`. A plugin hooks its functions to it.

The parts of the engine meet each other through the same services and registries. Not every part is a service. A plugin of any language makes, changes and reads [textures and render targets](../graphics/rendering.md#textures-of-plugins-of-any-language) through services, while a few objects stand outside the contract, such as the 2D and 3D renderers. The engine provides these as source-only services, which are classes of C++, so only the plugins that a C++ app compiles from its own sources reach them, as [Services](plugins.md#services) explains. A plugin of any other language draws through the services of its dimension, and a plugin of Lua through the Lua API.

### The two dimensions

The contexts of 2D and of 3D never depend on each other, and an app may leave the graphics of one of them out. A plugin that serves both follows three rules:

- It asks for the services of each dimension as optional ones and does the work of the dimension that is there.
- It names what belongs to one dimension with `2d` or `3d` at the end, such as a component type `sway2d` and its sibling `sway3d`, and uses one word for one idea in both.
- It keeps what both share, such as the state of a simulation, in code that names no dimension.

2D measures in design units with `y` down, and 3D in meters with `y` up. The pages on the conventions of [2D](../2d/coordinates.md) and [3D](../3d/coordinates.md) list the rest.

## A plugin of Lua

This plugin holds Lua alone. It adds an easing curve, which tweens of nodes of 2D and of 3D take alike, a black bar over every GUI and the module that apps require. The command `haylen plugin new cinema` makes the folder, and a plugin of Lua alone keeps only `plugin.json`, `README.md` and `source/` of it.

```json
{
    "contract": 271,
    "id": "cinema",
    "name": "Cinema",
    "version": "1.0.0",
    "description": "A bar and a motion for the scenes that tell the story.",
    "platforms": ["ios", "catalyst", "tvos", "visionos", "macos", "android", "web", "windows", "linux"],
    "parts": {
        "lua": {"contributes": ["haylen.tweens.Easings", "haylen.ui.Layers"]}
    }
}
```

The list `contributes` names the registries that the plugin adds entries to. The engine reads it before any Lua runs. The file `source/plugin.lua` gives the entries. Each entry is a table with the parameters of the `add` of its registry, without the owner, since the plugin owns them. A table gives every function of the interface it stands for.

```lua
-- plugins/cinema/source/plugin.lua
local m = require('haylen.math')

local Cinema = {shown = 0, target = 0}

-- A camera that starts and stops softly.
local Dolly = {}

function Dolly:apply(progress)
    return progress * progress * (3 - 2 * progress)
end

-- A black bar over the top of the screen, which draws over the GUIs of the app and lets every input pass.
local Bar = {}

function Bar:hitTest(point)
    return false
end

function Bar:handlePointer(event)
    return false
end

function Bar:handleKey(event)
    return false
end

function Bar:handleAction(event)
    return false
end

function Bar:isAnimating()
    return Cinema.shown ~= Cinema.target
end

function Bar:draw(painter)
    if Cinema.shown > 0 then
        local black = m.color(0, 0, 0, 1)
        painter:fillRect(m.rect2d(0, 0, 10000, 80 * Cinema.shown), 0, black)
    end
end

-- Opens and closes the bar in a quarter of a second, once the scripts of the app updated.
function Cinema.move(seconds)
    local step = seconds * 4
    if Cinema.shown < Cinema.target then
        Cinema.shown = math.min(Cinema.target, Cinema.shown + step)
    else
        Cinema.shown = math.max(Cinema.target, Cinema.shown - step)
    end
end

-- The service that the module of the plugin reaches.
local Director = {}

function Director.setBar(visible)
    Cinema.target = visible and 1 or 0
end

Cinema.hooks = {{stage = 'haylen.stage.lateUpdate', run = Cinema.move, after = {'haylen.lua'}}}
Cinema.provides = {['cinema.Director'] = Director}
Cinema.contributes = {
    ['haylen.tweens.Easings'] = {{name = 'cinema.dolly', easing = Dolly}},
    ['haylen.ui.Layers'] = {{layer = Bar, order = 100}},
}

return Cinema
```

The file `source/init.lua` is the module that apps require:

```lua
-- plugins/cinema/source/init.lua
local plugins = require('haylen.plugins')

local cinema = {}

-- Shows or hides the bar at the top of the screen.
function cinema.setBar(visible)
    plugins.service('cinema.Director').setBar(visible)
end

return cinema
```

The app lists the plugin in `haylen.json` with `"plugins": {"cinema": {}}` and uses it in both dimensions:

```lua
local cinema = require('cinema')
local m = require('haylen.math')
local tween = require('haylen.tween')

cinema.setBar(true)

-- A node of 2D and a node of 3D move with the same curve.
tween.to(hero2d, 1.5, {position = m.vec2(640, 360)}, {ease = 'cinema.dolly'})
tween.to(hero3d, 1.5, {position = m.vec3(0, 1, -4)}, {ease = 'cinema.dolly'})
```

A Lua part also provides and wraps whole services, as [the plugin file](../platform/plugins.md#the-plugin-file) describes. A change of `source/plugin.lua` restarts the app in development, while a change of `source/init.lua` reloads in place.

## A native plugin

This plugin blows gusts of wind over a scene. The engine part makes the wind and shows it in both dimensions, a gauge in 2D and the parameters that bend the plants in 3D. The native parts shake the phone, which only the system can do. Two commands make an app to play it in and the folder of the plugin, with a working part for every platform:

```sh
haylen app new breeze
haylen plugin new wind
```

The files below take the place of the examples in `wind`. This plugin needs none of the other sources of `engine/`, nor the folders `tests/` and `tooling/`, so delete them.

```text
wind/
  plugin.json
  source/init.lua
  engine/CMakeLists.txt
  engine/WindEngine.hpp
  engine/WindEngine.cpp
  apple/WindPlugin.swift
  android/
  web/wind.js
```

```json
{
    "contract": 271,
    "id": "wind",
    "name": "Wind",
    "version": "1.0.0",
    "description": "Gusts of wind for scenes of 2D and of 3D.",
    "platforms": ["ios", "macos", "android", "web", "windows", "linux"],
    "parts": {
        "lua": {},
        "engine": {"cmake": "engine", "entry": "haylen_plugin_wind"},
        "apple": {"class": "WindPlugin", "sources": "apple", "platforms": ["ios"]},
        "android": {"module": "android", "class": "com.haylen.plugins.wind.WindPlugin"},
        "web": {"module": "web/wind.js"}
    },
    "parameters": {
        "strength": {"type": "number", "description": "How hard the wind blows, from 0 to 1.", "default": 0.5}
    }
}
```

The number of `contract` is the version of the plugin contract that you wrote the plugin for. The command wrote the one of your Haylen into `plugin.json`, so keep that number.

### The engine part

A few words of the contract come back in the code:

- The **definition** is the struct in which a plugin describes itself: its id, the services it needs and the functions that the engine calls.
- A **requirement** names a service. The engine writes the object of the service into its `resolved` before the part starts.
- A **client**, such as `core::LifetimesClient`, is the C++ class that calls the functions of a service.
- An **owner** holds everything that the part makes. Once it ends, all of that goes.
- A **handle** is the number that stands for something the engine keeps for the part, such as the list of draws of the gauge.

The engine part fills a definition with the services it needs and the stages it hooks. It compiles against the headers of the engine alone and links no engine, since the desktop player loads it as a library. The clients of the C++ layer, such as `graphics3d::Parameters3DClient`, are complete in their headers, so an engine part calls every service through them. It implements an interface the same way, with a class that derives the provider of the interface, such as `text::FontFormatProvider`. A value of any kind, such as the parameters of the plugin, is a `core::Variant`, which is complete in its header too, as `begin` reads one below.

```cpp
// plugins/wind/engine/WindEngine.hpp
#pragma once

#include <array>

#include "haylen/contract/HaylenContract.h"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_wind(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace wind_plugin {

// The engine part of the wind plugin, which blows gusts over the scenes of both dimensions.
class WindEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static HaylenResult update(void* self, const HaylenStageContext* context, HaylenError* error);
    static HaylenResult render(void* self, const HaylenStageContext* context, HaylenError* error);

    void begin();
    void blow(float seconds);
    void drawGauge();

    HaylenObject lifetimes{};
    HaylenObject parameters{};
    HaylenObject replies{};
    HaylenObject lists{};
    HaylenObject canvases{};
    HaylenObject parameters3d{};
    std::array<HaylenServiceRequirement, 6> requirements{};
    std::array<HaylenStageHook, 2> hooks{};
    HaylenOwner owner = 0;
    HaylenHandle gauge = 0;
    float strength = 0.0F;
    float time = 0.0F;
    float level = 0.0F;
};

} // namespace wind_plugin
```

```cpp
// plugins/wind/engine/WindEngine.cpp
#include "WindEngine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>

#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/3d/graphics/Parameters3DClient.hpp"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/PluginParametersClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/platform/NativeRepliesClient.hpp"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_wind(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return wind_plugin::WindEngine::define(definition);
}

namespace wind_plugin {

using haylen::core::ContractGuard;
using haylen::core::ContractValues;
using haylen::graphics2d::Canvases2DClient;
using haylen::graphics2d::DrawLists2DClient;
using haylen::graphics3d::Parameters3DClient;

// Each definition takes an object of its own, which `release` frees. The services of both dimensions are optional, since an app may remove the graphics of one of them.
HaylenResult WindEngine::define(HaylenPluginDefinition* definition) {
    auto wind = std::make_unique<WindEngine>();
    wind->requirements = {{
        {.service = ContractValues::toC(haylen::core::LifetimesClient::kName), .flags = 0, .resolved = &wind->lifetimes},
        {.service = ContractValues::toC(haylen::core::PluginParametersClient::kName), .flags = 0, .resolved = &wind->parameters},
        {.service = ContractValues::toC(haylen::platform::NativeRepliesClient::kName), .flags = 0, .resolved = &wind->replies},
        {.service = ContractValues::toC(DrawLists2DClient::kName), .flags = HAYLEN_REQUIREMENT_OPTIONAL, .resolved = &wind->lists},
        {.service = ContractValues::toC(Canvases2DClient::kName), .flags = HAYLEN_REQUIREMENT_OPTIONAL, .resolved = &wind->canvases},
        {.service = ContractValues::toC(Parameters3DClient::kName), .flags = HAYLEN_REQUIREMENT_OPTIONAL, .resolved = &wind->parameters3d},
    }};
    wind->hooks[0].stage = ContractValues::toC(HAYLEN_STAGE_UPDATE);
    wind->hooks[0].run = &WindEngine::update;
    wind->hooks[1].stage = ContractValues::toC(HAYLEN_STAGE_RENDER);
    wind->hooks[1].run = &WindEngine::render;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = ContractValues::toC("wind");
    definition->name = ContractValues::toC("Wind");
    definition->version = ContractValues::toC("1.0.0");
    definition->requirements = wind->requirements.data();
    definition->requirementCount = wind->requirements.size();
    definition->stages = wind->hooks.data();
    definition->stageCount = wind->hooks.size();
    definition->start = &WindEngine::start;
    definition->stop = &WindEngine::stop;
    definition->release = &WindEngine::release;
    definition->self = wind.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult WindEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    return ContractGuard::run(error, [self] { static_cast<WindEngine*>(self)->begin(); });
}

// Everything the plugin made belongs to its owner, so its end leaves nothing behind.
void WindEngine::stop(void* self) {
    auto* plugin = static_cast<WindEngine*>(self);
    if (plugin->owner != 0) {
        haylen::core::LifetimesClient(plugin->lifetimes).end(std::exchange(plugin->owner, 0));
    }
}

// The engine stops only a part that started, so the owner that a failed start left ends here.
void WindEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<WindEngine> wind(static_cast<WindEngine*>(self));
}

HaylenResult WindEngine::update(void* self, const HaylenStageContext* context, HaylenError* error) {
    return ContractGuard::run(error, [self, context] { static_cast<WindEngine*>(self)->blow(static_cast<float>(context->delta)); });
}

HaylenResult WindEngine::render(void* self, const HaylenStageContext*, HaylenError* error) {
    return ContractGuard::run(error, [self] { static_cast<WindEngine*>(self)->drawGauge(); });
}

// The parameter has a default, so the map always holds it.
void WindEngine::begin() {
    const haylen::core::Variant values = haylen::core::PluginParametersClient(parameters).get("wind");
    strength = static_cast<float>(values.find("strength")->getNumber());
    owner = haylen::core::LifetimesClient(lifetimes).create({});
    if (lists.table != nullptr) {
        gauge = DrawLists2DClient(lists).create(owner, {.capacity = 1});
    }
}

// A gust rises and falls every few seconds, and the app hears each one as it begins.
void WindEngine::blow(float seconds) {
    const float before = level;
    time += seconds;
    level = std::max(0.0F, std::sin(time)) * strength;
    if (before == 0.0F && level > 0.0F) {
        haylen::platform::NativeRepliesClient(replies).emit({.name = "wind.gusted", .payload = "{}"});
    }

    if (parameters3d.table != nullptr) {
        const Parameters3DClient shared(parameters3d);
        shared.set("wind", "wind_push", std::array{level, 0.0F, 0.0F});
        shared.set("wind", "wind_time", std::array{time});
    }
}

// The gauge is a line of the screen that grows with the wind.
void WindEngine::drawGauge() {
    if (canvases.table == nullptr || level == 0.0F) {
        return;
    }

    const DrawLists2DClient recorder(lists);
    const std::array points{HaylenVec2{24.0F, 24.0F}, HaylenVec2{24.0F + 160.0F * level, 24.0F}};
    recorder.clear(gauge);
    recorder.addPolyline(gauge, points, {.width = 6.0F, .color = haylen::math::Color::white(), .cap = DrawLists2DClient::Cap::Round});

    const Canvases2DClient screen(canvases);
    screen.beginScreen({.order = 100});
    screen.draw(gauge);
}

} // namespace wind_plugin
```

Five things in it hold for every engine part:

- The entry is `haylen_plugin_` with the id of the plugin, and it only makes the object of the plugin and fills the definition.
- Every definition has an object of its own and `release` frees it, since two engines may hold the plugin at once, such as those of an app and of an [embedded app](../platform/embedded-apps.md). [The object of a definition](plugins.md#the-object-of-a-definition) explains it.
- A service that an app may leave out is optional, and its object is empty when nobody provides it.
- What the plugin makes takes the owner of the plugin, and `stop` ends that owner.
- The functions that the engine calls run through `core::ContractGuard`, so no C++ exception crosses the contract and a failure reaches the app as a sentence.

The project of the part finds the SDK of the engine:

```cmake
# plugins/wind/engine/CMakeLists.txt
cmake_minimum_required(VERSION 3.28...4.4)
project(wind-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-wind WindEngine.cpp)
target_link_libraries(haylen-plugin-wind PRIVATE haylen::native)
target_compile_features(haylen-plugin-wind PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-wind PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
```

### The native parts

Each native part answers the method `wind.shake` with the API of its system.

```swift
// plugins/wind/apple/WindPlugin.swift
import UIKit

@objc(WindPlugin)
final class WindPlugin: NSObject, HaylenPlugin {
    struct Shake: Codable {
        let strength: Double
    }

    func start(with context: HaylenPluginContext) {
        context.addHandler("shake") { (shake: Shake) async throws -> Shake in
            UIImpactFeedbackGenerator(style: .medium).impactOccurred(intensity: shake.strength)
            return shake
        }
    }
}
```

```kotlin
// plugins/wind/android/src/main/kotlin/WindPlugin.kt
package com.haylen.plugins.wind

import android.view.HapticFeedbackConstants
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

class WindPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        context.addHandler("shake") { _, reply ->
            context.runOnMainThread {
                context.activity()?.window?.decorView?.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS)
                reply.success(JSONObject())
            }
        }
    }
}
```

```js
// plugins/wind/web/wind.js
export default class WindPlugin {
    start(context) {
        context.addHandler("shake", (params) => WindPlugin.shake(params));
    }

    static shake(params) {
        navigator.vibrate?.(params.strength * 100);
        return {};
    }
}
```

### The Lua module

The module joins the parts into one API. It hears the event of the engine part and calls the native parts only on the platforms that have one, so an app uses it the same way everywhere.

```lua
-- plugins/wind/source/init.lua
local bridge = require('haylen.bridge')
local haylen = require('haylen')

local handle = bridge.plugin('wind')
local shakes = {ios = true, android = true, web = true}
local wind = {}

-- Calls the listener as each gust begins, until its owner ends.
function wind.on(event, listener, options)
    if event ~= 'gusted' then
        error('The only event of "wind" is "gusted".', 2)
    end
    return handle:on(event, listener, options)
end

-- Shakes the phone or the tablet, and does nothing on a computer.
function wind.shake(strength)
    if shakes[haylen.platform] then
        handle:send('shake', {strength = strength})
    end
end

return wind
```

```lua
local wind = require('wind')

wind.on('gusted', function()
    wind.shake(0.8)
end, {owner = self})
```

In a scene of 2D the gauge shows by itself. In a scene of 3D, every surface whose shader declares the block `scene_wind` bends with the gusts, as [parameters that materials share](../3d/surfaces.md#parameters-that-materials-share) shows with the shader of a plant.

### Try it

Add the plugin to the app and play it:

```sh
haylen plugin add wind breeze
haylen app run breeze
```

The first run compiles the engine, which takes a while, and then the engine part. A white line at the top left of the window grows and shrinks with the wind. Put the listener above into the `enter` of the scene of `breeze/source/main.lua`, with a `print` in it, and the log gets a line as each gust begins, every six seconds. When you change a file of the plugin in `wind`, add it again, or list the folder once with `haylen plugin add wind breeze --reference`, so the app reads it where it lies.

The same app plays without a window, which suits a test or a machine without a screen. The command `haylen app build breeze --target player` builds the engine part, and its result names the list of engine parts that the headless player takes with `--plugins`, as [the test project](../tools/testing.md#the-test-project) shows.

Three mistakes stop a first plugin often:

| The app says | What to do |
| --- | --- |
| `The plugin "wind" was built for version 41 of the plugin contract, while this engine runs version 42. Build the plugin again with this version of Haylen.` | The library is older or newer than the player. Build the app again. |
| `No installed SDK holds the engine for "player" on "arm64".` | A command that never builds, such as `haylen project inspect`, found no engine. Run the `sdk build` command that the sentence names. |
| `The plugin "wind" failed in "haylen.stage.render".`, followed by a reason | A function of the engine part failed in that stage, and the reason says what the service refused. |

The command `haylen plugin test` runs the tests of an engine part once it has some, as the [commands](../reference/commands.md) describe.

## Every extension point

The tables list every registry of the contract by its context. The column `Lua` names the function of the Lua API that adds an entry from a script, `contributes` for a registry that the file `source/plugin.lua` of a plugin adds to, or a dash for one that only native code reaches. The column `Example` leads to code that adds an entry. The [reference of the contract](../reference/contract.md) lists the functions of each one.

### Core

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.ai.BehaviorNodes` | Kinds of nodes of behavior trees. | - | [AI](ai.md#kinds-of-nodes-and-shapes-of-curves) |
| `haylen.ai.CurveShapes` | Shapes of response curves of utility selectors. | - | [Below](#a-shape-of-response-curves) |
| `haylen.animation.BlendNodes` | Kinds of nodes that blend poses. | - | [2D animation](../2d/animation.md#tracks-and-blend-nodes-of-plugins) |
| `haylen.animation.Tracks` | Kinds of tracks of clips. | - | [2D animation](../2d/animation.md#tracks-and-blend-nodes-of-plugins) |
| `haylen.conversation.Functions` | Functions that conditions of a conversation call. | `conversation.addFunction`, `contributes` | [`haylen.conversation`](../lua-api/conversation.md#conversationaddfunctionname-function-options) |
| `haylen.conversation.StepTypes` | Kinds of steps of a conversation. | `conversation.addStepType`, `contributes` | [`haylen.conversation`](../lua-api/conversation.md#conversationaddsteptypekey-run-options) |
| `haylen.core.Applications` | Kinds of apps, such as those of another language. | - | [Language runtimes](languages.md#a-runtime-of-c) |
| `haylen.core.BackgroundTasks` | The work that the system woke the app for. | `contributes` | [Background tasks](../platform/plugins.md#apple-background-tasks) |
| `haylen.core.ErrorScreens` | Screens that show an error of the app. | - | [The error screen](architecture.md#the-error-screen) |
| `haylen.core.Snapshots` | Parts of the state of a simulation. | `snapshots.addTable`, `contributes` | [`haylen.snapshots`](../lua-api/snapshots.md) |
| `haylen.core.StageHooks` | Functions of a stage, added while the app runs. | `stages.add`, `contributes` | [Hooks added while the app runs](plugins.md#hooks-added-while-the-app-runs) |
| `haylen.core.Types` | Types whose properties tools read, save and animate. | - | [Types of plugins](types.md#types-of-plugins) |
| `haylen.localization.CatalogSources` | Sources of the texts of a language. | `contributes` | [Texts from plugins](localization.md#texts-from-plugins) |
| `haylen.localization.PluralRules` | Plural rules of a language. | `localization.addPluralRules`, `contributes` | [`haylen.localization`](../lua-api/localization.md#localizationaddpluralruleslanguage-rules-options) |
| `haylen.lua.Autoloads` | App-wide modules of a plugin. | `haylen.autoload` | [Autoloads of plugins](lua.md#autoloads-of-plugins) |
| `haylen.lua.Modules` | Lua modules that scripts require. | - | [A module of a plugin](lua.md#a-module-of-a-plugin-of-any-language) |
| `haylen.lua.Searchers` | Where `require` finds modules of other places. | - | [Searchers of modules](lua.md#searchers-of-modules) |
| `haylen.lua.Services` | Objects that scripts reach by name. | `contributes` | [Services for scripts](lua.md#services-for-scripts) |
| `haylen.nodes.ComponentTypes` | Component types of nodes of both dimensions. | `nodes.addComponentType` | [`haylen.nodes`](../lua-api/nodes.md#nodesaddcomponenttypetype-options) |
| `haylen.nodes.PrefabKinds` | Kinds of assets that build nodes, as a prefab does. | - | [Below](#nodes-of-a-scene) |
| `haylen.scenes.Effects` | Effects of the transitions of scenes. | `scene.addEffect` | [`haylen.scene`](../lua-api/scene.md#sceneaddeffectname-factory-options) |
| `haylen.scenes.SceneTypes` | Kinds of scenes that changes name. | `contributes` | [Lifecycle](lifecycle.md#scenes-from-a-plugin) |
| `haylen.storage.SaveBackends` | Stores of the save slots outside the device. | - | [Below](#a-backend-of-save-slots) |
| `haylen.storage.SettingsSections` | Settings that the preferences keep. | `contributes` | [Settings of the subsystems](storage.md#settings-of-the-subsystems) |
| `haylen.tweens.Easings` | Easing curves. | `tween.addEasing`, `contributes` | [A plugin of Lua](#a-plugin-of-lua) |
| `haylen.tweens.Interpolators` | Blends of two values. | `tween.addInterpolator`, `contributes` | [`haylen.tween`](../lua-api/tween.md#tweenaddinterpolatorname-interpolate-options) |
| `haylen.tweens.Motions` | Shapes that a value follows between two ends. | `tween.addMotion`, `contributes` | [`haylen.tween`](../lua-api/tween.md#tweenaddmotionname-functions-options) |

### 2D

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.animation2d.SkeletonModifiers2D` | Kinds of skeleton modifiers, such as a cape that swings. | `animation2d.addModifierKind` | [Animators from plugins](../2d/animation.md#animators-from-plugins) |
| `haylen.navigation2d.Backends2D` | Path finders. | - | [Below](#a-backend-of-2d-navigation) |
| `haylen.particles2d.Modules2D` | Changes to the particles of an emitter. | - | [Modules of plugins](../2d/particles.md#modules-of-plugins) |
| `haylen.physics2d.Backends2D` | Physics engines. | - | [Below](#a-backend-of-2d-physics) |

The services `haylen.graphics2d.DrawLists2D` and `Canvases2D` draw from a stage, as the gauge of the [native plugin](#a-native-plugin) does, place a list [among the sprites of the app](../2d/graphics.md#lists-among-the-sprites-of-an-app) and shade the whole screen with [a shader of the plugin](../2d/graphics.md#effects-of-the-screen-from-plugins), `haylen.graphics2d.Drawables2D` shows such a list in a component of a node, as [drawings of components](../2d/nodes.md#drawings-of-components) shows, `haylen.graphics2d.TileMaps2D` draws the Tiled maps that it holds, as [maps from plugins](../2d/tiled.md#maps-from-plugins) shows, `haylen.lighting2d.Lighting2D` tells how much light a place gets, as [2D lighting](../2d/lighting.md#lights-from-plugins) shows, `haylen.animation2d.Animators2D` reaches the skeletons, the layers, the modifiers and the poses of characters, and `Skeletons2D` and `SpriteAtlases2D` make what they play, as [2D animation](../2d/animation.md#animators-from-plugins) shows, `haylen.animation2d.SpriteAnimators2D` plays the frames of an atlas in a sprite, as [sprite animators from plugins](../2d/animation.md#sprite-animators-from-plugins) shows, `haylen.graphics2d.AnimatedBatches2D` plays and draws a crowd of thousands in a few calls, as [animated batches from plugins](../2d/animation.md#animated-batches-from-plugins) shows, `haylen.animation.StateGraphs` and `StateGraphPlayers` pick the clips of characters of both dimensions by their state, as [state graphs from plugins](animation.md#state-graphs-from-plugins) shows, `haylen.navigation2d.NavMeshes2D` asks the navigation meshes of the app for paths, sends agents over them and hands out the meshes that a plugin made, as [2D navigation](../2d/navigation.md#meshes-of-the-app-from-plugins) shows, `haylen.particles2d.Emitters2D` plays effects in the nodes and steers their emitters, as [2D particles](../2d/particles.md#emitters-of-nodes-from-plugins) shows, `haylen.physics2d.Worlds2D` and `Bodies2D` cast rays through the physics of a scene, push its bodies and hear its contacts, as [2D physics](../2d/physics.md#worlds-and-bodies-from-plugins) shows, `Joints2D` and `Characters2D` join those bodies and [walk characters](../2d/physics.md#joints-and-characters-from-plugins) among them, `Vehicles2D` and `Ragdolls2D` drive the [cars and the ragdolls](../2d/physics.md#vehicles-and-ragdolls-from-plugins) of the app, and a plugin makes and asks the spatial structures of the engine through [`haylen.spatial2d.Indexes2D`](../2d/spatial.md#indexes-from-plugins). The materials of `haylen.graphics2d.Materials2D` shade its draws with [shaders of its own](../2d/graphics.md#draw-lists-of-plugins-of-any-language).

### 3D

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.animation3d.SkeletonModifiers3D` | Kinds of skeleton modifiers, such as a solver of inverse kinematics. | `animation3d.addModifierKind` | [Modifiers of plugins](../3d/animation.md#modifiers-of-plugins) |
| `haylen.gltf.Extensions3D` | Extensions of glTF, such as a compression of a studio. | `gltf.addExtension` | [Extensions that hold packed data](../3d/gltf.md#extensions-that-hold-packed-data) |
| `haylen.graphics3d.Antialiasings3D` | Antialiasing methods, such as upscalers. | `graphics3d.addAntialiasing` | [`haylen.graphics3d`](../lua-api/graphics3d.md#graphics3daddantialiasingname-antialiasing-options) |
| `haylen.graphics3d.BehaviorOperations3D` | Operations of the behavior graphs of glTF files. | `graphics3d.addBehaviorOperation`, `contributes` | [`haylen.graphics3d`](../lua-api/graphics3d.md#graphics3daddbehavioroperationextension-name-definition-options) |
| `haylen.graphics3d.CameraControls3D` | Kinds of camera control. | - | [Controls of plugins](../3d/cameras.md#controls-of-plugins) |
| `haylen.graphics3d.Passes3D` | Passes that draw the scene again. | `graphics3d.addPass` | [`haylen.graphics3d`](../lua-api/graphics3d.md#graphics3daddpassname-pass-options) |
| `haylen.graphics3d.PickSources3D` | Places of the instances that a plugin drives, which the gizmo of the inspector shows and moves. | `graphics3d.addPickSource`, `contributes` | [Places that a script or a plugin keeps](../3d/gizmos.md#places-that-a-script-or-a-plugin-keeps) |
| `haylen.graphics3d.PostEffects3D` | Effects of the finished image. | `graphics3d.addPostEffect` | [Plugins of any language](../3d/rendering.md#plugins-of-any-language) |
| `haylen.graphics3d.ToneMappings3D` | Tone mappings. | `graphics3d.addToneMapping` | [`haylen.graphics3d`](../lua-api/graphics3d.md#graphics3daddtonemappingname-shader-options) |
| `haylen.graphics3d.ViewEffects3D` | Effects of the screen, such as an ambient occlusion or reflections. | - | [Effects of plugins of any language](../3d/post-processing.md#effects-of-plugins-of-any-language) |
| `haylen.navigation3d.Backends3D` | Path finders. | - | [Below](#a-backend-of-3d-navigation) |
| `haylen.particles3d.Modules3D` | Changes to the particles of an emitter. | - | [Modules of plugins](../3d/particles.md#modules-of-plugins) |
| `haylen.physics3d.Backends3D` | Physics engines. | - | [Below](#a-backend-of-3d-physics) |
| `haylen.procedural3d.Booleans3D` | Booleans that join, cut and intersect meshes. | - | [Procedural generation 3D](../3d/procedural.md#booleans-from-plugins) |
| `haylen.terrain3d.TileSources3D` | Sources of the ground of large worlds. | - | [Sources of tiles](../3d/terrain.md#sources-of-tiles) |

The worlds that the arcs of teleports meet are no registry of the contract, since scripts hand them over: the Lua module of a plugin adds its own, as [below](#a-world-that-arcs-meet).

The services `haylen.graphics3d.Meshes3D`, `Materials3D`, `Models3D`, `RenderWorlds3D`, `Cameras3D` and `Views3D` draw a scene of a plugin, as [scenes of plugins](../3d/rendering.md#scenes-of-plugins) shows with an example, `haylen.terrain3d.Terrains3D` makes and digs terrains, as [terrains of plugins](../3d/terrain.md#terrains-of-plugins) shows, `haylen.terrain3d.Tilesets3D` and `TileMaps3D` make tilesets and lay out maps of them, as [tile maps of plugins](../3d/tile-maps.md#tile-maps-of-plugins) shows, `Parameters3D` sets the numbers that materials share, as the [native plugin](#a-native-plugin) does, `haylen.lighting3d.LightProbes3D` and `LightProfiles3D` bring light that a plugin baked, as [baked light of plugins](../3d/light-probes.md#baked-light-of-plugins) shows, `haylen.animation3d.Animators3D` reaches the clips, the layers, the modifiers, the root motion and the poses of characters, and `Skeletons3D` and `Clips3D` make what they play, as [3D animation](../3d/animation.md#animators-from-plugins) shows, their clips follow the [state graphs](animation.md#state-graphs-from-plugins) of plugins, `Timelines3D` and `TimelinePlayers3D` of the same context play cinema scenes, as [timelines from plugins](../3d/animation.md#timelines-from-plugins) shows, `haylen.physics3d.Worlds3D`, `Bodies3D` and `Shapes3D` cast rays through the physics of a scene, push its bodies and hear its contacts, as [3D physics](../3d/physics.md#worlds-and-bodies-from-plugins) shows, `Joints3D` and `Characters3D` join those bodies and [walk characters](../3d/physics.md#joints-and-characters-from-plugins) among them, `Vehicles3D` and `Ragdolls3D` drive the [cars and the ragdolls](../3d/physics.md#vehicles-and-ragdolls-from-plugins) of the app, `haylen.navigation3d.NavMeshes3D` and `Agents3D` ask the navigation meshes of the app for paths, give a world the mesh that a plugin made and send its agents on their way, as [3D navigation](../3d/navigation.md#meshes-and-agents-of-the-app-from-plugins) shows, `haylen.particles3d.Emitters3D` plays effects in the nodes and steers their emitters, as [3D particles](../3d/particles.md#emitters-of-nodes-from-plugins) shows, `Cloths3D` and `Fluids3D` of the same context hang the cloths of a plugin in the wind and pour its liquids, as [cloths and liquids of plugins](../3d/particles.md#cloths-and-liquids-of-plugins) shows, and a plugin makes and asks the spatial structures of the engine through [`haylen.spatial3d.Indexes3D`](../3d/spatial.md#indexes-from-plugins).

### Graphics, video and text

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.gpu.DeviceRequests` | What the GPU device needs as it starts. | - | [The creation of the device](../graphics/rhi.md#the-creation-of-the-device) |
| `haylen.gpu.Devices` | The device of a graphics API, or a wrapper of the device that it has. | - | [A device of a plugin](../graphics/rhi.md#a-device-of-a-plugin) |
| `haylen.graphics.FrameSources` | Renderers that join the frame. | - | [Frame sources](../graphics/rendering.md#frame-sources-of-plugins-of-any-language) |
| `haylen.graphics.ImageDecoders` | Image formats. | - | [Image formats of plugins](../graphics/rendering.md#image-formats-of-plugins) |
| `haylen.graphics.OutputTaps` | Readers of the images that the app shows. | - | [Taps of outputs](../graphics/rendering.md#taps-of-outputs) |
| `haylen.graphics.VectorFormats` | Formats of vector images. | - | [Vector formats of plugins](../2d/graphics.md#vector-formats-of-plugins) |
| `haylen.graphics.VideoDecoders` | Video formats. | - | [Video formats of plugins](../graphics/video.md#video-formats-of-plugins) |
| `haylen.text.Effects` | Effects that tags of rich text run. | `text.addEffect` | [Effects of plugins](../graphics/text.md#effects-of-plugins) |
| `haylen.text.FontFamilies` | Families of fonts by name. | `text.addFontFamily` | [`haylen.text`](../lua-api/text.md#textaddfontfamilyname-family-options) |
| `haylen.text.FontFormats` | Font formats. | - | [Below](#a-font-format) |
| `haylen.text.Icons` | Icons of rich text by name. | `text.addIcon` | [Icons of plugins](../graphics/text.md#icons-of-plugins) |
| `haylen.text.LanguageSegmenters` | Where the words and lines of a language break. | `text.addLanguageSegmenter`, `contributes` | [`haylen.text`](../lua-api/text.md#textaddlanguagesegmentersegmenter-options) |
| `haylen.text.Shapers` | Shapers that turn text into glyphs. | - | [Shapers of plugins](../graphics/text.md#shapers-of-plugins) |

### UI

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.ui.AccessibilityProviders` | What screen readers read for what a plugin draws. | `contributes` | [Below](#elements-for-screen-readers) |
| `haylen.ui.ComponentKinds` | Kinds of nodes of a GUI, with events of their own, whose painter takes draw lists and the fonts of the theme. | `ui.addComponent`, `contributes` | [`haylen.ui`](../lua-api/ui.md#uiaddcomponentkind-definition-options) |
| `haylen.ui.FilePreviews` | Views of the files of a type. | `ui.addFilePreview` | [File previews](../ui/tools.md#file-previews) |
| `haylen.ui.LanguageProviders` | Language services of the code editor. | `ui.addLanguageProvider`, `contributes` | [`haylen.ui`](../lua-api/ui.md#uiaddlanguageproviderdefinition) |
| `haylen.ui.Layers` | Layers under and over the GUIs. | `contributes` | [A plugin of Lua](#a-plugin-of-lua) |
| `haylen.ui.MessageStyles` | Styles of messages. | `ui.addMessageStyle`, `contributes` | [`haylen.ui`](../lua-api/ui.md#uiaddmessagestylename-style-options) |
| `haylen.ui.NavigationEffects` | Effects of the transitions of screens. | `ui.addNavigationEffect`, `contributes` | [`haylen.ui`](../lua-api/ui.md#uiaddnavigationeffectname-pose-options) |
| `haylen.ui.PresentationStyles` | Styles of presentations. | `ui.addPresentationStyle`, `contributes` | [`haylen.ui`](../lua-api/ui.md#uiaddpresentationstylename-style-options) |
| `haylen.ui.PropertyEditors` | Editors of the properties in an inspector. | `ui.addPropertyEditor`, `contributes` | [Property editors of plugins](../ui/tools.md#property-editors-of-plugins) |
| `haylen.ui.TextInputSessions` | Text fields that a plugin draws itself. | `contributes` | [Below](#a-text-field-of-a-plugin) |
| `haylen.ui.Themes` | Themes of the UI by name. | `ui.addTheme` | [Themes of plugins](../ui/ui.md#themes-of-plugins) |

### Input and audio

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.audio.Decoders` | Sound formats. | - | [Sound formats of plugins](../audio/audio.md#sound-formats-of-plugins) |
| `haylen.input.ActionSources` | Systems that bind the actions themselves. | `input.addActionSource` | [`haylen.input`](../lua-api/input.md#inputaddactionsourceaction-layouts-options) |
| `haylen.input.Devices` | Devices of input. | `contributes` | [Devices of plugins](../input/input.md#devices-of-plugins) |
| `haylen.input.Filters` | Filters that hear the input before the app and take what they handle. | `input.addFilter`, `contributes` | [`haylen.input`](../lua-api/input.md#inputaddfilterfn-options) |
| `haylen.input.GamepadMappings` | The labels of the buttons of a gamepad. | `input.addGamepadMapping` | [`haylen.input`](../lua-api/input.md#inputaddgamepadmappingmapping) |
| `haylen.input.GlyphSets` | Pictures of keys and buttons. | `input.addGlyphSet`, `contributes` | [`haylen.input`](../lua-api/input.md#inputaddglyphsetfn-options) |
| `haylen.input.Recognizers` | Gestures. | `input.addRecognizer`, `contributes` | [`haylen.input`](../lua-api/input.md#inputaddrecognizertypes-fn-options) |
| `haylen.input.Settings` | Settings of the input for a while. | `input.addSettings` | [`haylen.input`](../lua-api/input.md#inputaddsettingssettings-options) |
| `haylen.input.Triggers` | Ways to press an action. | - | [Triggers and contexts](../input/input.md#triggers-and-contexts) |
| `haylen.input.Users` | Players who share one machine. | `input.addUser` | [`haylen.input`](../lua-api/input.md#inputadduseroptions) |
| `haylen.input.VirtualGamepads` | Gamepads that the plugin moves. | `input.addGamepad`, `contributes` | [Virtual gamepads](../input/input.md#virtual-gamepads) |

### Files, content and network

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.assets.Types` | Types of assets, and [converters](../content/loading.md#files-of-other-formats) of files into those that a type reads. | `assets.addType` | [`haylen.assets`](../lua-api/assets.md#assetsaddtypetype-options) |
| `haylen.content.KeyProviders` | Keys that open a protected release. | - | [Keys that arrive later](../content/content.md#keys-that-arrive-later) |
| `haylen.content.PackSources` | Stores that deliver packs. | `content.addPackSource` | [`haylen.content`](../lua-api/content.md#contentaddpacksourcefn-options) |
| `haylen.content.Stores` | Where the downloaded content stays. | - | [Below](#a-store-of-the-content) |
| `haylen.content.UpdateScreens` | Screens that cover the first download. | - | [The update screen](../content/content.md#the-update-screen) |
| `haylen.io.FileSystems` | File systems by scheme. | - | [File systems of plugins](architecture.md#file-systems-of-plugins) |
| `haylen.io.Mounts` | Packages over the package of the app, such as mods, as an object of the plugin or as a folder or a zip file of the disk. | - | [Mounted packages](architecture.md#mounted-packages) |
| `haylen.net.Authenticators` | Ways to sign the player in. | `contributes` | [Below](#an-authenticator) |
| `haylen.net.HttpInterceptors` | Steps of the HTTP requests of the app, its plugins and its scripts. | `contributes` | [Interceptors](../network/networking.md#interceptors) |
| `haylen.net.Matchmakers` | Places where players meet before a match. | `contributes` | [Below](#a-matchmaker) |
| `haylen.net.Peers` | Peers that the app and its plugins share. | `net.addSharedPeer`, `contributes` | [Shared peers](../network/architecture.md#shared-peers) |
| `haylen.net.Transports` | Ways to carry the messages of a match. | `contributes` | [Transports of plugins](../network/architecture.md#transports-of-plugins) |

### Platform, development and XR

| Registry | What a plugin adds | Lua | Example |
| --- | --- | --- | --- |
| `haylen.debug.ConsoleCommands` | Commands of the developer console. | `debug.addCommand`, `contributes` | [`haylen.debug`](../lua-api/debug.md#debugaddcommandname-fn-options) |
| `haylen.debug.Drawings` | Debug drawings. | `graphics2d.addDebugDrawer`, `graphics3d.addDebugDrawer`, `contributes` | [`haylen.debug`](../lua-api/debug.md#drawings) |
| `haylen.debug.InspectorRoots` | Trees of the inspector. | - | [The inspector](../tools/developer-tools.md#the-inspector) |
| `haylen.debug.Monitors` | Numbers of the statistics. | `debug.addMonitor`, `contributes` | [`haylen.debug`](../lua-api/debug.md#debugaddmonitorname-fn-options) |
| `haylen.debug.Windows` | Windows of the debug tools. | `debug.addWindow`, `contributes` | [`haylen.debug`](../lua-api/debug.md#debugaddwindowdescription-options) |
| `haylen.platform.BridgeHandlers` | Methods that the engine part answers. | `contributes` | [Engine part handlers](../platform/platform-bridge.md#engine-part-handlers) |
| `haylen.platform.Displays` | Displays, such as the one of a car. | - | [Displays](../platform/displays.md) |
| `haylen.platform.NativeViewMakers` | Native views of the desktops. | `contributes` | [Below](#a-native-view-of-the-desktops) |
| `haylen.platform.ReloadHandlers` | How saved files reload. | `hotReload.addHandler` | [Reload handlers](lua.md#reload-handlers) |
| `haylen.platform.ScreenOpeners` | Native screens of the desktops. | `contributes` | [Screens](../platform/platform-bridge.md#screens) |
| `haylen.platform.WindowsMessages` | Hooks of the messages of Windows. | - | [Below](#a-hook-of-the-messages-of-windows) |
| `haylen.xr.Extensions` | Features of every XR session. | `contributes` | [XR in plugins](../xr/plugins.md#extensions) |
| `haylen.xr.Runtimes` | Headsets and other XR systems. | `contributes` | [XR in plugins](../xr/plugins.md#runtimes-of-plugins) |

### Using the engine without a script

A plugin or a [language runtime](languages.md) that calls only C uses the app through services that add nothing, besides those of each subsystem in its guide:

| Service | What code of any language does with it |
| --- | --- |
| `haylen.assets.Assets` | [Loads assets](../content/loading.md#asset-types-of-plugins) of any type and [groups of them](../content/loading.md#groups-from-a-plugin). |
| `haylen.content.Downloads` | [Brings content](../content/content.md#the-downloads-from-a-plugin) and installs its updates. |
| `haylen.core.App` | [Quits, restarts, pauses and slows down](lifecycle.md#the-app-from-a-plugin) the app and launches other apps. |
| `haylen.io.Files` | [Reads the files](architecture.md#reading-files-from-a-plugin) of the app and of its plugins. |
| `haylen.platform.Bridge` | [Calls other plugins](../platform/platform-bridge.md#calls-from-a-plugin), opens their screens and hears their events. |
| `haylen.platform.EmbeddedApps` | [Runs apps inside the app](../platform/embedded-apps.md#from-a-plugin) and shows their textures. |
| `haylen.graphics.Videos` | [Plays videos](../graphics/video.md#from-a-plugin) into textures. |
| `haylen.storage.Files`, `SaveSlots`, `CloudSaves` and `FileCodec` | [Keeps files and saves](storage.md#services-of-the-contract) and changes how they reach the disk. |

A plugin also extends the tooling with [tool extensions](../tools/extensions.md) and a web editor with an [editor module](../tools/build.md#extending-the-editor).

## Nodes of a scene

An engine part works on the nodes of the scenes of an app, in 2D and in 3D, through the services `haylen.nodes.Trees` and `haylen.scenes.Scenes`. This function of C puts a flag into the 3D tree of the scene on top. The plugin requires both services, as [the engine part](#the-engine-part) shows for others.

```c
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/contract/c/HaylenScenes.h"

// Adds the node "Flag" with a component that marks its place.
static HaylenResult plantFlag(HaylenObject scenes, HaylenObject trees, uint64_t* flag, HaylenError* error) {
    static const HaylenString name = {"Flag", 4};
    static const HaylenString marker = {"marker3d", 8};
    const HaylenVariant none = {.kind = HAYLEN_VARIANT_NULL};
    uint64_t tree = 0;
    HaylenResult result = ((const HaylenScenesScenesTable*)scenes.table)->getTree(scenes.self, 0, 3, &tree, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    const HaylenNodesTreesTable* nodes = (const HaylenNodesTreesTable*)trees.table;
    result = nodes->add(trees.self, tree, 0, name, flag, error);
    return result == HAYLEN_RESULT_OK ? nodes->addComponent(trees.self, tree, *flag, marker, none, error) : result;
}
```

The guide of the [nodes](../2d/nodes.md#nodes-from-plugins) shows how a plugin moves nodes, reads their properties, moves many of them in one call and builds [prefabs](../2d/nodes.md#prefabs-from-plugins).

A plugin also teaches the engine to build nodes from a file format of its own. It adds the asset type of its files, with the registry `haylen.assets.Types`, and a kind of prefab for that type through `haylen.nodes.PrefabKinds`. This function of C builds the nodes of a file that holds a row of posts.

```c
#include "haylen/contract/c/HaylenNodes.h"

// The value of the asset type of the plugin.
typedef struct FenceRow {
    uint32_t posts;
} FenceRow;

// Builds the root "Fence" with a node for each post. The member "trees" of the plugin holds the resolved service of the trees.
static HaylenResult buildFence(void* self, const HaylenNodesPrefabKindSource* source, const HaylenNodesPrefabKindTarget* target, uint64_t* root, HaylenError* error) {
    static const HaylenString fence = {"Fence", 5};
    static const HaylenString post = {"Post", 4};
    const HaylenObject trees = ((const FencePlugin*)self)->trees;
    const HaylenNodesTreesTable* nodes = (const HaylenNodesTreesTable*)trees.table;
    const FenceRow* row = (const FenceRow*)source->asset.pointer;
    HaylenResult result = nodes->add(trees.self, target->tree, target->parent, fence, root, error);
    for (uint32_t index = 0; index < row->posts && result == HAYLEN_RESULT_OK; ++index) {
        uint64_t added = 0;
        result = nodes->add(trees.self, target->tree, *root, post, &added, error);
    }

    return result;
}
```

The function goes into the member `build` of a `HaylenNodesPrefabKindTable`, next to `check` and `getDimension`, and the plugin hands the table to `add` of `haylen.nodes.PrefabKinds` with the name of its asset type. From then on, `{"prefab": "yard/north.fence"}` in a saved scene builds the fence, and a script loads it like any other prefab.

## Actions of a plugin

An engine part reads the actions of an app, hears them and makes action maps of its own through the service `haylen.input.ActionMaps`. The handle `0` names the default map of the app in every function. This function of C listens for the photo button of the app, whatever key or button the player bound it to.

```c
#include <string.h>

#include "haylen/contract/c/HaylenInput.h"

// Hears every action of the map that goes down, and takes a photo for one of them.
static HaylenResult hearPress(void* user, const HaylenStruct* arguments, HaylenError* error) {
    static const char photo[] = "photo";
    const HaylenInputActionMapsEdge* edge = (const HaylenInputActionMapsEdge*)arguments;
    if (edge->action.size == sizeof photo - 1 && memcmp(edge->action.data, photo, edge->action.size) == 0) {
        return takePhoto((CameraPlugin*)user, error);
    }

    return HAYLEN_RESULT_OK;
}

// Listens to the default map until the owner of the plugin ends.
static HaylenResult listenToPresses(CameraPlugin* plugin, HaylenError* error) {
    const HaylenInputActionMapsTable* maps = (const HaylenInputActionMapsTable*)plugin->actions.table;
    const HaylenCallback heard = {hearPress, plugin, NULL};
    return maps->listen(plugin->actions.self, 0, HAYLEN_INPUT_ACTION_EVENT_PRESSED, heard, plugin->owner, error);
}
```

The guide of the [input](../input/input.md#action-maps-from-plugins) shows how a plugin makes a map with its bindings and shares maps with scripts.

## Examples of the other registries

The examples below add an entry to each registry that no other guide shows.

- An example of Lua is the file `source/plugin.lua` of a plugin whose `parts.lua.contributes` names the registry.
- An example of C++ derives a provider class of the C++ layer. An engine part and a plugin of a C++ app hold it alike, besides the store of downloaded content, which says that it needs a C++ app. The plugin keeps the object while the entry lives and adds it in its `start`, as the lines after each class show. There `owner` is the owner of the plugin, and the client of the registry comes from `engine.getClient<Client>()` in a C++ app and from the resolved object of a requirement in an engine part.

### A shape of response curves

A consideration of a [utility selector](ai.md) names the shape, and the shape turns its input into a utility. The numbers of the curve come from the app.

```cpp
#include <cmath>

#include "haylen/ai/CurveShapeProvider.hpp"
#include "haylen/ai/CurveShapesClient.hpp"

// A curve that climbs in steps, as many as the exponent of the curve says.
class StairsCurve final : public haylen::ai::CurveShapeProvider {
  public:
    float evaluate(float input, const haylen::ai::CurveShapeClient::Curve& curve) override {
        return std::floor(input * curve.exponent) / curve.exponent;
    }
};
```

```cpp
const HaylenHandle added = curves.add("tactics.stairs", stairs.getClient(), owner);
```

```lua
local health = {input = function(bot) return bot.health end, max = 100, curve = {shape = 'tactics.stairs', exponent = 4}}
```

### A service of a C++ plugin

A C++ app or library that links the engine replaces a whole service with a plugin of its own. It writes the service with the tools that the services of the engine use, which the [contract guide](../tools/contract.md#a-service-of-c) lists. This plugin takes the monitors that other plugins add to the statistics and writes their values to the log once a second, such as for a machine without a screen:

```cpp
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/debug/MonitorClient.hpp"
#include "haylen/debug/MonitorsClient.hpp"
#include "haylen/debug/MonitorsProvider.hpp"

class MonitorLogPlugin final : public haylen::core::Plugin, public haylen::debug::MonitorsProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("monitor-log");
        definition.setName("Monitor log");
        definition.provide(haylen::debug::MonitorsClient::kName, getObject());
        definition.hook<&MonitorLogPlugin::update>(haylen::core::Stages::kUpdate);
    }

    void start(haylen::core::Engine& engine) override {
        owners.emplace(engine.getKernel());
    }

    // Every monitor that stays leaves with the plugin.
    void stop(haylen::core::Engine&) override {
        monitors.clear();
    }

    void update(haylen::core::Engine&, const StageContext& context) {
        elapsed += context.delta;
        if (elapsed < 1.0F) {
            return;
        }

        elapsed = 0.0F;
        monitors.forEach([](HaylenHandle, const Entry& entry) { haylen::core::Log::info("{}: {}", entry.name, entry.monitor.sample()); });
    }

    // An owner that ended throws here, before anything changed, and the end of a living one takes the monitor out.
    HaylenHandle add(std::string_view name, haylen::debug::MonitorClient monitor, HaylenOwner owner) override {
        const haylen::core::Lifetime lifetime = owners->toLifetime(owner);
        return monitors.add({.name = std::string(name), .monitor = monitor}, lifetime);
    }

    void remove(HaylenHandle monitor) override {
        monitors.remove(monitor, std::format("The monitor {} of the log", monitor));
    }

  private:
    struct Entry {
        std::string name;
        haylen::debug::MonitorClient monitor;
    };

    std::optional<haylen::core::Owners> owners;
    haylen::core::OwnedEntries<Entry> monitors{[](const Entry&) {}};
    float elapsed = 0.0F;
};
```

The app adds the plugin and chooses it for the service in its `configurePlugins`, as [replacing a built-in](plugins.md#replacing-a-built-in) shows:

```cpp
void configurePlugins(haylen::core::PluginSet& plugins) override {
    plugins.add(std::make_unique<MonitorLogPlugin>());
    plugins.choose(haylen::debug::MonitorsClient::kName, "monitor-log");
}
```

### A backend of save slots

The app pushes its slots to the backend and pulls them from it by the name of the backend, as [`storage.pushSlotAsync`](../lua-api/storage.md#save-backends) shows. Each call answers its callback once, at any later time on the frame thread. The class `CloudAccount` stands for the client of the service. It names each content of a slot with a version and stores an upload only while it still holds the version that the upload expects, so two devices that push at once never write over each other. A service without such versions leaves `version` empty and ignores `expected`, and the [guide of the storage](storage.md#choosing-a-backend) says what the player may lose then.

<!-- example
struct CloudAccount {
    void upload(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, std::function<void(bool otherVersion, std::string_view failure)> done);
    void download(std::string_view slot, std::function<void(bool found, std::span<const std::byte> bytes, std::string_view version, std::string_view failure)> done);
    void remove(std::string_view slot, std::function<void(std::string_view failure)> done);
    void list(std::function<void(const std::vector<std::string>& slots, std::string_view failure)> done);
};
-->
```cpp
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/storage/SaveBackendProvider.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"

// The save slots in the cloud of a service, whose client answers on the frame thread with an empty failure once a call worked.
class CloudSaves final : public haylen::storage::SaveBackendProvider {
  public:
    using Client = haylen::storage::SaveBackendClient;

    explicit CloudSaves(CloudAccount& value) noexcept : account(value) {}

    void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done) override {
        // clang-format off
        account.upload(slot, bytes, expected, [answer = hold(done)](bool otherVersion, std::string_view failure) {
            answer->invoke(Client::Done::toC({.code = otherVersion ? "conflict" : "", .message = failure}).header);
        });
        // clang-format on
    }

    void downloadSlot(std::string_view slot, HaylenCallback done) override {
        // clang-format off
        account.download(slot, [answer = hold(done)](bool found, std::span<const std::byte> bytes, std::string_view version, std::string_view failure) {
            answer->invoke(Client::Downloaded::toC({.found = found, .bytes = bytes, .version = version, .message = failure}).header);
        });
        // clang-format on
    }

    void removeSlot(std::string_view slot, HaylenCallback done) override {
        account.remove(slot, [answer = hold(done)](std::string_view failure) { answer->invoke(Client::Done::toC({.message = failure}).header); });
    }

    void listSlots(HaylenCallback done) override {
        // clang-format off
        account.list([answer = hold(done)](const std::vector<std::string>& slots, std::string_view failure) {
            std::vector<haylen::core::Variant> names;
            for (const std::string& slot : slots) {
                names.push_back(haylen::core::Variant::fromString(slot));
            }

            const Client::Listed listed{.slots = haylen::core::Variant::fromList(std::move(names)), .message = failure};
            answer->invoke(Client::Listed::toC(listed).header);
        });
        // clang-format on
    }

  private:
    static std::shared_ptr<const haylen::core::ContractCallback> hold(HaylenCallback done) {
        return std::make_shared<const haylen::core::ContractCallback>(done);
    }

    CloudAccount& account;
};
```

```cpp
const HaylenHandle added = backends.add("cloud.saves", saves.getClient(), owner);
```

### A backend of 2D physics

A solver for the dust, the sparks and the shells of an explosion, which fall by the thousands and touch nothing. It writes the functions that every backend has and names no capability, so an app that asks for a joint or a ray on it gets the error `unsupported` with the name of the backend. The [guide of 2D physics](../2d/physics.md#capabilities-of-a-backend) lists the capabilities and the functions that each one adds.

```cpp
#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include "haylen/2d/physics/Shapes2DClient.hpp"
#include "haylen/2d/physics/Simulation2DProvider.hpp"
#include "haylen/core/ContractError.hpp"

// The circles of one world, whose handle holds the place of a body and how often the place was taken.
class DustSimulation final : public haylen::physics2d::Simulation2DProvider {
  public:
    using Client = haylen::physics2d::Simulation2DClient;
    using Vec2 = haylen::math::Vec2;

    DustSimulation(const Client::Settings& options, haylen::physics2d::Shapes2DClient lent) : Simulation2DProvider(this), settings(options), shapes(lent) {}

    void step(float deltaSeconds) noexcept override {
        for (Grain& grain : grains) {
            if (!isMoving(grain)) {
                continue;
            }

            if (grain.type == Client::BodyType::Dynamic) {
                grain.velocity += (settings.gravity * grain.value(Value::GravityScale) + grain.force / grain.mass) * deltaSeconds;
                grain.velocity *= 1.0F / (1.0F + grain.value(Value::LinearDamping) * deltaSeconds);
                grain.value(Value::AngularVelocity) *= 1.0F / (1.0F + grain.value(Value::AngularDamping) * deltaSeconds);
            }

            grain.force = {};
            grain.place.position += grain.velocity * deltaSeconds;
            grain.place.rotation += grain.value(Value::AngularVelocity) * deltaSeconds;
        }
    }

    void readEvents(Client::Event, HaylenSink) noexcept override {}

    void readMoves(HaylenSink moves) noexcept override {
        for (const Grain& grain : grains) {
            if (isMoving(grain)) {
                const auto move = Client::Move::toC({.body = grain.handle, .transform = grain.place});
                moves.write(moves.user, &move);
            }
        }
    }

    void configure(const Client::Settings& options) override {
        settings = options;
    }

    Client::Settings getSettings() noexcept override {
        return settings;
    }

    Client::Stats getStats() noexcept override {
        Client::Stats stats;
        for (const Grain& grain : grains) {
            stats.bodies += grain.alive ? 1 : 0;
            stats.activeBodies += isMoving(grain) ? 1 : 0;
        }

        stats.shapes = stats.bodies;
        return stats;
    }

    HaylenHandle addBody(const Client::BodyOptions& options) override {
        Grain grain;
        takeShape(grain, options.shape, options.material.density, options.filter.category);
        grain.type = options.type;
        grain.place = {.position = options.position, .rotation = options.rotation};
        grain.velocity = options.linearVelocity;
        grain.values = {options.angularVelocity, options.linearDamping, options.angularDamping, options.gravityScale, options.continuousThreshold, options.sleepVelocity};
        grain.alive = true;

        std::size_t slot = 0;
        while (slot < grains.size() && grains[slot].alive) {
            ++slot;
        }

        if (slot == grains.size()) {
            grains.emplace_back();
        }

        const std::uint64_t taken = (grains[slot].handle >> 32U) + 1;
        grain.handle = taken << 32U | slot;
        grains[slot] = grain;
        return grain.handle;
    }

    void removeBody(HaylenHandle body) noexcept override {
        at(body).alive = false;
    }

    bool isBodyValid(HaylenHandle body) noexcept override {
        return getBodySlot(body) < grains.size() && at(body).alive && at(body).handle == body;
    }

    std::uint64_t getBodySlot(HaylenHandle body) noexcept override {
        return body & 0xFFFFFFFFU;
    }

    Client::BodyType getBodyType(HaylenHandle body) noexcept override {
        return at(body).type;
    }

    void setBodyType(HaylenHandle body, Client::BodyType value) noexcept override {
        at(body).type = value;
    }

    Client::BodyTransform getBodyTransform(HaylenHandle body) noexcept override {
        return at(body).place;
    }

    void setBodyTransform(HaylenHandle body, const Client::BodyTransform& value) override {
        at(body).place = value;
    }

    void moveBody(HaylenHandle body, const Client::BodyTransform& target, float seconds) override {
        Grain& grain = at(body);
        grain.velocity = (target.position - grain.place.position) / seconds;
        grain.value(Value::AngularVelocity) = (target.rotation - grain.place.rotation) / seconds;
    }

    Vec2 getBodyVector(HaylenHandle body, Client::BodyVector which) noexcept override {
        return which == Client::BodyVector::LinearVelocity ? at(body).velocity : at(body).place.position;
    }

    void setBodyLinearVelocity(HaylenHandle body, Vec2 value) noexcept override {
        at(body).velocity = value;
    }

    float getBodyValue(HaylenHandle body, Client::BodyValue which) noexcept override {
        return at(body).value(which);
    }

    void setBodyValue(HaylenHandle body, Client::BodyValue which, float value) noexcept override {
        at(body).value(which) = value;
    }

    bool hasBodyFlag(HaylenHandle body, Client::BodyFlag which) noexcept override {
        return at(body).flag(which);
    }

    void enableBodyFlag(HaylenHandle body, Client::BodyFlag which) noexcept override {
        at(body).flag(which) = true;
    }

    void disableBodyFlag(HaylenHandle body, Client::BodyFlag which) noexcept override {
        at(body).flag(which) = false;
    }

    Client::MassData getMassData(HaylenHandle body) noexcept override {
        const Grain& grain = at(body);
        return {.mass = grain.mass, .inertia = grain.mass * grain.radius * grain.radius * 0.5F};
    }

    void pushBody(HaylenHandle body, const Client::Push& push) override {
        Grain& grain = at(body);
        if (push.kind == Client::PushKind::Force) {
            grain.force += push.value;
        } else {
            grain.velocity += push.value / grain.mass;
        }
    }

    void turnBody(HaylenHandle, const Client::Turn&) override {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend \"dust\" turns no body by a torque.");
    }

    void setBodyShape(HaylenHandle body, const Client::BodyShape& shape) override {
        takeShape(at(body), shape.shape, shape.material.density, shape.filter.category);
    }

    haylen::math::Rect2D getBodyBounds(HaylenHandle body) noexcept override {
        const Grain& grain = at(body);
        return {grain.place.position.x - grain.radius, grain.place.position.y - grain.radius, grain.radius * 2.0F, grain.radius * 2.0F};
    }

    std::uint32_t getBodyCategory(HaylenHandle body) noexcept override {
        return at(body).category;
    }

    void release() noexcept override {
        delete this;
    }

  private:
    using Value = Client::BodyValue;

    // A body with its values and its flags in the order of their enums.
    struct Grain {
        HaylenHandle handle = 0;
        Client::BodyType type{};
        Client::BodyTransform place;
        Vec2 velocity{};
        Vec2 force{};
        float radius = 0.0F;
        float mass = 1.0F;
        std::uint32_t category = 0;
        std::array<float, 6> values{};
        std::array<bool, 4> flags{false, true, false, true};
        bool alive = false;

        float& value(Value which) noexcept {
            return values[static_cast<std::size_t>(which)];
        }

        bool& flag(Client::BodyFlag which) noexcept {
            return flags[static_cast<std::size_t>(which)];
        }
    };

    Grain& at(HaylenHandle body) noexcept {
        return grains[body & 0xFFFFFFFFU];
    }

    static bool isMoving(const Grain& grain) noexcept {
        const bool enabled = grain.flags[static_cast<std::size_t>(Client::BodyFlag::Enabled)];
        return grain.alive && enabled && grain.type != Client::BodyType::Static;
    }

    // The world checked every value, and only a circle is dust.
    void takeShape(Grain& grain, HaylenHandle handle, float density, std::uint32_t category) const {
        const auto shape = shapes.getShape(handle);
        if (shape.kind != haylen::physics2d::Shapes2DClient::ShapeKind::Circle) {
            throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The backend \"dust\" simulates only circles. Give the body the shape of a circle.");
        }

        const float meters = shape.radius / settings.pixelsPerMeter;
        grain.radius = shape.radius;
        grain.mass = density > 0.0F ? density * std::numbers::pi_v<float> * meters * meters : 1.0F;
        grain.category = category;
    }

    Client::Settings settings;
    haylen::physics2d::Shapes2DClient shapes;
    std::vector<Grain> grains;
};
```

<!-- example
#include "haylen/2d/physics/Simulation2DProvider.hpp"
struct DustSimulation {
    DustSimulation(const haylen::physics2d::Simulation2DClient::Settings& options, haylen::physics2d::Shapes2DClient shapes);
    haylen::physics2d::Simulation2DClient getClient();
};
-->
```cpp
#include "haylen/2d/physics/Backend2DProvider.hpp"
#include "haylen/2d/physics/Shapes2DClient.hpp"

class DustBackend final : public haylen::physics2d::Backend2DProvider {
  public:
    explicit DustBackend(haylen::physics2d::Shapes2DClient lent) noexcept : shapes(lent) {}

    std::string_view getName() noexcept override {
        return "dust";
    }

    haylen::physics2d::Simulation2DClient createSimulation(const haylen::physics2d::Simulation2DClient::Settings& options) override {
        return (new DustSimulation(options, shapes))->getClient();
    }

  private:
    haylen::physics2d::Shapes2DClient shapes;
};
```

```cpp
const HaylenHandle added = backends.add(dust.getClient(), owner);
```

A backend that also casts rays names the capability and writes its functions. The engine refuses a world whose simulation lacks one of them, and a function of a capability that the backend does not name, with a sentence that says which.

```cpp
haylen::physics2d::PhysicsCapabilities2D getCapabilities() noexcept override {
    haylen::physics2d::PhysicsCapabilities2D named;
    named.rayQueries = true;
    return named;
}
```

### A backend of 3D physics

The same dust in 3D, where a backend also makes the shapes of its bodies. Every holder of a shape releases it once, so the shape counts its holders. The [guide of 3D physics](../3d/physics.md#capabilities-of-a-backend) lists the capabilities and the functions that each one adds.

```cpp
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <vector>

#include <varn/varn.h>

#include "haylen/3d/physics/Backend3DProvider.hpp"
#include "haylen/3d/physics/Shape3DProvider.hpp"
#include "haylen/3d/physics/Simulation3DProvider.hpp"
#include "haylen/core/ContractError.hpp"

// A sphere, which draws no triangles of its own.
class DustShape final : public haylen::physics3d::Shape3DProvider {
  public:
    DustShape(float size, float density) noexcept : radius(size), volume(4.0F / 3.0F * std::numbers::pi_v<float> * size * size * size), mass(volume * density) {}

    static DustShape& of(haylen::physics3d::Shape3DClient shape) noexcept {
        return *static_cast<DustShape*>(findProvider(shape.getObject()));
    }

    haylen::physics3d::Shape3DClient hold() noexcept {
        ++holders;
        return getClient();
    }

    haylen::physics3d::Shape3DClient::Facts getFacts() noexcept override {
        const haylen::math::Vec3 reach{radius, radius, radius};
        return {.bounds = {-reach, reach}, .volume = volume, .mass = mass, .solid = true};
    }

    void readTriangles(HaylenSink) noexcept override {}

    void release() noexcept override {
        if (--holders == 0) {
            delete this;
        }
    }

    const float radius;
    const float volume;
    const float mass;

  private:
    std::atomic<int> holders{1};
};

// The spheres of one world, whose handle holds the place of a body and how often the place was taken.
class DustSimulation final : public haylen::physics3d::Simulation3DProvider {
  public:
    using Client = haylen::physics3d::Simulation3DClient;
    using Shape = haylen::physics3d::Shape3DClient;
    using Transform = haylen::physics3d::BodyTransform3D;
    using Vec3 = haylen::math::Vec3;

    explicit DustSimulation(const Client::Settings& options) : Simulation3DProvider(this), settings(options) {}

    Client::StepReport step(float deltaSeconds) noexcept override {
        for (Grain& grain : grains) {
            if (!isMoving(grain)) {
                continue;
            }

            Vec3& velocity = grain.vector(Vector::LinearVelocity);
            if (grain.type == Client::BodyType::Dynamic) {
                velocity += (settings.gravity * grain.value(Value::GravityScale) + grain.force / grain.value(Value::Mass)) * deltaSeconds;
                velocity *= 1.0F / (1.0F + grain.value(Value::LinearDamping) * deltaSeconds);
            }

            grain.force = {};
            grain.place.position += velocity * deltaSeconds;
        }

        return {};
    }

    void readEvents(HaylenSink) noexcept override {}

    void configure(const Client::Settings& options) override {
        settings = options;
    }

    Client::Stats getStats() noexcept override {
        Client::Stats stats;
        for (const Grain& grain : grains) {
            stats.bodies += grain.handle != 0 ? 1 : 0;
            stats.activeBodies += isMoving(grain) ? 1 : 0;
        }

        return stats;
    }

    HaylenHandle addBody(const Client::BodyOptions& options) override {
        std::size_t slot = 0;
        while (slot < grains.size() && grains[slot].handle != 0) {
            ++slot;
        }

        if (slot == static_cast<std::size_t>(settings.maxBodies)) {
            return 0;
        }

        if (slot == grains.size()) {
            grains.emplace_back();
        }

        Grain grain;
        grain.taken = grains[slot].taken + 1;
        grain.handle = std::uint64_t{grain.taken} << 32U | slot;
        grain.type = options.type;
        grain.shape = options.shape;
        grain.place = {.position = options.position, .rotation = options.rotation};
        grain.events = options.events;
        grain.filter = options.filter;
        grain.vectors = {options.linearVelocity, options.angularVelocity, options.centerOfMass, options.inertia};
        grain.values = {options.hasMass ? options.mass : DustShape::of(options.shape).mass, options.linearDamping, options.angularDamping, options.gravityScale, options.maxLinearSpeed, options.maxAngularSpeed, options.friction, options.restitution};
        grain.flags = {options.sleepEnabled, true, options.sensor, options.collideWithStatic, options.enhancedInternalEdgeRemoval, options.enabled};
        grains[slot] = grain;
        return grain.handle;
    }

    void removeBody(HaylenHandle body) noexcept override {
        at(body).handle = 0;
    }

    bool isBodyValid(HaylenHandle body) noexcept override {
        return body != 0 && getBodySlot(body) < grains.size() && at(body).handle == body;
    }

    Client::BodyOwner getBodyOwner(HaylenHandle body) noexcept override {
        return at(body).owner;
    }

    void setBodyOwner(HaylenHandle body, Client::BodyOwner value) noexcept override {
        at(body).owner = value;
    }

    std::uint64_t getBodySlot(HaylenHandle body) noexcept override {
        return body & 0xFFFFFFFFU;
    }

    Client::BodyType getBodyType(HaylenHandle body) noexcept override {
        return at(body).type;
    }

    void setBodyType(HaylenHandle body, Client::BodyType value) noexcept override {
        at(body).type = value;
    }

    Transform getBodyTransform(HaylenHandle body) noexcept override {
        return at(body).place;
    }

    void setBodyTransform(HaylenHandle body, const Transform& value) override {
        at(body).place = value;
    }

    void moveBody(HaylenHandle body, const Transform& target, float seconds) override {
        Grain& grain = at(body);
        grain.vector(Vector::LinearVelocity) = (target.position - grain.place.position) / seconds;
        grain.place.rotation = target.rotation;
    }

    // Each body takes seven numbers of the view, its position and its rotation.
    void readBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept override {
        auto* numbers = static_cast<float*>(varn_dataview_data(values));
        for (const HaylenHandle body : bodies) {
            const Transform& place = at(body).place;
            const std::array<float, 7> row{place.position.x, place.position.y, place.position.z, place.rotation.x, place.rotation.y, place.rotation.z, place.rotation.w};
            numbers = std::ranges::copy(row, numbers).out;
        }
    }

    void writeBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept override {
        const auto* numbers = static_cast<const float*>(varn_dataview_data(values));
        for (const HaylenHandle body : bodies) {
            at(body).place = {.position = {numbers[0], numbers[1], numbers[2]}, .rotation = {numbers[3], numbers[4], numbers[5], numbers[6]}};
            numbers += 7;
        }
    }

    Vec3 getBodyVector(HaylenHandle body, Client::BodyVector which) noexcept override {
        return which == Vector::WorldCenter ? at(body).place.position : at(body).vector(which);
    }

    void setBodyVector(HaylenHandle body, Client::BodyVector which, Vec3 value) noexcept override {
        at(body).vector(which) = value;
    }

    float getBodyValue(HaylenHandle body, Client::BodyValue which) noexcept override {
        return at(body).value(which);
    }

    void setBodyValue(HaylenHandle body, Client::BodyValue which, float value) noexcept override {
        at(body).value(which) = value;
    }

    bool hasBodyFlag(HaylenHandle body, Client::BodyFlag which) noexcept override {
        return at(body).flag(which);
    }

    void enableBodyFlag(HaylenHandle body, Client::BodyFlag which) noexcept override {
        at(body).flag(which) = true;
    }

    void disableBodyFlag(HaylenHandle body, Client::BodyFlag which) noexcept override {
        at(body).flag(which) = false;
    }

    void resetMass(HaylenHandle body) noexcept override {
        at(body).value(Value::Mass) = DustShape::of(at(body).shape).mass;
    }

    void pushBody(HaylenHandle body, const Client::Push& push) override {
        Grain& grain = at(body);
        if (push.kind == Client::PushKind::Force) {
            grain.force += push.value;
        } else if (push.kind == Client::PushKind::Impulse) {
            grain.vector(Vector::LinearVelocity) += push.value / grain.value(Value::Mass);
        } else {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend \"dust\" turns no body by a torque.");
        }
    }

    haylen::math::Box3D getBodyBounds(HaylenHandle body) noexcept override {
        const float radius = DustShape::of(at(body).shape).radius;
        const Vec3 reach{radius, radius, radius};
        return {at(body).place.position - reach, at(body).place.position + reach};
    }

    Client::Events getBodyEvents(HaylenHandle body) noexcept override {
        return at(body).events;
    }

    void setBodyEvents(HaylenHandle body, const Client::Events& value) override {
        at(body).events = value;
    }

    Client::Filter getBodyFilter(HaylenHandle body) noexcept override {
        return at(body).filter;
    }

    void setBodyFilter(HaylenHandle body, const Client::Filter& value) override {
        at(body).filter = value;
    }

    Shape getBodyShape(HaylenHandle body) override {
        return DustShape::of(at(body).shape).hold();
    }

    void setBodyShape(HaylenHandle body, Shape shape, const Client::ShapeChange&) override {
        at(body).shape = shape;
        resetMass(body);
    }

    void collectActiveBodies(HaylenSink bodies) noexcept override {
        write(bodies, true);
    }

    void collectBodies(HaylenSink bodies) noexcept override {
        write(bodies, false);
    }

    haylen::math::Box3D getBounds() noexcept override {
        constexpr float kFar = std::numeric_limits<float>::max();
        haylen::math::Box3D bounds{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}};
        for (const Grain& grain : grains) {
            if (grain.handle != 0) {
                bounds = bounds.merged(getBodyBounds(grain.handle));
            }
        }

        return bounds;
    }

    void release() noexcept override {
        delete this;
    }

  private:
    using Vector = Client::BodyVector;
    using Value = Client::BodyValue;

    // A body with its vectors, values and flags in the order of their enums, whose handle is 0 while its place is free.
    struct Grain {
        HaylenHandle handle = 0;
        std::uint32_t taken = 0;
        Client::BodyType type{};
        Client::BodyOwner owner{};
        Shape shape;
        Transform place;
        Client::Events events;
        Client::Filter filter;
        Vec3 force{};
        std::array<Vec3, 4> vectors{};
        std::array<float, 8> values{};
        std::array<bool, 6> flags{};

        Vec3& vector(Vector which) noexcept {
            return vectors[static_cast<std::size_t>(which)];
        }

        float& value(Value which) noexcept {
            return values[static_cast<std::size_t>(which)];
        }

        bool& flag(Client::BodyFlag which) noexcept {
            return flags[static_cast<std::size_t>(which)];
        }
    };

    Grain& at(HaylenHandle body) noexcept {
        return grains[body & 0xFFFFFFFFU];
    }

    static bool isMoving(const Grain& grain) noexcept {
        const bool enabled = grain.flags[static_cast<std::size_t>(Client::BodyFlag::Enabled)];
        return grain.handle != 0 && enabled && grain.type != Client::BodyType::Static;
    }

    void write(HaylenSink bodies, bool onlyMoving) const {
        for (const Grain& grain : grains) {
            if (grain.handle != 0 && (!onlyMoving || isMoving(grain))) {
                const auto entry = Client::BodyEntry::toC({.body = grain.handle});
                bodies.write(bodies.user, &entry);
            }
        }
    }

    Client::Settings settings;
    std::vector<Grain> grains;
};

class DustBackend final : public haylen::physics3d::Backend3DProvider {
  public:
    using Settings = haylen::physics3d::Backend3DClient::ShapeSettings;

    DustBackend() : Backend3DProvider(this) {}

    std::string_view getName() noexcept override {
        return "dust";
    }

    haylen::physics3d::Simulation3DClient createSimulation(const haylen::physics3d::Simulation3DClient::Settings& options) override {
        return (new DustSimulation(options))->getClient();
    }

    haylen::physics3d::Shape3DClient createShape(const Settings& options) override {
        if (options.kind != haylen::physics3d::Backend3DClient::ShapeKind::Sphere) {
            throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The backend \"dust\" simulates only spheres. Make the shape with \"physics3d.newSphere\".");
        }

        return (new DustShape(options.radius, options.density))->getClient();
    }
};
```

```cpp
const HaylenHandle added = backends.add(dust.getClient(), owner);
```

### A backend of 2D navigation

A path finder for open fields without walls, whose paths are straight lines. A mesh answers its facts, the nearest point and the paths, and the backend names no capability, so an app that asks for an obstacle or a crowd on it gets the error `unsupported`. The [guide of 2D navigation](../2d/navigation.md#capabilities-of-a-backend) lists the capabilities and the functions that each one adds.

```cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/Backend2DProvider.hpp"
#include "haylen/2d/navigation/NavMesh2DProvider.hpp"

class FieldMesh final : public haylen::navigation2d::NavMesh2DProvider {
  public:
    using Client = haylen::navigation2d::NavMesh2DClient;

    FieldMesh(const haylen::navigation2d::NavGeometry2D& geometry, const haylen::navigation2d::BakeSettings2D& baked) : NavMesh2DProvider(this), settings(baked) {
        haylen::math::Vec2 low(geometry.points[0], geometry.points[1]);
        haylen::math::Vec2 high = low;
        for (std::size_t index = 0; index + 1 < geometry.points.size(); index += 2) {
            low = {std::min(low.x, geometry.points[index]), std::min(low.y, geometry.points[index + 1])};
            high = {std::max(high.x, geometry.points[index]), std::max(high.y, geometry.points[index + 1])};
        }

        bounds = {low.x, low.y, high.x - low.x, high.y - low.y};
        for (const HaylenString& area : geometry.areas) {
            areas.emplace_back(area.data, area.size);
        }
    }

    Client::Facts getFacts() noexcept override {
        return {.settings = settings, .bounds = bounds, .tiles = 1};
    }

    void readAreas(HaylenSink sink) noexcept override {
        for (const std::string& name : areas) {
            const auto area = Client::Area::toC({.name = name});
            sink.write(sink.user, &area);
        }
    }

    Client::Counts getCounts() noexcept override {
        return {.polygons = 1};
    }

    Client::Location findNearest(haylen::math::Vec2 point, const Client::Query& query) override {
        const haylen::math::Vec2 nearest(std::clamp(point.x, bounds.x, bounds.x + bounds.width), std::clamp(point.y, bounds.y, bounds.y + bounds.height));
        if (std::abs(point.x - nearest.x) <= query.searchExtents.x && std::abs(point.y - nearest.y) <= query.searchExtents.y) {
            return {.found = true, .position = nearest, .polygon = 1, .area = 1};
        }

        return {};
    }

    Client::PathFacts findPath(haylen::math::Vec2 start, haylen::math::Vec2 goal, const Client::Query& query, HaylenSink points) override {
        const Client::Location from = findNearest(start, query);
        const Client::Location to = findNearest(goal, query);
        if (!from.found || !to.found) {
            return {.status = Client::PathStatus::Outside};
        }

        for (const haylen::math::Vec2 position : {from.position, to.position}) {
            const auto point = Client::PathPoint::toC({.position = position});
            points.write(points.user, &point);
        }

        return {.status = Client::PathStatus::Complete, .length = (to.position - from.position).getLength()};
    }

    void release() noexcept override {
        delete this;
    }

  private:
    haylen::navigation2d::BakeSettings2D settings;
    haylen::math::Rect2D bounds;
    std::vector<std::string> areas;
};

class FieldBackend final : public haylen::navigation2d::Backend2DProvider {
  public:
    FieldBackend() : Backend2DProvider(this) {}

    std::string_view getName() noexcept override {
        return "field";
    }

    haylen::navigation2d::NavMesh2DClient bake(const haylen::navigation2d::NavGeometry2D& geometry, const haylen::navigation2d::BakeSettings2D& settings) override {
        return (new FieldMesh(geometry, settings))->getClient();
    }
};
```

```cpp
const HaylenHandle added = backends.add(field.getClient(), owner);
```

### A backend of 3D navigation

The same open fields in 3D, for flat ground. The [guide of 3D navigation](../3d/navigation.md#capabilities-of-a-backend) lists the capabilities and the functions that each one adds.

```cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/Backend3DProvider.hpp"
#include "haylen/3d/navigation/NavMesh3DProvider.hpp"

class FieldMesh final : public haylen::navigation3d::NavMesh3DProvider {
  public:
    using Client = haylen::navigation3d::NavMesh3DClient;

    FieldMesh(const haylen::navigation3d::NavGeometry3D& geometry, const haylen::navigation3d::BakeSettings3D& baked) : NavMesh3DProvider(this), settings(baked) {
        bounds.min = {geometry.vertices[0], geometry.vertices[1], geometry.vertices[2]};
        bounds.max = bounds.min;
        for (std::size_t index = 0; index + 2 < geometry.vertices.size(); index += 3) {
            const haylen::math::Vec3 corner(geometry.vertices[index], geometry.vertices[index + 1], geometry.vertices[index + 2]);
            bounds.min = {std::min(bounds.min.x, corner.x), std::min(bounds.min.y, corner.y), std::min(bounds.min.z, corner.z)};
            bounds.max = {std::max(bounds.max.x, corner.x), std::max(bounds.max.y, corner.y), std::max(bounds.max.z, corner.z)};
        }
        for (const HaylenString& area : geometry.areas) {
            areas.emplace_back(area.data, area.size);
        }
    }

    Client::Facts getFacts() noexcept override {
        return {.settings = settings, .bounds = bounds, .tiles = 1};
    }

    void readAreas(HaylenSink sink) noexcept override {
        for (const std::string& name : areas) {
            const auto area = Client::Area::toC({.name = name});
            sink.write(sink.user, &area);
        }
    }

    Client::Counts getCounts() noexcept override {
        return {.polygons = 1};
    }

    Client::Location findNearest(haylen::math::Vec3 point, const Client::Query& query) override {
        const haylen::math::Vec3 nearest(std::clamp(point.x, bounds.min.x, bounds.max.x), bounds.max.y, std::clamp(point.z, bounds.min.z, bounds.max.z));
        if (std::abs(point.x - nearest.x) <= query.searchExtents.x && std::abs(point.y - nearest.y) <= query.searchExtents.y && std::abs(point.z - nearest.z) <= query.searchExtents.z) {
            return {.found = true, .position = nearest, .polygon = 1, .area = 1};
        }

        return {};
    }

    Client::PathFacts findPath(haylen::math::Vec3 start, haylen::math::Vec3 goal, const Client::Query& query, HaylenSink points) override {
        const Client::Location from = findNearest(start, query);
        const Client::Location to = findNearest(goal, query);
        if (!from.found || !to.found) {
            return {.status = Client::PathStatus::Outside};
        }

        for (const haylen::math::Vec3 position : {from.position, to.position}) {
            const auto point = Client::PathPoint::toC({.position = position});
            points.write(points.user, &point);
        }

        return {.status = Client::PathStatus::Complete, .length = (to.position - from.position).getLength()};
    }

    void release() noexcept override {
        delete this;
    }

  private:
    haylen::navigation3d::BakeSettings3D settings;
    haylen::math::Box3D bounds;
    std::vector<std::string> areas;
};

class FieldBackend final : public haylen::navigation3d::Backend3DProvider {
  public:
    FieldBackend() : Backend3DProvider(this) {}

    std::string_view getName() noexcept override {
        return "field";
    }

    haylen::navigation3d::NavMesh3DClient bake(const haylen::navigation3d::NavGeometry3D& geometry, const haylen::navigation3d::BakeSettings3D& settings) override {
        return (new FieldMesh(geometry, settings))->getClient();
    }
};
```

```cpp
const HaylenHandle added = backends.add(field.getClient(), owner);
```

### A font format

The format turns its file into an OpenType font, which the engine then draws like any other. A format whose glyphs are no OpenType font answers another kind and gives its faces in `open` in place of `unpack`.

```cpp
#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "haylen/text/FontFormatProvider.hpp"
#include "haylen/text/FontFormatsClient.hpp"

// Reads the fonts whose file is an OpenType font behind a mark of four bytes, with every byte turned over.
class SealedFonts final : public haylen::text::FontFormatProvider {
  public:
    using Client = haylen::text::FontFormatClient;

    void listExtensions(HaylenSink extensions) noexcept override {
        const HaylenTextFontFormatExtension extension = Client::Extension::toC({.text = ".sealed"});
        extensions.write(extensions.user, &extension);
    }

    bool recognizes(std::span<const std::byte> file) override {
        return file.size() > kMark.size() && std::ranges::equal(file.first(kMark.size()), kMark);
    }

    Client::Kind getKind(std::span<const std::byte>) override {
        return Client::Kind::OpenType;
    }

    void unpack(std::span<const std::byte> file, HaylenSink chunks) override {
        std::vector<std::byte> font(file.begin() + kMark.size(), file.end());
        std::ranges::transform(font, font.begin(), [](std::byte value) { return ~value; });
        const HaylenTextFontFormatChunk chunk = Client::Chunk::toC({.data = font});
        chunks.write(chunks.user, &chunk);
    }

  private:
    static constexpr std::array<std::byte, 4> kMark{std::byte{'S'}, std::byte{'E'}, std::byte{'A'}, std::byte{'L'}};
};
```

```cpp
const HaylenHandle added = formats.add(sealed.getClient(), owner);
```

### Elements for screen readers

A plugin that draws without nodes tells screen readers what it shows. The UI calls `describe` only while a screen reader or the app wants the elements. The bounds are in framebuffer pixels, and an element keeps its `id` from frame to frame.

```lua
-- plugins/boss-bar/source/plugin.lua
local m = require('haylen.math')

local BossBar = {health = 1}

function BossBar:describe(elements)
    elements:add({
        id = 1,
        bounds = m.rect2d(40, 40, 600, 24),
        role = 'progressBar',
        label = 'Health of the boss',
        value = string.format('%d percent', math.floor(self.health * 100)),
    })
end

-- The bar takes no action.
function BossBar:perform(element, action)
    return false
end

return {
    contributes = {
        ['haylen.ui.AccessibilityProviders'] = {{label = 'Boss', provider = BossBar}},
    },
}
```

### A text field of a plugin

A session edits a field that the plugin draws itself, with the input methods and the on-screen keyboard of the platform. One session lasts at a time, so a plugin opens it when the person taps the field.

```cpp
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/ui/TextInputSessionProvider.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"

// The chat line that the plugin draws itself, which edits through the text input of the platform.
class ChatLine final : public haylen::ui::TextInputSessionProvider {
  public:
    explicit ChatLine(haylen::ui::TextInputSessionsClient registry) noexcept : sessions(registry) {}

    void open(HaylenOwner owner, haylen::math::Rect2D bounds) {
        handle = sessions.add({.id = 1, .revision = ++revision, .text = text, .bounds = bounds, .caret = {bounds.x, bounds.y, 2.0F, bounds.height}}, getClient(), owner);
    }

    void edit(std::string_view value, std::int32_t, std::int32_t) override {
        text = value;
    }

    // The line only knows the return key, and an action that it does not know, such as Tab, changes nothing.
    void act(haylen::platform::EventQueueClient::TextAction action) override {
        if (action != haylen::platform::EventQueueClient::TextAction::Submit) {
            return;
        }

        sent = text;
        static_cast<void>(sessions.remove(handle));
    }

    void end() override {
        handle = 0;
    }

    std::string text;
    std::string sent;

  private:
    haylen::ui::TextInputSessionsClient sessions;
    HaylenHandle handle = 0;
    std::uint64_t revision = 0;
};
```

```cpp
line.open(owner, {24.0F, 640.0F, 480.0F, 48.0F});
```

### A world that arcs meet

The function `arc:trace` of [`haylen.navigation3d`](../lua-api/navigation3d.md#arctraceaim-world-options) follows the arc of a teleport through any world that a module of Lua adds, so a plugin whose world is neither one of physics nor a render world, such as a planet made of voxels, takes part without a change to the engine. The [module](lua.md#a-module-of-your-own) adds the class of its world with `lua::RayWorlds3D::add`, next to a class that casts the segments of one call. This world is a level sea at a height:

```cpp
#include <array>
#include <optional>
#include <string_view>

#include "haylen/lua/3d/RayWorlds3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace sea_plugin {

struct Sea {
    float height = 0.0F;
};

// Casts the segments of one arc into the sea, which the option `depth` of the call lowers.
class SeaSegments final {
  public:
    static constexpr std::array<std::string_view, 1> kFilterFields{"depth"};

    SeaSegments(lua_State* L, const Sea& sea, int options) : height(sea.height) {
        float depth = 0.0F;
        if (options != 0) {
            haylen::lua::Options::unchecked(L, options).read("depth", depth);
        }
        height -= depth;
    }

    std::optional<haylen::math::RayHit3D> operator()(const haylen::math::Ray3D& segment) const {
        const float distance = (height - segment.origin.y) / segment.direction.y;
        if (!(distance >= 0.0F && distance <= segment.length)) {
            return std::nullopt;
        }
        return haylen::math::RayHit3D{.point = segment.at(distance), .normal = haylen::math::Vec3::up(), .distance = distance, .fraction = segment.fractionAt(distance)};
    }

  private:
    float height;
};

} // namespace sea_plugin

template <> struct haylen::lua::Type<sea_plugin::Sea> {
    static constexpr const char* kName = "sea.Sea";
    using Storage = sea_plugin::Sea;
};
```

The `install` of the module builds the class as any [type of your own](lua.md#a-type-of-your-own) and then adds it:

```cpp
haylen::lua::ClassBuilder<sea_plugin::Sea>(L).field<&sea_plugin::Sea::height>("height").install();
haylen::lua::RayWorlds3D::add<sea_plugin::Sea, sea_plugin::SeaSegments>(L);
```

A script then calls `arc:trace(aim, sea, {depth = 0.5})`. The call takes the names of `kFilterFields` next to `navMesh` and `filter`, and refuses any other.

### An authenticator

The function `signIn` returns the account, or a promise of it. A promise that rejects fails the sign-in with the code and the message of its error, and the [codes of a sign-in](../network/architecture.md#authenticators-of-plugins) tell the app what to do. An error without a code is `failed`.

```lua
-- plugins/accounts/source/plugin.lua
local async = require('async')
local http = require('http')

local Accounts = {}

function Accounts:signIn(options)
    return async.promise(function()
        local response, failure = http.client.post('https://accounts.example.com/guests', {json = {device = 'phone'}}):await()
        if not response then
            error({code = 'offline', message = 'The account server does not answer. ' .. failure.message})
        elseif response.status == 403 then
            error({code = 'refused', message = 'This device may not play.'})
        end

        local guest = response.json()
        return {id = guest.id, name = guest.name}
    end)
end

function Accounts:signOut()
end

return {
    contributes = {
        ['haylen.net.Authenticators'] = {{name = 'accounts.Guest', authenticator = Accounts}},
    },
}
```

```lua
local account = net.signInAsync('accounts.Guest'):await()
```

### A matchmaker

A matchmaker answers the place of the player in a lobby at once and reports what happens to it through the function `events`. A place that enters hears the lobby, its owner and every member, itself among them. The options of a lobby, a join and a search carry the version of the app, and only players of the same one meet. This matchmaker keeps its lobbies on the device, for a game whose players share one screen.

```lua
-- plugins/table-top/source/plugin.lua
local Place = {}
Place.__index = Place

local Lobbies = {open = {}, seats = 0}

-- Tells every place of the lobby what happened.
function Lobbies.report(lobby, event)
    for _, place in ipairs(lobby.places) do
        place.events(event)
    end
end

function Lobbies.enter(lobby, events, memberData)
    Lobbies.seats = Lobbies.seats + 1
    local place = setmetatable({lobby = lobby, member = 'seat-' .. Lobbies.seats, data = memberData, events = events}, Place)
    lobby.owner = lobby.owner or place.member

    events({kind = 'entered', lobby = lobby.id, inviteCode = lobby.id, member = place.member, maxMembers = lobby.maxMembers, data = lobby.data, locked = lobby.locked})
    events({kind = 'ownerChanged', member = lobby.owner})
    for _, other in ipairs(lobby.places) do
        events({kind = 'joined', member = other.member, name = other.member, memberData = other.data})
    end

    table.insert(lobby.places, place)
    Lobbies.report(lobby, {kind = 'joined', member = place.member, name = place.member, memberData = place.data})
    return place
end

function Place:requireOwner()
    if self.lobby.owner ~= self.member then
        error('Only the owner of the lobby does this.')
    end
end

function Place:replaceData(data)
    self:requireOwner()
    self.lobby.data = data
    Lobbies.report(self.lobby, {kind = 'dataChanged', data = data})
end

function Place:replaceMemberData(data)
    self.data = data
    Lobbies.report(self.lobby, {kind = 'memberDataChanged', member = self.member, memberData = data})
end

function Place:setLocked(locked)
    self:requireOwner()
    self.lobby.locked = locked
    Lobbies.report(self.lobby, {kind = 'lockChanged', locked = locked})
end

function Place:transferOwnership(member)
    self:requireOwner()
    self.lobby.owner = member
    Lobbies.report(self.lobby, {kind = 'ownerChanged', member = member})
end

function Place:removeMember(member)
    self:requireOwner()
    for _, place in ipairs(self.lobby.places) do
        if place.member == member then
            place.events({kind = 'closed', code = 'removed', message = 'The owner of the lobby removed the player.'})
            place:release()
            return
        end
    end
end

-- The player leaves, the next one owns the lobby, and the last one closes it.
function Place:release()
    local lobby = self.lobby
    if not lobby then
        return
    end

    self.lobby = nil
    for index, place in ipairs(lobby.places) do
        if place == self then
            table.remove(lobby.places, index)
            break
        end
    end

    Lobbies.report(lobby, {kind = 'left', member = self.member})
    if #lobby.places == 0 then
        Lobbies.open[lobby.id] = nil
    elseif lobby.owner == self.member then
        lobby.owner = lobby.places[1].member
        Lobbies.report(lobby, {kind = 'ownerChanged', member = lobby.owner})
    end
end

local TableTop = {}

function TableTop:hostLobby(events, options)
    local id = 'table-' .. (Lobbies.seats + 1)
    local lobby = {id = id, maxMembers = options.maxMembers, visibility = options.visibility, data = options.data, version = options.appVersion, locked = false, places = {}}
    Lobbies.open[id] = lobby
    return Lobbies.enter(lobby, events, options.memberData)
end

-- Says why the player cannot enter the lobby, or nothing.
function TableTop.findObstacle(lobby, version)
    if not lobby then
        return 'notFound', 'No lobby has this ID.'
    elseif lobby.version ~= version then
        return 'versionMismatch', 'The players of the lobby have another version of the app.'
    elseif lobby.locked then
        return 'lobbyLocked', 'The lobby is locked, so nobody joins it.'
    elseif #lobby.places >= lobby.maxMembers then
        return 'lobbyFull', 'The lobby is full.'
    end
end

-- A place that could not enter belongs to no lobby.
function TableTop:joinLobby(id, events, options)
    local lobby = Lobbies.open[id]
    local code, message = TableTop.findObstacle(lobby, options.appVersion)
    if not code then
        return Lobbies.enter(lobby, events, options.memberData)
    end

    events({kind = 'failed', code = code, message = message})
    return setmetatable({}, Place)
end

-- The search and the join run without a break, so nobody takes the last place between them. The data of the options holds the filter already.
function TableTop:joinOrHostLobby(filter, events, options)
    local found = self:findLobbies({filter = filter, appVersion = options.appVersion}).lobbies[1]
    if found then
        return self:joinLobby(found.id, events, options)
    end
    return self:hostLobby(events, options)
end

function TableTop:findLobbies(options)
    local found = {}
    for id, lobby in pairs(Lobbies.open) do
        if lobby.visibility == 'public' and not TableTop.findObstacle(lobby, options.appVersion) and TableTop.matches(lobby.data, options.filter) then
            table.insert(found, {id = id, memberCount = #lobby.places, maxMembers = lobby.maxMembers, data = lobby.data})
        end
    end
    return {lobbies = found}
end

function TableTop.matches(data, filter)
    for key, value in pairs(filter or {}) do
        if not data or data[key] ~= value then
            return false
        end
    end
    return true
end

return {
    contributes = {
        ['haylen.net.Matchmakers'] = {{name = 'table-top.Lobbies', matchmaker = TableTop}},
    },
}
```

```lua
local lobby = net.hostLobby('table-top.Lobbies', {maxMembers = 4, visibility = 'public', data = {mode = 'race'}})
```

The players of a match across a network then talk through a [transport](../network/architecture.md#transports-of-plugins).

### A store of the content

The store holds the content that an app downloads, such as on a memory card that the system does not know. Reads run on several threads at once. A file that `write` replaced lasts through a loss of power, while the bytes of `append` last only once `sync` returned. The class `CardFolder` stands for the files of the card. The store serves the process before any engine starts, and the data view of `readRange` belongs to the library of the engine, so the plugin is one of the process in a C++ app.

<!-- example
struct CardFolder {
    explicit CardFolder(std::string_view name);
    bool contains(std::string_view file);
    std::uint64_t measure(std::string_view file);
    void read(std::string_view file, std::uint64_t offset, std::span<std::byte> target);
    void replace(std::string_view file, std::span<const std::byte> data);
    std::uint64_t append(std::string_view file, std::span<const std::byte> data);
    void flush(std::string_view file);
    void shorten(std::string_view file, std::uint64_t size);
    void erase(std::string_view file);
    std::vector<std::string> list(std::string_view parent);
    std::uint64_t getFreeSpace();
};
-->
```cpp
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/content/StoreFilesProvider.hpp"
#include "haylen/content/StoreProvider.hpp"
#include "haylen/content/StoresClient.hpp"
#include "varn/dataview/DataView.h"

// The downloaded content of one app in a folder of the memory card.
class CardFiles final : public haylen::content::StoreFilesProvider {
  public:
    explicit CardFiles(std::string_view identifier) : folder(identifier) {}

    bool exists(std::string_view name) override {
        return folder.contains(name);
    }

    std::uint64_t getSize(std::string_view name) override {
        return folder.contains(name) ? folder.measure(name) : 0;
    }

    void readRange(std::string_view name, std::uint64_t offset, varn_dataview* target) override {
        const varn::dataview::DataView view = varn::dataview::DataView::share(target);
        folder.read(name, offset, std::as_writable_bytes(std::span(view.data(), view.size())));
    }

    void write(std::string_view name, std::span<const std::byte> data) override {
        folder.replace(name, data);
        folder.flush(name);
    }

    std::uint64_t append(std::string_view name, std::span<const std::byte> data) override {
        return folder.append(name, data);
    }

    void sync(std::string_view name) override {
        folder.flush(name);
    }

    void truncate(std::string_view name, std::uint64_t size) override {
        folder.shorten(name, size);
    }

    void remove(std::string_view name) override {
        folder.erase(name);
    }

    void list(std::string_view parent, HaylenSink names) override {
        for (const std::string& file : folder.list(parent)) {
            const HaylenContentStoreFilesName name = haylen::content::StoreFilesClient::Name::toC({.name = file});
            names.write(names.user, &name);
        }
    }

    std::uint64_t getAvailableSpace() override {
        return folder.getFreeSpace();
    }

    void release() noexcept override {
        delete this;
    }

  private:
    CardFolder folder;
};

class CardStore final : public haylen::content::StoreProvider {
  public:
    haylen::content::StoreFilesClient open(std::string_view identifier) override {
        return std::make_unique<CardFiles>(identifier).release()->getClient();
    }

    void release() noexcept override {}
};
```

```cpp
class CardPlugin final : public haylen::core::Plugin {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("card-store");
        definition.setScope(haylen::core::PluginDefinition::Scope::Process);
        definition.require(haylen::content::StoresClient::kName, stores);
    }

    void startProcess(haylen::core::Kernel&) override {
        haylen::content::StoresClient(stores).add(store.getClient(), getOwner());
    }

  private:
    HaylenObject stores{};
    CardStore store;
};
```

The function `Application::configureProcess` of the app adds the plugin, as [scopes](plugins.md#scopes) shows.

### A native view of the desktops

On Windows and Linux the engine part makes the content of a `nativeView` node, a child window that the platform places where the node lies. The class `MapWindow` stands for the window of the SDK of the maps. The [native views guide](../ui/native-views.md) explains the views and the native parts that make them on the other platforms.

<!-- example
// MapWindow.hpp
#pragma once
#include <cstdint>
#include <string_view>

struct MapWindow {
    MapWindow(std::uint64_t parent, std::string_view params);
    std::uint64_t getHandle() noexcept;
    void show(std::string_view params) noexcept;
    void takeFocus() noexcept;
};
-->
```cpp
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "MapWindow.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/NativeViewContentProvider.hpp"
#include "haylen/platform/NativeViewMakerProvider.hpp"
#include "haylen/platform/NativeViewMakersClient.hpp"

// The content of one map, a child window that the SDK of the maps makes, sizes and draws.
class MapContent final : public haylen::platform::NativeViewContentProvider {
  public:
    MapContent(MapWindow child, HaylenCallback callback) noexcept : window(std::move(child)), events(callback) {}

    std::uint64_t getWindow() noexcept override {
        return window.getHandle();
    }

    void setParams(std::string_view params) noexcept override {
        window.show(params);
    }

    void focus(haylen::platform::NativeViewClient::FocusEntry) noexcept override {
        window.takeFocus();
    }

    // The node left its GUI, so the content ends with its window and its callback.
    void release() noexcept override {
        delete this;
    }

  private:
    MapWindow window;
    haylen::core::ContractCallback events;
};

class MapViews final : public haylen::platform::NativeViewMakerProvider {
  public:
    haylen::platform::NativeViewContentClient make(const haylen::platform::NativeViewMakerClient::Request& request, HaylenCallback events) override {
        auto content = std::make_unique<MapContent>(MapWindow(request.parent, request.params), events);
        return content.release()->getClient();
    }
};
```

```cpp
const HaylenHandle added = makers.add("maps", "map", views.getClient(), owner);
```

### A hook of the messages of Windows

The hook sees every message of the queue of the window before the window does and answers whether it keeps the message. The registry exists on Windows alone, so the plugin asks for it as an optional service.

```cpp
#include <cstdint>

#include "haylen/platform/WindowsMessageHookProvider.hpp"
#include "haylen/platform/WindowsMessagesClient.hpp"

// Hears the clicks on the tray icon of the plugin, which Windows reports as a message that the plugin picked.
class TrayMessages final : public haylen::platform::WindowsMessageHookProvider {
  public:
    static constexpr std::uint32_t kTrayMessage = 0x8001;

    bool message(const haylen::platform::WindowsMessageHookClient::Message& message) override {
        if (message.message != kTrayMessage) {
            return false;
        }

        clicks += 1;
        return true;
    }

    std::uint32_t clicks = 0;
};
```

```cpp
const HaylenHandle added = messages.add(tray.getClient(), owner);
```
