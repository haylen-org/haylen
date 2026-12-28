#include "core/kernel/EventsService.hpp"

#include <format>
#include <memory>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/HeldCallback.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::core {

void EventsService::listen(std::uint32_t type, HaylenCallback listener, const EventsClient::ListenOptions& options) {
    // The service holds the callback before anything can fail, so a refused listener is released too.
    ContractCallback callback(listener);
    if (!callback.isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A listener of events needs a callback.");
    }

    const TypeDescriptor& event = requireEvent(type);
    if (event.getOrigin() == TypeDescriptor::Origin::Script) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The event \"{}\" is an event of the scripts of the app, which only scripts hear.", event.getEventName()));
    }

    const Lifetime owner = lifetimes.toLifetime(options.owner);
    const auto held = std::make_shared<HeldCallback>(owner, std::move(callback));
    // clang-format off
    events.on(event, [this, held](EventBus::Event& delivered) {
        const EventsClient::Delivery delivery{.event = {.type = delivered.getType().getId(), .pointer = const_cast<void*>(delivered.getValue())}, .channel = delivered.getChannel(), .next = nullptr};
        const HaylenCoreEventsDelivery form = EventsClient::Delivery::toC(delivery);
        delivering.push_back(&delivered);
        try {
            held->invoke(form.header);
        } catch (...) {
            delivering.pop_back();
            throw;
        }

        delivering.pop_back();
    }, {.channel = std::string(options.channel), .priority = options.priority, .once = false, .owner = owner, .filter = {}});
    // clang-format on
}

// A plugin publishes only the events of the types it registered, since the engine and the scripts publish theirs with values that only they make.
bool EventsService::emit(HaylenInstance event, std::string_view channel) {
    if (event.pointer == nullptr) {
        throw ContractError(HAYLEN_RESULT_INVALID, "An event needs its value.");
    }

    const TypeDescriptor& type = requireEvent(event.type);
    if (type.getType() != nullptr || type.getOrigin() != TypeDescriptor::Origin::Native) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The event \"{}\" belongs to the engine or to the app, and a plugin publishes only the events of the types it registered.", type.getEventName()));
    }

    return events.emit(type, event.pointer, channel);
}

void EventsService::consume() {
    if (delivering.empty()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "No event reaches a listener now. Consume an event from the listener that hears it.");
    }

    delivering.back()->consume();
}

const TypeDescriptor& EventsService::requireEvent(std::uint32_t type) const {
    if (type >= types.size() || types.at(type).getCategory() != TypeDescriptor::Category::Event) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The type with the id {} is no registered event.", type));
    }

    return types.at(type);
}

} // namespace haylen::core
