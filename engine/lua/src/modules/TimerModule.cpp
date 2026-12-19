#include "modules/TimerModule.hpp"

#include "core/TimerBinding.hpp"

namespace haylen::lua::modules {

void TimerModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::TimerBinding::install(L);
}

} // namespace haylen::lua::modules
