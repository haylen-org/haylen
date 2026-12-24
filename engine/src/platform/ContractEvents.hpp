#pragma once

#include <string_view>

#include "haylen/platform/Event.hpp"
#include "haylen/platform/EventQueueClient.hpp"

namespace haylen::platform {

// Turns the events of the window and of the player that the contract carries, which a runtime of a port posts and a plugin hands an embedded app, into the events of the engine.
class ContractEvents final {
  public:
    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a value that no event holds, such as a key that the engine does not know or more fingers than an event carries.
    [[nodiscard]] static Event toEvent(const EventQueueClient::Event& value);

  private:
    template <typename T> static void requireKnown(T value, std::string_view field);
};

} // namespace haylen::platform
