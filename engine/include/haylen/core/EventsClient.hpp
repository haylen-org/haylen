// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `e403cc8420fa44a212035a0bdd60e669a62b22ec0de82c0ca5314c933497db0e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Events`, which calls the table of its provider. The event bus of the engine: plugins hear the events of the engine, of other plugins and of the app by the ids of their types, with owners and priorities, and publish the events of their own types. One listener that fails keeps no other from hearing the event.
class EventsClient final {
  public:
    // An event that reaches a listener, valid while the listener runs.
    struct Delivery {
        static constexpr std::uint64_t kType = HAYLEN_CORE_EVENTS_DELIVERY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Events.Delivery";

        HaylenInstance event{};
        std::string_view channel{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEventsDelivery toC(const Delivery& value) noexcept {
            HaylenCoreEventsDelivery result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.event = value.event;
            result.channel = core::ContractValues::toC(value.channel);
            return result;
        }
        [[nodiscard]] static Delivery fromC(const HaylenCoreEventsDelivery& value) noexcept {
            Delivery result;
            result.event = value.event;
            result.channel = core::ContractValues::fromC(value.channel);
            result.next = value.header.next;
            return result;
        }
    };

    // How a listener hears an event.
    struct ListenOptions {
        static constexpr std::uint64_t kType = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Events.ListenOptions";

        HaylenOwner owner{};
        std::int32_t priority{};
        std::string_view channel{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEventsListenOptions toC(const ListenOptions& value) noexcept {
            HaylenCoreEventsListenOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.priority = value.priority;
            result.channel = core::ContractValues::toC(value.channel);
            return result;
        }
        [[nodiscard]] static ListenOptions fromC(const HaylenCoreEventsListenOptions& value) noexcept {
            ListenOptions result;
            result.owner = value.owner;
            result.priority = value.priority;
            result.channel = core::ContractValues::fromC(value.channel);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Events";

    EventsClient() = default;
    explicit EventsClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreEventsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void listen(std::uint32_t type, HaylenCallback listener, const EventsClient::ListenOptions& options) const {
        const HaylenCoreEventsListenOptions optionsValue = EventsClient::ListenOptions::toC(options);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, type, listener, &optionsValue, failure.getError());
        failure.check(code, kName, "listen");
    }

    [[nodiscard]] bool emit(HaylenInstance event, std::string_view channel) const {
        bool result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->emit(self, event, core::ContractValues::toC(channel), &result, failure.getError());
        failure.check(code, kName, "emit");
        return result;
    }

    void consume() const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->consume(self, failure.getError());
        failure.check(code, kName, "consume");
    }

  private:
    const HaylenCoreEventsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
