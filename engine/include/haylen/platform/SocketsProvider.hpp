// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9b6adc9e66aa4db8c6f2df43405f592ddc39096f50b7b3ee4e3fbb308913840c`.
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
#include "haylen/platform/SocketConnectionClient.hpp"
#include "haylen/platform/SocketsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Sockets`, whose object fills the table of the contract with the functions of the class.
class SocketsProvider {
  public:
    virtual ~SocketsProvider() = default;

    SocketsProvider(const SocketsProvider&) = delete;
    SocketsProvider& operator=(const SocketsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SocketsClient getClient() noexcept {
        return SocketsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SocketsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SocketsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SocketsClient getInner() const noexcept {
        return SocketsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual SocketConnectionClient connect(std::string_view host, std::int32_t port, const SocketsClient::Options& options, HaylenCallback events) = 0;

  protected:
    SocketsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult connectEntry(void* self, HaylenString host, int32_t port, const HaylenPlatformSocketsOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketsClient::kName, "connect", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_SOCKETS_OPTIONS_TYPE, "haylen.platform.Sockets.Options"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_PLATFORM_SOCKETS_OPTIONS_TYPE) {
                static_cast<SocketsProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SocketsProvider*>(self)->getKnownChains(), SocketsClient::kName, "connect");
            const auto optionsValue = SocketsClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<SocketsProvider*>(self)->connect(haylen::core::ContractValues::fromC(host), port, optionsValue, events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformSocketsTable& getTable() noexcept {
        static constexpr HaylenPlatformSocketsTable table{.connect = &SocketsProvider::connectEntry};
        return table;
    }
};

} // namespace haylen::platform
