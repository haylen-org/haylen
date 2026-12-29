// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `c609a9a48a16a026403b6359ff5fb8a117c6372848cc291d1eed02f685892a33`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/PeersClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Peers`, whose object fills the table of the contract with the functions of the class.
class PeersProvider {
  public:
    virtual ~PeersProvider() = default;

    PeersProvider(const PeersProvider&) = delete;
    PeersProvider& operator=(const PeersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PeersClient getClient() noexcept {
        return PeersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PeersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PeersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PeersClient getInner() const noexcept {
        return PeersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, PeerClient peer, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle peer) = 0;
    [[nodiscard]] virtual PeerClient find(std::string_view name) = 0;

  protected:
    PeersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject peer, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PeerClient>(peer, PeersClient::kName, "add", "peer");
            haylen::core::ContractArguments::requireOwner(owner, PeersClient::kName, "add", "owner");
            *result = static_cast<PeersProvider*>(self)->add(haylen::core::ContractValues::fromC(name), PeerClient(peer), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle peer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeersClient::kName, "remove", {}}, [&] { static_cast<PeersProvider*>(self)->remove(peer); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeersClient::kName, "find", {}}, [&] { *result = static_cast<PeersProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenNetPeersTable& getTable() noexcept {
        static constexpr HaylenNetPeersTable table{.add = &PeersProvider::addEntry, .remove = &PeersProvider::removeEntry, .find = &PeersProvider::findEntry};
        return table;
    }
};

} // namespace haylen::net
