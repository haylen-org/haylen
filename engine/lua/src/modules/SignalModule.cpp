#include "modules/SignalModule.hpp"

#include "core/SignalBinding.hpp"

namespace haylen::lua::modules {

void SignalModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::SignalBinding::install(L);
}

} // namespace haylen::lua::modules
