// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `bf5e81e2997a0b41b83361622d3ed22c5a3075752e7280af3a934bae01f2e92f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"

namespace haylen::lua {

// The client of the service `haylen.lua.Modules`, which calls the table of its provider. The Lua modules that scripts require by name besides the modules of the engine, such as `maps` of a plugin: a module of Lua source runs the first time a script requires it, and a module of objects is a table of named objects of registered types, whose properties and methods scripts reach with no binding of their own.
class ModulesClient final {
  public:
    static constexpr std::string_view kName = "haylen.lua.Modules";

    ModulesClient() = default;
    explicit ModulesClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaModulesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, ModuleClient module, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), module.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    [[nodiscard]] HaylenHandle replace(std::string_view name, ModuleClient module, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replace(self, haylen::core::ContractValues::toC(name), module.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "replace");
        return result;
    }

    void remove(HaylenHandle module) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, module, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenLuaModulesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
