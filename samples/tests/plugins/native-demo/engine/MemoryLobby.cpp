#include "MemoryLobby.hpp"

#include "Contract.hpp"
#include "MemoryMatchmaker.hpp"

namespace native_demo {

const HaylenNetLobbyTable MemoryLobby::kTable{&MemoryLobby::setData, &MemoryLobby::release};

HaylenNetLobbyEvent MemoryLobby::makeEvent(std::uint32_t kind) noexcept {
    HaylenNetLobbyEvent event{};
    event.header.type = HAYLEN_NET_LOBBY_EVENT_TYPE;
    event.kind = kind;
    return event;
}

void MemoryLobby::report(const HaylenNetLobbyEvent& event) const {
    callback.invoke(event.header);
}

HaylenResult MemoryLobby::setData(void* self, HaylenVariant data, HaylenError* error) noexcept {
    auto* place = static_cast<MemoryLobby*>(self);
    return Contract::guard(error, [&] { return place->matchmaker.changeData(*place, data, error); });
}

// Leaving destroys the place, so nothing runs after it.
void MemoryLobby::release(void* self) noexcept {
    auto* place = static_cast<MemoryLobby*>(self);
    place->matchmaker.leave(*place);
}

} // namespace native_demo
