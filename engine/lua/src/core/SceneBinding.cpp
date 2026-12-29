#include "core/SceneBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EventsBinding.hpp"
#include "core/ScriptedEffectFactory.hpp"
#include "core/ScriptedLoadingView.hpp"
#include "core/ScriptedScene.hpp"
#include "core/ScriptedTransition.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/scenes/Direction.hpp"
#include "haylen/scenes/EffectsClient.hpp"
#include "haylen/scenes/LoadingViewObject.hpp"
#include "haylen/scenes/Outcome.hpp"
#include "haylen/scenes/SceneObject.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "haylen/scenes/TransitionObject.hpp"
#include "modules/SceneModule.hpp"
#include "nodes/WorldBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua {

template <> struct Type<haylen::core::SceneLoad> {
    static constexpr const char* kName = "haylen.SceneLoad";
    using Storage = std::weak_ptr<haylen::core::SceneLoad>;
};

} // namespace haylen::lua

namespace haylen::lua::core {

haylen::scenes::ScenesClient SceneBinding::getClient(lua_State* L) {
    return lua::Runtime::getEngine(L).getClient<haylen::scenes::ScenesClient>();
}

// A transition with a duration draws the effect that `effect` names, with its direction and color, or a custom effect table, and fades through its color, black by default, without one.
void SceneBinding::readTransition(lua_State* L, int index, const std::optional<lua::Options>& fields, Request& request) {
    if (!fields) {
        return;
    }

    bool blockInput = true;
    fields->read("duration", request.change.seconds);
    fields->read("ease", request.ease);
    fields->read("blockInput", blockInput);
    fields->read("reducedMotion", request.change.motionReduction);
    request.change.inputDuringChange = !blockInput;

    if (lua_getfield(L, index, "effect") == LUA_TTABLE) {
        lua_getfield(L, index, "color");
        lua_getfield(L, index, "direction");
        const bool configured = !lua_isnil(L, -1) || !lua_isnil(L, -2);
        lua_pop(L, 2);

        if (configured) {
            throw std::invalid_argument("A custom transition effect takes no color or direction.");
        }

        request.effect = std::make_shared<lua::core::ScriptedTransition>(L, -1);
        lua_pop(L, 1);
        return;
    }

    if (!lua_isnil(L, -1) && lua_type(L, -1) != LUA_TSTRING) {
        throw std::invalid_argument("The transition effect must be the name of a built-in effect or a table with a \"render\" method.");
    }

    lua_pop(L, 1);

    // The renderers and the scripts offer their effects to the scenes by name, such as the effects of the 2D renderer.
    std::string name(kDefaultEffect);
    haylen::scenes::ScenesClient::EffectOptions options{.direction = haylen::scenes::Direction::Left, .color = haylen::math::Color::black(), .next = nullptr};
    fields->read("effect", name);
    fields->read("direction", options.direction);
    fields->read("color", options.color);

    const haylen::scenes::TransitionClient made = getClient(L).makeEffect(name, options);
    if (!made.isPresent()) {
        lua_pushfstring(L, "unknown value '%s'", name.c_str());
        lua::Table::raiseFieldError(L, "effect");
    }

    std::shared_ptr<haylen::core::TransitionEffect> effect = haylen::scenes::TransitionObject::takeEffect(lua::Runtime::getEngine(L), made);
    if (request.change.seconds > 0.0F) {
        request.effect = std::move(effect);
    }
}

void SceneBinding::readOptions(lua_State* L, int index, const std::optional<lua::Options>& fields, Request& request) {
    const haylen::core::SceneManager::Options defaults;
    request.loading = {.view = {}, .delay = defaults.loadingDelay, .minimumTime = defaults.minimumLoadingTime, .fadeOut = defaults.loadingFadeOut, .unloadBeforeLoad = defaults.unloadBeforeLoad, .next = nullptr};
    readTransition(L, index, fields, request);
    if (!fields) {
        return;
    }

    fields->read("loadingDelay", request.loading.delay);
    fields->read("minimumLoadingTime", request.loading.minimumTime);
    fields->read("loadingFadeOut", request.loading.fadeOut);
    fields->read("unloadBeforeLoad", request.loading.unloadBeforeLoad);

    if (lua_getfield(L, index, "parameters") != LUA_TNIL) {
        request.change.parameters = lua::VariantConverter::read(L, -1);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, index, "loading") != LUA_TNIL) {
        lua::Table::requireType(L, "loading", LUA_TTABLE);
        request.view = std::make_shared<lua::core::ScriptedLoadingView>(L, -1);
    }

    lua_pop(L, 1);
}

