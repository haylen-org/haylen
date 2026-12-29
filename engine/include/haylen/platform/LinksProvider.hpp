// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c6248eed6a6589bbb31d2119386a36cd69d9d032949d5a8902f0557c866af494`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/LinksClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Links`, whose object fills the table of the contract with the functions of the class.
class LinksProvider {
  public:
    virtual ~LinksProvider() = default;

    LinksProvider(const LinksProvider&) = delete;
    LinksProvider& operator=(const LinksProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LinksClient getClient() noexcept {
        return LinksClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LinksProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LinksProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LinksClient getInner() const noexcept {
        return LinksClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool forward(std::string_view identifier, std::string_view url) noexcept = 0;
    virtual void listen(std::string_view identifier) = 0;

  protected:
    LinksProvider() = default;

  private:
    HaylenObject inner{};

    static bool forwardEntry(void* self, HaylenString identifier, HaylenString url) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LinksClient::kName, "forward", {}}, [&]() noexcept { return static_cast<LinksProvider*>(self)->forward(haylen::core::ContractValues::fromC(identifier), haylen::core::ContractValues::fromC(url)); });
    }

    static HaylenResult listenEntry(void* self, HaylenString identifier, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LinksClient::kName, "listen", {}}, [&] { static_cast<LinksProvider*>(self)->listen(haylen::core::ContractValues::fromC(identifier)); });
    }

    [[nodiscard]] static const HaylenPlatformLinksTable& getTable() noexcept {
        static constexpr HaylenPlatformLinksTable table{.forward = &LinksProvider::forwardEntry, .listen = &LinksProvider::listenEntry};
        return table;
    }
};

} // namespace haylen::platform
