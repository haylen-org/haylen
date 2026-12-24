#include "MemoryLobby.hpp"

#include "MemoryMatchmaker.hpp"

namespace native_demo_plugin {

void MemoryLobby::report(const haylen::net::LobbyClient::Event& event) const {
    callback.invoke(haylen::net::LobbyClient::Event::toC(event).header);
}

void MemoryLobby::setData(const haylen::core::Variant& data) {
    matchmaker.changeData(*this, data);
}

void MemoryLobby::release() noexcept {
    matchmaker.leave(*this);
}

} // namespace native_demo_plugin
