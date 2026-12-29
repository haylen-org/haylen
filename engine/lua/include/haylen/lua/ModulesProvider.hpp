// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `4ef9061236293f0aeef74d6c7f59d6c9c920c1bc093ced40a62bd7babadc0e5d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModulesClient.hpp"

namespace haylen::lua {

// The base of an implementation of `haylen.lua.Modules`, whose object fills the table of the contract with the functions of the class.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ModulesClient getInner() const noexcept {
        return ModulesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, ModuleClient module, HaylenOwner owner) = 0;
    virtual HaylenHandle replace(std::string_view name, ModuleClient module, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle module) = 0;

  protected:
    ModulesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModulesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ModuleClient>(module, ModulesClient::kName, "add", "module");
            haylen::core::ContractArguments::requireOwner(owner, ModulesClient::kName, "add", "owner");
            *result = static_cast<ModulesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ModuleClient(module), owner);
        });
        // clang-format on
    }

    static HaylenResult replaceEntry(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModulesClient::kName, "replace", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ModuleClient>(module, ModulesClient::kName, "replace", "module");
            haylen::core::ContractArguments::requireOwner(owner, ModulesClient::kName, "replace", "owner");
            *result = static_cast<ModulesProvider*>(self)->replace(haylen::core::ContractValues::fromC(name), ModuleClient(module), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle module, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModulesClient::kName, "remove", {}}, [&] { static_cast<ModulesProvider*>(self)->remove(module); });
    }

    [[nodiscard]] static const HaylenLuaModulesTable& getTable() noexcept {
        static constexpr HaylenLuaModulesTable table{.add = &ModulesProvider::addEntry, .replace = &ModulesProvider::replaceEntry, .remove = &ModulesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::lua
