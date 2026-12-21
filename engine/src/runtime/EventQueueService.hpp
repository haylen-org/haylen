#pragma once

#include <string_view>

#include "haylen/platform/Event.hpp"
#include "haylen/platform/EventQueueProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.EventQueue`, which hands the player the events that a runtime of a port posts through the contract, while the runtimes of the engine hand the player their events directly.
class EventQueueService final : public EventQueueProvider {
  public:
    void post(const EventQueueClient::Event& event) override;
    void handle(const EventQueueClient::Event& event) override;

    // The event of the contract as the event of the engine. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a value that no event holds, such as a key that the engine does not know or more fingers than an event carries.
    [[nodiscard]] static Event fromContract(const EventQueueClient::Event& value);

  private:
    template <typename T> static void requireKnown(T value, std::string_view field);
};

} // namespace haylen::platform
