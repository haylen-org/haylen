// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `18a0441f494255de69a8744bd3459a637e5d65562ecbb8e6eeaebd703941fcf1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WebTransports`, whose object fills the table of the contract with the functions of the class.
class WebTransportsProvider {
  public:
    virtual ~WebTransportsProvider() = default;

    WebTransportsProvider(const WebTransportsProvider&) = delete;
    WebTransportsProvider& operator=(const WebTransportsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WebTransportsClient getClient() noexcept {
        return WebTransportsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WebTransportsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WebTransportsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] WebTransportsClient getInner() const noexcept {
        return WebTransportsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual WebTransportConnectionClient open(const WebTransportsClient::Request& request, HaylenCallback events) = 0;

  protected:
    WebTransportsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, const HaylenPlatformWebTransportsRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportsClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WEB_TRANSPORTS_REQUEST_TYPE, "haylen.platform.WebTransports.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_PLATFORM_WEB_TRANSPORTS_REQUEST_TYPE) {
                static_cast<WebTransportsProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WebTransportsProvider*>(self)->getKnownChains(), WebTransportsClient::kName, "open");
            const auto requestValue = WebTransportsClient::Request::fromC(*request);
            handed.pass();
            *result = static_cast<WebTransportsProvider*>(self)->open(requestValue, events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformWebTransportsTable& getTable() noexcept {
        static constexpr HaylenPlatformWebTransportsTable table{.open = &WebTransportsProvider::openEntry};
        return table;
    }
};

} // namespace haylen::platform
