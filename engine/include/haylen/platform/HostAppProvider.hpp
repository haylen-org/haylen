// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `1046bd5bd76ac3c5876f4a70661ada392f0da46bbd7aabfa592c7591f9ae59a5`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/HostAppClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.HostApp`, whose object fills the table of the contract with the functions of the class.
class HostAppProvider {
  public:
    virtual ~HostAppProvider() = default;

    HostAppProvider(const HostAppProvider&) = delete;
    HostAppProvider& operator=(const HostAppProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] HostAppClient getClient() noexcept {
        return HostAppClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static HostAppProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<HostAppProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void send(std::string_view name, std::string_view data) = 0;
    [[nodiscard]] virtual HaylenHandle listen(HaylenCallback listener, HaylenOwner owner) = 0;
    virtual void removeListener(HaylenHandle listener) = 0;

  protected:
    HostAppProvider() = default;

  private:
    static HaylenResult sendEntry(void* self, HaylenString name, HaylenString data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HostAppClient::kName, "send", {}}, [&] { static_cast<HostAppProvider*>(self)->send(haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult listenEntry(void* self, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HostAppClient::kName, "listen", {}}, [&] { *result = static_cast<HostAppProvider*>(self)->listen(listener, owner); });
    }

    static HaylenResult removeListenerEntry(void* self, HaylenHandle listener, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HostAppClient::kName, "removeListener", {}}, [&] { static_cast<HostAppProvider*>(self)->removeListener(listener); });
    }

    [[nodiscard]] static const HaylenPlatformHostAppTable& getTable() noexcept {
        static constexpr HaylenPlatformHostAppTable table{.send = &HostAppProvider::sendEntry, .listen = &HostAppProvider::listenEntry, .removeListener = &HostAppProvider::removeListenerEntry};
        return table;
    }
};

} // namespace haylen::platform
