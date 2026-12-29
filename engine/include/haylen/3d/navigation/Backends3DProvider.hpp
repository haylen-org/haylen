// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `0711cb740b3cffc899d4cbd88ce9412229e8371a91801fd3cd167f08de697836`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/Backend3DClient.hpp"
#include "haylen/3d/navigation/Backends3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation3d {

// The base of an implementation of `haylen.navigation3d.Backends3D`, whose object fills the table of the contract with the functions of the class.
class Backends3DProvider {
  public:
    virtual ~Backends3DProvider() = default;

    Backends3DProvider(const Backends3DProvider&) = delete;
    Backends3DProvider& operator=(const Backends3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Backends3DClient getClient() noexcept {
        return Backends3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Backends3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Backends3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Backends3DClient getInner() const noexcept {
        return Backends3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(Backend3DClient backend, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle backend) = 0;
    [[nodiscard]] virtual Backend3DClient find(std::string_view name) = 0;

  protected:
    Backends3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Backends3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<Backend3DClient>(backend, Backends3DClient::kName, "add", "backend");
            haylen::core::ContractArguments::requireOwner(owner, Backends3DClient::kName, "add", "owner");
            *result = static_cast<Backends3DProvider*>(self)->add(Backend3DClient(backend), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle backend, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Backends3DClient::kName, "remove", {}}, [&] { static_cast<Backends3DProvider*>(self)->remove(backend); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Backends3DClient::kName, "find", {}}, [&] { *result = static_cast<Backends3DProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenNavigation3DBackends3DTable& getTable() noexcept {
        static constexpr HaylenNavigation3DBackends3DTable table{.add = &Backends3DProvider::addEntry, .remove = &Backends3DProvider::removeEntry, .find = &Backends3DProvider::findEntry};
        return table;
    }
};

} // namespace haylen::navigation3d
