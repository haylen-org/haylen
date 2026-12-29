#include "MemoryLobby.hpp"

#include "MemoryMatchmaker.hpp"

namespace native_demo_plugin {

void MemoryLobby::report(const haylen::net::LobbyClient::Event& event) const {
    callback.invoke(haylen::net::LobbyClient::Event::toC(event).header);
}

void MemoryLobby::replaceData(const haylen::core::Variant& data) {
    matchmaker.changeData(*this, data);
}

void MemoryLobby::replaceMemberData(const haylen::core::Variant& data) {
    memberData = MemoryMatchmaker::readData(data, "The data of a member");
    matchmaker.tellMemberData(*this);
}

void MemoryLobby::removeMember(std::string_view member) {
    matchmaker.removeMember(*this, member);
}

void MemoryLobby::transferOwnership(std::string_view member) {
    matchmaker.transferOwnership(*this, member);
}

void MemoryLobby::setLocked(bool locked) {
    matchmaker.setLocked(*this, locked);
}

void MemoryLobby::end(const haylen::net::LobbyClient::Event& reason) {
    roomId.clear();
    report(reason);
}

void MemoryLobby::release() noexcept {
    matchmaker.leave(*this);
}

} // namespace native_demo_plugin
