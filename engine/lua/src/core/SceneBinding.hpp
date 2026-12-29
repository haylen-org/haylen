#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LoadingView.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.scene`: the scene stack with transitions, the transition effects that scripts add by name, loading views, preloads and completion promises, and the load context that load hooks receive.
class SceneBinding final {
  public:
    static void install(lua_State* L);

    // Pushes the context that the load hook of a Lua scene receives. It is released once the scene entered or unloaded.
    static void pushLoad(lua_State* L, haylen::core::SceneLoad& load);

    // Pushes the progress of a load as `{value, message}`, which `scene.loadProgress` returns and the hooks of a loading view receive.
    static void pushProgress(lua_State* L, const haylen::core::SceneLoad::Progress& progress);

  private:
    // A change that a script describes, which lends its transition and its loading view to the service only once every option was read, right before the call that releases them. The change chains its loading, so the request stays where it was made.
    struct Request {
        haylen::scenes::ScenesClient::Change change;
        std::shared_ptr<haylen::core::TransitionEffect> effect;
        haylen::math::EasingCurve ease;
        std::shared_ptr<haylen::core::LoadingView> view;
        haylen::scenes::ScenesClient::Loading loading;
        HaylenScenesScenesLoading chained{};
    };

    // The effect of a transition that names none.
    static constexpr std::string_view kDefaultEffect = "fade";
    static constexpr std::array<std::string_view, 1> kPreloadOptions{"parameters"};
    static constexpr std::array<std::string_view, 7> kTransitionFields{"duration", "effect", "direction", "color", "ease", "blockInput", "reducedMotion"};
    static constexpr std::array<std::string_view, 13> kChangeFields{"duration", "effect", "direction", "color", "ease", "blockInput", "reducedMotion", "parameters", "loading", "loadingDelay", "minimumLoadingTime", "loadingFadeOut", "unloadBeforeLoad"};

    [[nodiscard]] static haylen::scenes::ScenesClient getClient(lua_State* L);
    static void readTransition(lua_State* L, int index, const std::optional<lua::Options>& fields, Request& request);
    static void readOptions(lua_State* L, int index, const std::optional<lua::Options>& fields, Request& request);
    // Reads the change of a push or a replace, with the scene at index 1 and its options at index 2.
    static void readChange(lua_State* L, Request& request);
    static void lend(lua_State* L, Request& request);

    static void pushScene(lua_State* L, const haylen::core::Scene& scene);
    // Pushes the table of a lent scene, or `false` for a scene that scripts did not make, and releases the lent scene.
    static void pushLent(lua_State* L, haylen::scenes::SceneClient scene);
    static void pushLoadFailure(lua_State* L, const haylen::core::SceneManager::SceneLoadFailed& failure);

    static int addEffect(lua_State* L);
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
    static int world(lua_State* L);
    static int loadProgress(lua_State* L);
    static int loadPreload(lua_State* L);
    static int loadParameters(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
