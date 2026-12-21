#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/core/SceneManager.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.scene`: the scene stack with transitions, the transition effects that scripts add by name, loading views, preloads and completion promises, the load context that load hooks receive, the `listen` and `spawn` helpers that tie listeners and tasks to an owner, and the `Scene` base class for scenes written with `haylen.class`.
class SceneBinding final {
  public:
    static void install(lua_State* L);

    // Pushes the context that the load hook of a Lua scene receives. It is released once the scene entered or unloaded.
    static void pushLoad(lua_State* L, haylen::core::SceneLoad& load);

  private:
    // The effect of a transition that names none.
    static constexpr std::string_view kDefaultEffect = "fade";
    static constexpr std::array<std::string_view, 7> kTransitionFields{"duration", "effect", "direction", "color", "ease", "blockInput", "reducedMotion"};
    static constexpr std::array<std::string_view, 13> kChangeFields{"duration", "effect", "direction", "color", "ease", "blockInput", "reducedMotion", "parameters", "loading", "loadingDelay", "minimumLoadingTime", "loadingFadeOut", "unloadBeforeLoad"};

    [[nodiscard]] static haylen::core::SceneManager::Transition readTransition(lua_State* L, int index);
    [[nodiscard]] static haylen::core::SceneManager::Options readOptions(lua_State* L, int index);
    [[nodiscard]] static int checkOptions(lua_State* L, int index, std::span<const std::string_view> fields);
    [[nodiscard]] static haylen::core::SceneManager::Options readChange(lua_State* L);

    // Returns the completion of a change or a preload, which calls the `onComplete` of the options at index, when there are some, and settles the promise it pushes onto the stack.

    static void pushScene(lua_State* L, const haylen::core::Scene& scene);

    static int addEffect(lua_State* L);

    // Makes the effect of a factory of Lua for the options of a change, or nothing once the owner of the factory is gone.
    [[nodiscard]] static std::shared_ptr<haylen::core::TransitionEffect> makeEffect(const lua::Owners::Function& factory, lua_State* L, const haylen::core::TransitionEffect::Options& options);
    static void pushLoadFailure(lua_State* L, const haylen::core::SceneManager::SceneLoadFailed& failure);

    static int push(lua_State* L);
    static int replace(lua_State* L);
    static int pop(lua_State* L);
    static int popTo(lua_State* L);
    static int popToRoot(lua_State* L);
    static int preloadAsync(lua_State* L);
    static int clear(lua_State* L);
    static int size(lua_State* L);
    static int top(lua_State* L);
    static int at(lua_State* L);
    static int list(lua_State* L);
    static int transitioning(lua_State* L);
    static int loadingViewOpacity(lua_State* L);
    static int state(lua_State* L);
    static int sceneLoadProgress(lua_State* L);
    static int listen(lua_State* L);
    static int spawn(lua_State* L);
    static int loadProgress(lua_State* L);
    static int loadPreload(lua_State* L);
    static int loadParameters(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
