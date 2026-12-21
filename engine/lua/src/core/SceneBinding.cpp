#include "core/SceneBinding.hpp"

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/EventsBinding.hpp"
#include "core/ScriptedLoadingView.hpp"
#include "core/ScriptedScene.hpp"
#include "core/ScriptedTransition.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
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

// A transition with a duration draws the effect that `effect` names, with its direction and color, or a custom effect table, and fades through its color, black by default, without one.
haylen::core::SceneManager::Transition SceneBinding::readTransition(lua_State* L, int index, const std::optional<lua::Options>& fields) {
    haylen::core::SceneManager::Transition transition;
    if (!fields) {
        return transition;
    }

    fields->read("duration", transition.duration);
    fields->read("ease", transition.ease);
    fields->read("blockInput", transition.blockInput);
    fields->read("reducedMotion", transition.motionReduction);

    if (lua_getfield(L, index, "effect") == LUA_TTABLE) {
        lua_getfield(L, index, "color");
        lua_getfield(L, index, "direction");
        const bool configured = !lua_isnil(L, -1) || !lua_isnil(L, -2);
        lua_pop(L, 2);

        if (configured) {
            throw std::invalid_argument("A custom transition effect takes no color or direction.");
        }

        transition.effect = std::make_shared<lua::core::ScriptedTransition>(L, -1);
        lua_pop(L, 1);
        return transition;
    }

    if (!lua_isnil(L, -1) && lua_type(L, -1) != LUA_TSTRING) {
        throw std::invalid_argument("The transition effect must be the name of a built-in effect or a table with a \"render\" method.");
    }

    lua_pop(L, 1);

    // The renderers offer the built-in effects to the scene manager by name, such as the effects of the 2D renderer.
    std::string name(kDefaultEffect);
    haylen::core::TransitionEffect::Options options;
    fields->read("effect", name);
    fields->read("direction", options.direction);
    fields->read("color", options.color);

    std::shared_ptr<haylen::core::TransitionEffect> effect = lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().makeEffect(name, options);
    if (!effect) {
        lua_pushfstring(L, "unknown value '%s'", name.c_str());
        lua::Table::raiseFieldError(L, "effect");
    }

    if (transition.duration > 0.0F) {
        transition.effect = std::move(effect);
    }

    return transition;
}

haylen::core::SceneManager::Options SceneBinding::readOptions(lua_State* L, int index, const std::optional<lua::Options>& fields) {
    haylen::core::SceneManager::Options options{.transition = readTransition(L, index, fields)};
    if (!fields) {
        return options;
    }

    fields->read("loadingDelay", options.loadingDelay);
    fields->read("minimumLoadingTime", options.minimumLoadingTime);
    fields->read("loadingFadeOut", options.loadingFadeOut);
    fields->read("unloadBeforeLoad", options.unloadBeforeLoad);

    if (lua_getfield(L, index, "parameters") != LUA_TNIL) {
        options.parameters = lua::VariantConverter::read(L, -1);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, index, "loading") != LUA_TNIL) {
        lua::Table::requireType(L, "loading", LUA_TTABLE);
        options.loading = std::make_shared<lua::core::ScriptedLoadingView>(L, -1);
    }

    lua_pop(L, 1);
    return options;
}

// Pushes the table of a Lua scene, or `false` for a scene pushed from C++, so positions in lists stay aligned.
void SceneBinding::pushScene(lua_State* L, const haylen::core::Scene& scene) {
    if (const auto* scripted = dynamic_cast<const lua::core::ScriptedScene*>(&scene)) {
        scripted->pushTable(L);
        return;
    }

    lua_pushboolean(L, 0);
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

// Reads the change of a push or a replace, with the scene at index 1 and its options at index 2.
haylen::core::SceneManager::Options SceneBinding::readChange(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    (void)lua::core::ScriptedScene::readProcessMode(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kChangeFields});
    return readOptions(L, 2, fields);
}

// Asks for a change with `push(scene, options)`, which returns nothing, since the events of the scenes tell how the change goes.
int SceneBinding::push(lua_State* L) {
    haylen::core::SceneManager::Options change = readChange(L);
    lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().push(lua::core::ScriptedScene::get(L, 1), std::move(change));
    return 0;
}

