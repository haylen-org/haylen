#include "modules/SceneModule.hpp"

#include "core/SceneBinding.hpp"

namespace haylen::lua::modules {

void SceneModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::SceneBinding::install(L);
}

void SceneModule::stop(haylen::core::Engine&) {
    effects.clear();
}

} // namespace haylen::lua::modules
