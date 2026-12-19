#include "modules/EventsModule.hpp"

#include "core/EventsBinding.hpp"

namespace haylen::lua::modules {

void EventsModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::EventsBinding::install(L);
}

} // namespace haylen::lua::modules
