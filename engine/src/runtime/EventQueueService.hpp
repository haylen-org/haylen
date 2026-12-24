#pragma once

#include "haylen/platform/EventQueueProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.EventQueue`, which hands the player the events that a runtime of a port posts through the contract, while the runtimes of the engine hand the player their events directly.
class EventQueueService final : public EventQueueProvider {
  public:
    void post(const EventQueueClient::Event& event) override;
    void handle(const EventQueueClient::Event& event) override;
};

} // namespace haylen::platform