void SceneBinding::readChange(lua_State* L, Request& request) {
    luaL_checktype(L, 1, LUA_TTABLE);
    static_cast<void>(lua::core::ScriptedScene::readProcessMode(L, 1));
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kChangeFields});
    readOptions(L, 2, fields, request);
}

// The objects that the service releases are lent last, once nothing of the script can fail before the call.
void SceneBinding::lend(lua_State* L, Request& request) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    if (request.effect) {
        request.change.custom = haylen::scenes::TransitionObject::lend(engine, std::move(request.effect), std::move(request.ease));
    }

    if (request.view) {
        request.loading.view = haylen::scenes::LoadingViewObject::lend(engine, std::move(request.view));
    }

    request.chained = haylen::scenes::ScenesClient::Loading::toC(request.loading);
    request.change.next = &request.chained.header;
}

// Pushes the table of a Lua scene, or `false` for a scene pushed from C++, so positions in lists stay aligned.
void SceneBinding::pushScene(lua_State* L, const haylen::core::Scene& scene) {
    if (const auto* scripted = dynamic_cast<const lua::core::ScriptedScene*>(&scene)) {
        scripted->pushTable(L);
        return;
    }

    lua_pushboolean(L, 0);
}

void SceneBinding::pushLent(lua_State* L, haylen::scenes::SceneClient scene) {
    const haylen::scenes::SceneObject* lent = haylen::scenes::SceneObject::find(scene);
    const std::shared_ptr<haylen::core::Scene> taken = lent == nullptr ? nullptr : lent->getScene();
    scene.release();
    if (!taken) {
        lua_pushboolean(L, 0);
        return;
    }

    pushScene(L, *taken);
}

void SceneBinding::pushLoadFailure(lua_State* L, const haylen::core::SceneManager::SceneLoadFailed& failure) {
    lua_createtable(L, 0, 2);
    pushScene(L, *failure.scene);
    lua_setfield(L, -2, "scene");
    lua_pushstring(L, failure.error->what());
    lua_setfield(L, -2, "error");
}

void SceneBinding::pushLoad(lua_State* L, haylen::core::SceneLoad& load) {
    lua::Userdata::emplace<haylen::core::SceneLoad>(L, load.weak_from_this());
}

// Asks for a change with `push(scene, options)`, which returns nothing, since the events of the scenes tell how the change goes.
int SceneBinding::push(lua_State* L) {
    Request request;
    readChange(L, request);
    const haylen::scenes::ScenesClient scenes = getClient(L);
    std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::get(L, 1);
    lend(L, request);
    scenes.pushScene(haylen::scenes::SceneObject::lend(std::move(scene)), request.change);
    return 0;
}

int SceneBinding::replace(lua_State* L) {
    Request request;
    readChange(L, request);
    const haylen::scenes::ScenesClient scenes = getClient(L);
    std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::get(L, 1);
    lend(L, request);
    scenes.replaceScene(haylen::scenes::SceneObject::lend(std::move(scene)), request.change);
    return 0;
}

int SceneBinding::pop(lua_State* L) {
    Request request;
    readOptions(L, 1, lua::Options::find(L, 1, {kTransitionFields}), request);
    lend(L, request);
    getClient(L).pop(request.change);
    return 0;
}

int SceneBinding::popTo(lua_State* L) {
    const auto level = lua::Stack::read<std::uint32_t>(L, 1);
    Request request;
    readOptions(L, 2, lua::Options::find(L, 2, {kTransitionFields}), request);
    lend(L, request);
    getClient(L).popTo(level, request.change);
    return 0;
}

int SceneBinding::popToRoot(lua_State* L) {
    Request request;
    readOptions(L, 1, lua::Options::find(L, 1, {kTransitionFields}), request);
    lend(L, request);
    getClient(L).popTo(1, request.change);
    return 0;
}

