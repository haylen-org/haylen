// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `3f06195fe32d87be235b2d023830e480cd683d35d2f982561b21cc0be8a83c3e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"

namespace haylen::lua {

// The base of an implementation of `haylen.lua.Module`, whose object fills the table of the contract with the functions of the class.
class ModuleProvider {
  public:
    virtual ~ModuleProvider() = default;

    ModuleProvider(const ModuleProvider&) = delete;
    ModuleProvider& operator=(const ModuleProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ModuleClient getClient() noexcept {
        return ModuleClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ModuleProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ModuleProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getSource() noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getFieldCount() noexcept = 0;
    [[nodiscard]] virtual ModuleClient::Field getField(std::uint32_t index) = 0;

  protected:
    ModuleProvider() = default;

  private:
    static HaylenString getSourceEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModuleClient::kName, "getSource", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ModuleProvider*>(self)->getSource()); });
    }

    static uint32_t getFieldCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModuleClient::kName, "getFieldCount", {}}, [&]() noexcept { return static_cast<ModuleProvider*>(self)->getFieldCount(); });
    }

    static HaylenResult getFieldEntry(void* self, uint32_t index, HaylenLuaModuleField* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModuleClient::kName, "getField", {}}, [&] { *result = ModuleClient::Field::toC(static_cast<ModuleProvider*>(self)->getField(index)); });
    }

    [[nodiscard]] static const HaylenLuaModuleTable& getTable() noexcept {
        static constexpr HaylenLuaModuleTable table{.getSource = &ModuleProvider::getSourceEntry, .getFieldCount = &ModuleProvider::getFieldCountEntry, .getField = &ModuleProvider::getFieldEntry};
        return table;
    }
};

} // namespace haylen::lua
