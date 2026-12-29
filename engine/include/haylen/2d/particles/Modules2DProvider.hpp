// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `ebd4fcfaabfa0ea0488a2676e541c62458133f6ebd77b3638f33780641cba6a8`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/particles/Module2DClient.hpp"
#include "haylen/2d/particles/Modules2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles2d {

// The base of an implementation of `haylen.particles2d.Modules2D`, whose object fills the table of the contract with the functions of the class.
class Modules2DProvider {
  public:
    virtual ~Modules2DProvider() = default;

    Modules2DProvider(const Modules2DProvider&) = delete;
    Modules2DProvider& operator=(const Modules2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Modules2DClient getClient() noexcept {
        return Modules2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Modules2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Modules2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Modules2DClient getInner() const noexcept {
        return Modules2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, Module2DClient module, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle module) = 0;
    [[nodiscard]] virtual Module2DClient find(std::string_view name) = 0;

  protected:
    Modules2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Modules2DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<Module2DClient>(module, Modules2DClient::kName, "add", "module");
            haylen::core::ContractArguments::requireOwner(owner, Modules2DClient::kName, "add", "owner");
            *result = static_cast<Modules2DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), Module2DClient(module), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle module, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Modules2DClient::kName, "remove", {}}, [&] { static_cast<Modules2DProvider*>(self)->remove(module); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Modules2DClient::kName, "find", {}}, [&] { *result = static_cast<Modules2DProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenParticles2DModules2DTable& getTable() noexcept {
        static constexpr HaylenParticles2DModules2DTable table{.add = &Modules2DProvider::addEntry, .remove = &Modules2DProvider::removeEntry, .find = &Modules2DProvider::findEntry};
        return table;
    }
};

} // namespace haylen::particles2d
