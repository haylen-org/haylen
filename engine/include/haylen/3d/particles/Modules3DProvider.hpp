// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `3c981dbcbf76846707d1e7c976b1b854a71174f310299297e7551aa7aee89e38`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/3d/particles/Modules3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles3d {

// The base of an implementation of `haylen.particles3d.Modules3D`, whose object fills the table of the contract with the functions of the class.
class Modules3DProvider {
  public:
    virtual ~Modules3DProvider() = default;

    Modules3DProvider(const Modules3DProvider&) = delete;
    Modules3DProvider& operator=(const Modules3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Modules3DClient getClient() noexcept {
        return Modules3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Modules3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Modules3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Modules3DClient getInner() const noexcept {
        return Modules3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, Module3DClient module, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle module) = 0;
    [[nodiscard]] virtual Module3DClient find(std::string_view name) = 0;

  protected:
    Modules3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Modules3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<Module3DClient>(module, Modules3DClient::kName, "add", "module");
            haylen::core::ContractArguments::requireOwner(owner, Modules3DClient::kName, "add", "owner");
            *result = static_cast<Modules3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), Module3DClient(module), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle module, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Modules3DClient::kName, "remove", {}}, [&] { static_cast<Modules3DProvider*>(self)->remove(module); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Modules3DClient::kName, "find", {}}, [&] { *result = static_cast<Modules3DProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenParticles3DModules3DTable& getTable() noexcept {
        static constexpr HaylenParticles3DModules3DTable table{.add = &Modules3DProvider::addEntry, .remove = &Modules3DProvider::removeEntry, .find = &Modules3DProvider::findEntry};
        return table;
    }
};

} // namespace haylen::particles3d
