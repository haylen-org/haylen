#include "modules/NetModule.hpp"

#include "net/MessagePackExtensions.hpp"
#include "net/NetBinding.hpp"

namespace haylen::lua::modules {

NetModule::NetModule() : messagePackExtensions(std::make_unique<net::MessagePackExtensions>()) {}

NetModule::~NetModule() = default;

void NetModule::install(haylen::core::Engine&, lua_State* L) {
    lua::net::NetBinding::install(L);
}

// The extensions hold Lua functions and metatables, so they go while the Lua state is still open.
void NetModule::stop(haylen::core::Engine&) {
    messagePackExtensions->clear();
}

net::MessagePackExtensions& NetModule::getMessagePackExtensions() noexcept {
    return *messagePackExtensions;
}

} // namespace haylen::lua::modules
