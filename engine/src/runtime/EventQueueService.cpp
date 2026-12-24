#include "runtime/EventQueueService.hpp"

#include "platform/ContractEvents.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform {

void EventQueueService::post(const EventQueueClient::Event& event) {
    Player::postEvent(ContractEvents::toEvent(event));
}

void EventQueueService::handle(const EventQueueClient::Event& event) {
    Player::handleEvent(ContractEvents::toEvent(event));
}

} // namespace haylen::platform
