#include "modules/EmbeddedModule.hpp"

#include "platform/EmbeddedRuntimeBinding.hpp"

namespace haylen::lua::modules {

void EmbeddedModule::install(haylen::core::Engine&, lua_State* L) {
    lua::platform::EmbeddedRuntimeBinding::install(L);
}

} // namespace haylen::lua::modules
