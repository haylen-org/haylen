// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `3ea5181092370d75ffa7b2b32b36402ece22f97d4364a3cb2746d61ede97349a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/particles/ModuleClient.hpp"
#include "haylen/3d/particles/ModulesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles3d {

// The base of an implementation of `haylen.particles3d.Modules`, whose object fills the table of the contract with the functions of the class.
class ModulesProvider {
  public:
    virtual ~ModulesProvider() = default;

    ModulesProvider(const ModulesProvider&) = delete;
    ModulesProvider& operator=(const ModulesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ModulesClient getClient() noexcept {
        return ModulesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ModulesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ModulesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view name, ModuleClient module, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle module) = 0;
    [[nodiscard]] virtual ModuleClient find(std::string_view name) = 0;

  protected:
    ModulesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModulesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::require(module, ModulesClient::kName, "add", "module");
            *result = static_cast<ModulesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ModuleClient(module), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle module, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModulesClient::kName, "remove", {}}, [&] { static_cast<ModulesProvider*>(self)->remove(module); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModulesClient::kName, "find", {}}, [&] { *result = static_cast<ModulesProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenParticles3DModulesTable& getTable() noexcept {
        static constexpr HaylenParticles3DModulesTable table{.add = &ModulesProvider::addEntry, .remove = &ModulesProvider::removeEntry, .find = &ModulesProvider::findEntry};
        return table;
    }
};

} // namespace haylen::particles3d
