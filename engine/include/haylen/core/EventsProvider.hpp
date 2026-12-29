// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `40dd98520fa1ce0c58e95014ef41969f8b7e0f7ac1f4c943b28621a39fe44e2f`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventsClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Events`, whose object fills the table of the contract with the functions of the class.
class EventsProvider {
  public:
    virtual ~EventsProvider() = default;

    EventsProvider(const EventsProvider&) = delete;
    EventsProvider& operator=(const EventsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EventsClient getClient() noexcept {
        return EventsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EventsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EventsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] EventsClient getInner() const noexcept {
        return EventsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void listen(std::uint32_t type, HaylenCallback listener, const EventsClient::ListenOptions& options) = 0;
    [[nodiscard]] virtual bool emit(HaylenInstance event, std::string_view channel) = 0;
    virtual void consume() = 0;

  protected:
    EventsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult listenEntry(void* self, uint32_t type, HaylenCallback listener, const HaylenCoreEventsListenOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, EventsClient::kName, "listen", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE, "haylen.core.Events.ListenOptions"}}}, [&]() noexcept {
            core::ContractArguments::release(listener);
            if (options != nullptr && options->header.type == HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE) {
                static_cast<EventsProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            core::ContractChain::requireKnown(options->header.next, static_cast<EventsProvider*>(self)->getKnownChains(), EventsClient::kName, "listen");
            core::ContractArguments::requireOwner(options->owner, EventsClient::kName, "listen", "options.owner");
            const auto optionsValue = EventsClient::ListenOptions::fromC(*options);
            handed.pass();
            static_cast<EventsProvider*>(self)->listen(type, listener, optionsValue);
        });
        // clang-format on
    }

    static HaylenResult emitEntry(void* self, HaylenInstance event, HaylenString channel, bool* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, EventsClient::kName, "emit", {}}, [&] { *result = static_cast<EventsProvider*>(self)->emit(event, core::ContractValues::fromC(channel)); });
    }

    static HaylenResult consumeEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, EventsClient::kName, "consume", {}}, [&] { static_cast<EventsProvider*>(self)->consume(); });
    }

    [[nodiscard]] static const HaylenCoreEventsTable& getTable() noexcept {
        static constexpr HaylenCoreEventsTable table{.listen = &EventsProvider::listenEntry, .emit = &EventsProvider::emitEntry, .consume = &EventsProvider::consumeEntry};
        return table;
    }
};

} // namespace haylen::core
