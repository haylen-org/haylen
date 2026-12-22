#include "modules/AnimationModule.hpp"

#include <memory>

#include "animation/StateGraphBinding.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void AnimationModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::animation::StateGraphBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::animation::StateGraph>>("stateGraph", [](lua_State* state, const std::shared_ptr<haylen::animation::StateGraph>& graph) {
        lua::Userdata::emplace<haylen::animation::StateGraph>(state, graph);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
