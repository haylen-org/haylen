#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsProvider.hpp"

namespace haylen::core {

class LifetimesService;
class TypeRegistry;

// The provider of `haylen.core.Events` for one engine, which lets plugins hear the events of the event bus by the ids of their types and publish the events of the types they registered. A listener receives the value of the event as an object that the service `Types` reads, and keeps its callback until its owner or the engine ends.
class EventsService final : public EventsProvider {
  public:
    EventsService(EventBus& engineEvents, const TypeRegistry& engineTypes, LifetimesService& owners) noexcept : events(engineEvents), types(engineTypes), lifetimes(owners) {}

    void listen(std::uint32_t type, HaylenCallback listener, const EventsClient::ListenOptions& options) override;
    [[nodiscard]] bool emit(HaylenInstance event, std::string_view channel) override;
    void consume() override;

  private:
    [[nodiscard]] const TypeDescriptor& requireEvent(std::uint32_t type) const;

    EventBus& events;
    const TypeRegistry& types;
    LifetimesService& lifetimes;
    // The events that reach the listeners of plugins now, the innermost last, which `consume` consumes.
    std::vector<EventBus::Event*> delivering;
};

} // namespace haylen::core
