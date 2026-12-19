#include "modules/LogModule.hpp"

#include "core/LogBinding.hpp"

namespace haylen::lua::modules {

void LogModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::LogBinding::install(L);
}

} // namespace haylen::lua::modules
