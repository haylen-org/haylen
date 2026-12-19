#include "modules/MathModule.hpp"

#include "math/MathBinding.hpp"

namespace haylen::lua::modules {

void MathModule::install(haylen::core::Engine&, lua_State* L) {
    lua::math::MathBinding::install(L);
}

} // namespace haylen::lua::modules
