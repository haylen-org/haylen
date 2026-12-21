// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `726e8ee91aef04695f6b860dcd8137cb4994150e471d398d609ac824c68d9ecf`.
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool forward(std::string_view identifier, std::string_view url) noexcept = 0;
    virtual void listen(std::string_view identifier) = 0;

  protected:
    LinksProvider() = default;

  private:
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
