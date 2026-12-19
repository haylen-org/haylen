#include "modules/TweenModule.hpp"

#include "core/TweenBinding.hpp"

namespace haylen::lua::modules {

void TweenModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::TweenBinding::install(L);
}

} // namespace haylen::lua::modules
