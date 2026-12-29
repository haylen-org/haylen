// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `0ae91c853de22c56301f0d0e8061405c27d4faaaa2ae7dadba26342fbd15774c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/navigation/Backend2DClient.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

// The base of an implementation of `haylen.navigation2d.Backends2D`, whose object fills the table of the contract with the functions of the class.
class Backends2DProvider {
  public:
    virtual ~Backends2DProvider() = default;

    Backends2DProvider(const Backends2DProvider&) = delete;
    Backends2DProvider& operator=(const Backends2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Backends2DClient getClient() noexcept {
        return Backends2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Backends2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Backends2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Backends2DClient getInner() const noexcept {
        return Backends2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(Backend2DClient backend, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle backend) = 0;
    [[nodiscard]] virtual Backend2DClient find(std::string_view name) = 0;

  protected:
    Backends2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Backends2DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<Backend2DClient>(backend, Backends2DClient::kName, "add", "backend");
            haylen::core::ContractArguments::requireOwner(owner, Backends2DClient::kName, "add", "owner");
            *result = static_cast<Backends2DProvider*>(self)->add(Backend2DClient(backend), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle backend, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Backends2DClient::kName, "remove", {}}, [&] { static_cast<Backends2DProvider*>(self)->remove(backend); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Backends2DClient::kName, "find", {}}, [&] { *result = static_cast<Backends2DProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenNavigation2DBackends2DTable& getTable() noexcept {
        static constexpr HaylenNavigation2DBackends2DTable table{.add = &Backends2DProvider::addEntry, .remove = &Backends2DProvider::removeEntry, .find = &Backends2DProvider::findEntry};
        return table;
    }
};

} // namespace haylen::navigation2d
