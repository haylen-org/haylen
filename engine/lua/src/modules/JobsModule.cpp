#include "modules/JobsModule.hpp"

#include "core/JobsBinding.hpp"

namespace haylen::lua::modules {

void JobsModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::JobsBinding::install(L);
}

} // namespace haylen::lua::modules
