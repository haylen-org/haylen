// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6ace42cc251cf79a7f380fc7239ebecec1b7753f9e98ca892b3092afcdca3a51`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/EventQueueClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.EventQueue`, whose object fills the table of the contract with the functions of the class.
class EventQueueProvider {
  public:
    virtual ~EventQueueProvider() = default;

    EventQueueProvider(const EventQueueProvider&) = delete;
    EventQueueProvider& operator=(const EventQueueProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EventQueueClient getClient() noexcept {
        return EventQueueClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EventQueueProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EventQueueProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] EventQueueClient getInner() const noexcept {
        return EventQueueClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void post(const EventQueueClient::Event& event) = 0;
    virtual void handle(const EventQueueClient::Event& event) = 0;

  protected:
    EventQueueProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult postEntry(void* self, const HaylenPlatformEventQueueEvent* event, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, EventQueueClient::kName, "post", {{event == nullptr ? nullptr : &event->header, HAYLEN_PLATFORM_EVENT_QUEUE_EVENT_TYPE, "haylen.platform.EventQueue.Event"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<EventQueueProvider*>(self)->getKnownChains(), EventQueueClient::kName, "post");
            static_cast<EventQueueProvider*>(self)->post(EventQueueClient::Event::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult handleEntry(void* self, const HaylenPlatformEventQueueEvent* event, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EventQueueClient::kName, "handle", {{event == nullptr ? nullptr : &event->header, HAYLEN_PLATFORM_EVENT_QUEUE_EVENT_TYPE, "haylen.platform.EventQueue.Event"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<EventQueueProvider*>(self)->getKnownChains(), EventQueueClient::kName, "handle");
            static_cast<EventQueueProvider*>(self)->handle(EventQueueClient::Event::fromC(*event));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformEventQueueTable& getTable() noexcept {
        static constexpr HaylenPlatformEventQueueTable table{.post = &EventQueueProvider::postEntry, .handle = &EventQueueProvider::handleEntry};
        return table;
    }
};

} // namespace haylen::platform