int SceneBinding::replace(lua_State* L) {
    haylen::core::SceneManager::Options change = readChange(L);
    lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().replace(lua::core::ScriptedScene::get(L, 1), std::move(change));
    return 0;
}

int SceneBinding::pop(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kTransitionFields});
    lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().pop(readTransition(L, 1, fields));
    return 0;
}

int SceneBinding::popTo(lua_State* L) {
    const auto level = lua::Stack::read<std::size_t>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kTransitionFields});
    lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().popTo(level, readTransition(L, 2, fields));
    return 0;
}

int SceneBinding::popToRoot(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kTransitionFields});
    lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().popToRoot(readTransition(L, 1, fields));
    return 0;
}

// Starts loading a scene with `preloadAsync(scene, parameters, {owner, cancel})` and returns a promise that resolves with `true` once it loaded. A preload that the owner, the cancellation or `scene.clear` ends first unloads the scene and rejects with the code `cancelled`, and a failed load rejects with its error, which the event of the failed load reports too, so neither stops the app.
int SceneBinding::preloadAsync(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    (void)lua::core::ScriptedScene::readProcessMode(L, 1);
    haylen::core::Variant parameters = lua::VariantConverter::read(L, 2);
    lua::Promise::checkOptions(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::get(L, 1);
    const lua::Promise promise(engine);
    const lua::Promise::Failure dropped{.code = "cancelled", .message = "The call \"scene.preloadAsync\" was cancelled."};
    const haylen::core::Lifetime owner = readOwnerLifetime(L, 3);
    // clang-format off
    engine.getService<haylen::core::SceneManager>().preload(scene, std::move(parameters), [promise, dropped](const haylen::core::SceneManager::Result& result) {
        if (result.error) {
            promise.rejectHandled(result.error->what());
            return;
        }

        if (result.outcome != haylen::scenes::Outcome::Completed) {
            promise.rejectHandled(dropped);
            return;
        }

        promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
    }, owner);
    promise.tie(L, 3, "scene.preloadAsync", [&engine, held = std::weak_ptr<lua::core::ScriptedScene>(scene)] {
        const std::shared_ptr<lua::core::ScriptedScene> preloaded = held.lock();
        haylen::core::SceneManager& scenes = engine.getService<haylen::core::SceneManager>();
        if (preloaded && scenes.isPreloaded(*preloaded)) {
            scenes.cancelPreload(*preloaded);
        }
    });
    // clang-format on
    promise.push(L);
    return 1;
}

// The lifetime of the `owner` of the options at index, or of the default owner when they name none, so a completion never runs for an owner that ended.
haylen::core::Lifetime SceneBinding::readOwnerLifetime(lua_State* L, int options) {
    const std::optional<lua::Options> fields = lua_istable(L, options) ? std::optional(lua::Options::unchecked(L, options)) : std::nullopt;
    const int owner = lua::Owners::pushOwner(L, fields);
    if (owner == 0) {
        return {};
    }

    const haylen::core::Lifetime lifetime = lua::Owners::getLifetime(L, owner);
    lua_pop(L, 1);
    return lifetime;
}

int SceneBinding::clear(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().clear();
    return 0;
}

int SceneBinding::size(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().size());
    return 1;
}

int SceneBinding::top(lua_State* L) {
    const haylen::core::Scene* scene = lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().getTop();
    if (scene == nullptr || dynamic_cast<const lua::core::ScriptedScene*>(scene) == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    pushScene(L, *scene);
    return 1;
}

// Returns the scene at a position counted from 1 at the bottom of the stack, or `nil` past its ends.
int SceneBinding::at(lua_State* L) {
    const auto index = lua::Stack::read<lua_Integer>(L, 1);
    const haylen::core::SceneManager& scenes = lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>();
    if (index < 1 || static_cast<std::size_t>(index) > scenes.size()) {
        lua_pushnil(L);
        return 1;
    }

    pushScene(L, scenes.at(static_cast<std::size_t>(index - 1)));
    return 1;
}

int SceneBinding::list(lua_State* L) {
    const haylen::core::SceneManager& scenes = lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>();
    lua_createtable(L, static_cast<int>(scenes.size()), 0);
    lua_Integer index = 0;
    for (const std::shared_ptr<haylen::core::Scene>& scene : scenes) {
        pushScene(L, *scene);
        lua_rawseti(L, -2, ++index);
    }

    return 1;
}

int SceneBinding::transitioning(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().isTransitioning());
    return 1;
}