// Starts loading a scene with `preloadAsync(scene, {parameters, owner, cancel})` and returns a promise that resolves with `true` once it loaded. A preload that the owner, the cancellation or `scene.clear` ends first unloads the scene and rejects with the code `cancelled`, and a failed load rejects with its error, which the event of the failed load reports too, so neither stops the app.
int SceneBinding::preloadAsync(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    static_cast<void>(lua::core::ScriptedScene::readProcessMode(L, 1));
    Request request;
    lua::Promise::checkOptions(L, 2, kPreloadOptions);
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {lua::Promise::kTieOptions, kPreloadOptions}); fields && fields->push("parameters")) {
        request.change.parameters = lua::VariantConverter::read(L, -1);
        lua_pop(L, 1);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::get(L, 1);
    const std::weak_ptr<lua::core::ScriptedScene> held = scene;
    const lua::Promise promise(engine);
    const haylen::core::Failure dropped{.code = "cancelled", .message = "The call \"scene.preloadAsync\" was cancelled."};
    // clang-format off
    request.change.ended = haylen::core::ContractCallback::make<haylen::scenes::ScenesClient::Ended>([promise, dropped](const haylen::scenes::ScenesClient::Ended& ended) {
        if (ended.outcome == haylen::scenes::Outcome::Failed) {
            promise.rejectHandled(std::string(ended.message));
            return;
        }

        if (ended.outcome != haylen::scenes::Outcome::Completed) {
            promise.rejectHandled(dropped);
            return;
        }

        promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
    });
    // clang-format on
    lend(L, request);
    getClient(L).preload(haylen::scenes::SceneObject::lend(std::move(scene)), request.change);
    // clang-format off
    promise.tie(L, 2, "scene.preloadAsync", [&engine, held] {
        const std::shared_ptr<lua::core::ScriptedScene> preloaded = held.lock();
        const haylen::scenes::ScenesClient scenes = engine.findClient<haylen::scenes::ScenesClient>();
        if (!preloaded || !scenes.isPresent()) {
            return;
        }

        const std::unique_ptr<haylen::scenes::SceneObject> asked = haylen::scenes::SceneObject::make(preloaded);
        if (scenes.isPreloaded(asked->getClient())) {
            scenes.cancelPreload(asked->getClient());
        }
    });
    // clang-format on
    promise.push(L);
    return 1;
}

int SceneBinding::clear(lua_State* L) {
    getClient(L).clear();
    return 0;
}

int SceneBinding::size(lua_State* L) {
    lua::Stack::push(L, getClient(L).getDepth());
    return 1;
}

int SceneBinding::top(lua_State* L) {
    const haylen::scenes::ScenesClient scenes = getClient(L);
    const std::uint32_t depth = scenes.getDepth();
    if (depth == 0) {
        lua_pushnil(L);
        return 1;
    }

    pushLent(L, scenes.getScene(depth - 1));
    if (lua_isboolean(L, -1)) {
        lua_pop(L, 1);
        lua_pushnil(L);
    }

    return 1;
}

// Returns the scene at a position counted from 1 at the bottom of the stack, or `nil` past its ends.
int SceneBinding::at(lua_State* L) {
    const auto index = lua::Stack::read<lua_Integer>(L, 1);
    const haylen::scenes::ScenesClient scenes = getClient(L);
    if (index < 1 || index > static_cast<lua_Integer>(scenes.getDepth())) {
        lua_pushnil(L);
        return 1;
    }

    pushLent(L, scenes.getScene(static_cast<std::uint32_t>(index - 1)));
    return 1;
}

