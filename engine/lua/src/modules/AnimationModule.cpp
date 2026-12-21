#include "modules/AnimationModule.hpp"

#include "animation/StateGraphBinding.hpp"

namespace haylen::lua::modules {

void AnimationModule::install(haylen::core::Engine&, lua_State* L) {
    lua::animation::StateGraphBinding::install(L);
}

} // namespace haylen::lua::modules