int SceneBinding::loadingViewOpacity(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::core::SceneManager>().getLoadingViewOpacity());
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
    if (!scene || !scene->getWorld()) {
        throw std::logic_error("The table is no scene that loads or runs, so it has no world. Call \"scene.world\" from the hooks of a scene, from its load until it unloads.");
    }

    lua::nodes::WorldBinding::push(L, scene->getWorld());
    return 1;
}

// Returns the progress of the load of a scene and its message.
int SceneBinding::sceneLoadProgress(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const std::shared_ptr<lua::core::ScriptedScene> scene = lua::core::ScriptedScene::find(L, 1);
    const haylen::core::SceneLoad::Progress current = scene ? scene->getLoadProgress() : haylen::core::SceneLoad::Progress{};
    lua_pushnumber(L, current.value);
    lua::Stack::push(L, current.message);
    return 2;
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

    promise.tie(L, 3, "context:preloadAsync");
    promise.push(L);
    return 1;
}

int SceneBinding::loadParameters(lua_State* L) {
    lua::VariantConverter::push(L, lua::Userdata::check<haylen::core::SceneLoad>(L, 1).getParameters());
    return 1;
}

// Names an effect with `addEffect(name, factory, {owner})`, where `factory(options)` receives the `direction` and `color` of a change that names the effect and returns the table of the effect, which takes the fields of a custom effect.
int SceneBinding::addEffect(lua_State* L) {
    std::string name(lua::Stack::read<std::string_view>(L, 1));
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    // clang-format off
    haylen::core::Connection connection = engine.getService<haylen::core::SceneManager>().addEffect(std::move(name), [factory = listener.function, main](const haylen::core::TransitionEffect::Options& options) {
        return makeEffect(*factory, main, options);
    }, listener.lifetime);
    // clang-format on
    engine.getService<lua::ScriptPlugin>().getModule<lua::modules::SceneModule>().getEffects().add(connection);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

std::shared_ptr<haylen::core::TransitionEffect> SceneBinding::makeEffect(const lua::Owners::Function& factory, lua_State* L, const haylen::core::TransitionEffect::Options& options) {
    if (!factory.push(L)) {
        return nullptr;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, options.direction);
    lua_setfield(L, -2, "direction");
    lua::Stack::push(L, options.color);
    lua_setfield(L, -2, "color");
    lua::Runtime::protectedCall(L, 1, 1);

    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        throw std::invalid_argument("The factory of a transition effect must return the table of the effect.");
    }

    auto effect = std::make_shared<lua::core::ScriptedTransition>(L, -1);
    lua_pop(L, 1);
    return effect;
}

int SceneBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"push", &lua::Binding::native<&push>}, {"replace", &lua::Binding::native<&replace>}, {"pop", &lua::Binding::native<&pop>}, {"popTo", &lua::Binding::native<&popTo>}, {"popToRoot", &lua::Binding::native<&popToRoot>}, {"preloadAsync", &lua::Binding::native<&preloadAsync>}, {"clear", &lua::Binding::native<&clear>}, {"size", &size}, {"top", &top}, {"at", &lua::Binding::native<&at>}, {"list", &list}, {"transitioning", &transitioning}, {"loadingViewOpacity", &loadingViewOpacity}, {"state", &lua::Binding::native<&state>}, {"loadProgress", &lua::Binding::native<&sceneLoadProgress>}, {"world", &lua::Binding::native<&world>}, {"addEffect", &lua::Binding::native<&addEffect>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void SceneBinding::install(lua_State* L) {
    lua::VariantConverter::addObject<haylen::core::Scene>(&pushScene);
    EventsBinding::addPayload<haylen::core::SceneManager::SceneLoadFailed>(&pushLoadFailure);
    lua::ClassBuilder<haylen::core::SceneLoad>(L).function("progress", &lua::Binding::native<&loadProgress>).function("preloadAsync", &lua::Binding::native<&loadPreload>).property("parameters", &lua::Binding::native<&loadParameters>).install();
    lua::Binding::preload(L, "haylen.scene", &open);
}

} // namespace haylen::lua::core