int SceneBinding::list(lua_State* L) {
    const haylen::scenes::ScenesClient scenes = getClient(L);
    const std::uint32_t depth = scenes.getDepth();
    lua_createtable(L, static_cast<int>(depth), 0);
    for (std::uint32_t index = 0; index < depth; ++index) {
        pushLent(L, scenes.getScene(index));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

int SceneBinding::transitioning(lua_State* L) {
    lua::Stack::push(L, getClient(L).isTransitioning());
    return 1;
}

int SceneBinding::loadingViewOpacity(lua_State* L) {
    lua::Stack::push(L, getClient(L).getLoadingViewOpacity());
    return 1;
}

// Returns the state of the scene of a table, `unloaded` for a table whose scene the engine no longer holds, or `nil` for a table that never was a scene.
int SceneBinding::state(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);

    if (const std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::find(L, 1)) {
        lua::Stack::push(L, haylen::core::EnumNames<haylen::core::Scene::State>::name(scene->getState()));
        return 1;
    }

    if (lua::core::ScriptedScene::wasScene(L, 1)) {
        lua::Stack::push(L, haylen::core::EnumNames<haylen::core::Scene::State>::name(haylen::core::Scene::State::Unloaded));
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// Returns the world of the scene of a table, which the scene owns from the start of its load until it unloads.
int SceneBinding::world(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::find(L, 1);
    const haylen::core::Scene::State state = scene ? scene->getState() : haylen::core::Scene::State::Unloaded;
    if (state == haylen::core::Scene::State::Created || state == haylen::core::Scene::State::Unloaded) {
        throw std::logic_error("The table is no scene that loads or runs, so it has no world. Call \"scene.world\" from the hooks of a scene, from its load until it unloads.");
    }

    lua::nodes::WorldBinding::push(L, scene->getWorld());
    return 1;
}

// Returns the progress of the load of a scene and its message.
void SceneBinding::pushProgress(lua_State* L, const haylen::core::SceneLoad::Progress& progress) {
    lua_createtable(L, 0, 2);
    lua_pushnumber(L, progress.value);
    lua_setfield(L, -2, "value");
    lua::Stack::push(L, progress.message);
    lua_setfield(L, -2, "message");
}

int SceneBinding::sceneLoadProgress(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::find(L, 1);
    const haylen::core::SceneLoad::Progress current = scene ? scene->getLoadProgress() : haylen::core::SceneLoad::Progress{};
    pushProgress(L, current);
    return 1;
}

// Reports the progress of the work the scene does itself with `context:progress(value, message)`.
int SceneBinding::loadProgress(lua_State* L) {
    haylen::core::SceneLoad& load = lua::Userdata::check<haylen::core::SceneLoad>(L, 1);
    load.setProgress(lua::Stack::read<float>(L, 2), lua_isnoneornil(L, 3) ? std::string() : lua::Stack::read<std::string>(L, 3));
    return 0;
}

// Preloads one asset group or a list of them with `context:preloadAsync(groups, {owner, cancel})` and returns a promise that resolves with `true` once all of them loaded, or rejects with the first failure, which also fails the load. The owner and the cancellation give up the promise while the load still holds for the groups.
int SceneBinding::loadPreload(lua_State* L) {
    haylen::core::SceneLoad& load = lua::Userdata::check<haylen::core::SceneLoad>(L, 1);
    const bool single = lua_type(L, 2) == LUA_TSTRING;
    const std::vector<std::string> groups = single ? std::vector<std::string>{lua::Stack::read<std::string>(L, 2)} : lua::Stack::read<std::vector<std::string>>(L, 2);
    lua::Promise::checkOptions(L, 3);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    promise.tie(L, 3, "context:preloadAsync");
    auto remaining = std::make_shared<std::size_t>(groups.size());
    for (const std::string& group : groups) {
        // clang-format off
        load.preload(group, [promise, remaining](const std::optional<haylen::core::AppError>& failure) {
            if (failure) {
                promise.rejectHandled(failure->what());
                return;
            }

            if (--*remaining == 0) {
                promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
            }
        });
        // clang-format on
    }

    if (groups.empty()) {
        promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
    }

    promise.push(L);
    return 1;
}

int SceneBinding::loadParameters(lua_State* L) {
    lua::VariantConverter::push(L, lua::Userdata::check<haylen::core::SceneLoad>(L, 1).getParameters());
    return 1;
}

// Names an effect with `addEffect(name, factory, {owner})`, where `factory(options)` receives the `direction` and `color` of a change that names the effect and returns the table of the effect, which takes the fields of a custom effect.
int SceneBinding::addEffect(lua_State* L) {
    const auto name = lua::Stack::read<std::string_view>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto factory = std::make_shared<lua::core::ScriptedEffectFactory>(listener.function, lua::Runtime::getMainThread(L));
    HaylenOwner owner = 0;
    factory->attach(lua::ContractValues::makeOwner(L, listener.owner, owner));
    try {
        engine.getClient<haylen::scenes::EffectsClient>().add(name, factory->getClient(), owner);
    } catch (...) {
        factory->disconnect();
        throw;
    }

    engine.getService<lua::ScriptPlugin>().getModule<lua::modules::SceneModule>().keep(factory);
    lua::Owners::pushConnection(L, listener, haylen::core::Connection(factory));
    return 1;
}

int SceneBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"push", &lua::Binding::native<&push>},
        {"replace", &lua::Binding::native<&replace>},
        {"pop", &lua::Binding::native<&pop>},
        {"popTo", &lua::Binding::native<&popTo>},
        {"popToRoot", &lua::Binding::native<&popToRoot>},
        {"preloadAsync", &lua::Binding::native<&preloadAsync>},
        {"clear", &lua::Binding::native<&clear>},
        {"size", &lua::Binding::native<&size>},
        {"top", &lua::Binding::native<&top>},
        {"at", &lua::Binding::native<&at>},
        {"list", &lua::Binding::native<&list>},
        {"transitioning", &lua::Binding::native<&transitioning>},
        {"loadingViewOpacity", &lua::Binding::native<&loadingViewOpacity>},
        {"state", &lua::Binding::native<&state>},
        {"loadProgress", &lua::Binding::native<&sceneLoadProgress>},
        {"world", &lua::Binding::native<&world>},
        {"addEffect", &lua::Binding::native<&addEffect>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void SceneBinding::install(lua_State* L) {
    lua::VariantConverter::addObject<haylen::core::Scene>(&pushScene);
    EventsBinding::addPayload<haylen::core::SceneManager::SceneLoadFailed>(&pushLoadFailure);
    lua::ClassBuilder<haylen::core::SceneLoad>(L).function("progress", &lua::Binding::native<&loadProgress>).function("preloadAsync", &lua::Binding::native<&loadPreload>).property("parameters", &lua::Binding::native<&loadParameters>).install();
    lua::Binding::preload(L, "haylen.scene", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
