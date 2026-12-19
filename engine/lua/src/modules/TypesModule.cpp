#include "modules/TypesModule.hpp"

#include "core/TypesBinding.hpp"

namespace haylen::lua::modules {

void TypesModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::TypesBinding::install(L);
}

} // namespace haylen::lua::modules
