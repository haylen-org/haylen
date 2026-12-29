// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `5ef61b4fa4916571b6184fd237119df31d25650692bad38d3aee6b86e9fa52d4`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/content/TransferClient.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.Transport`, whose object fills the table of the contract with the functions of the class.
class TransportProvider {
  public:
    virtual ~TransportProvider() = default;

    TransportProvider(const TransportProvider&) = delete;
    TransportProvider& operator=(const TransportProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TransportClient getClient() noexcept {
        return TransportClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TransportProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TransportProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TransportClient getInner() const noexcept {
        return TransportClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual TransferClient fetch(const TransportClient::Request& request, HaylenCallback events) = 0;

  protected:
    TransportProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult fetchEntry(void* self, const HaylenContentTransportRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransportClient::kName, "fetch", {{request == nullptr ? nullptr : &request->header, HAYLEN_CONTENT_TRANSPORT_REQUEST_TYPE, "haylen.content.Transport.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_CONTENT_TRANSPORT_REQUEST_TYPE) {
                static_cast<TransportProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<TransportProvider*>(self)->getKnownChains(), TransportClient::kName, "fetch");
            const auto requestValue = TransportClient::Request::fromC(*request);
            handed.pass();
            *result = static_cast<TransportProvider*>(self)->fetch(requestValue, events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenContentTransportTable& getTable() noexcept {
        static constexpr HaylenContentTransportTable table{.fetch = &TransportProvider::fetchEntry};
        return table;
    }
};

} // namespace haylen::content
