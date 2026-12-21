// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `e0a66be6097a4fa402d4d54cbf6a6f128c484b4bb5b0bc909a72aa6683112e94`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::lua {

// The client of the interface `haylen.lua.Module`, which calls the table of its provider. A Lua module of a plugin, which the Lua layer builds the first time a script requires it.
class ModuleClient final {
  public:
    // A named object of a module of objects.
    struct Field {
        std::string_view name{};
        HaylenInstance object{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLuaModuleField toC(const Field& value) noexcept {
            HaylenLuaModuleField result{};
            result.header.type = HAYLEN_LUA_MODULE_FIELD_TYPE;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.object = value.object;
            return result;
        }
        [[nodiscard]] static Field fromC(const HaylenLuaModuleField& value) noexcept {
            Field result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.object = value.object;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.lua.Module";

    ModuleClient() = default;
    explicit ModuleClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaModuleTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getSource() const noexcept {
        return haylen::core::ContractValues::fromC(table->getSource(self));
    }

    [[nodiscard]] std::uint32_t getFieldCount() const noexcept {
        return table->getFieldCount(self);
    }

    [[nodiscard]] ModuleClient::Field getField(std::uint32_t index) const {
        HaylenLuaModuleField result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getField(self, index, &result, failure.getError());
        failure.check(code, kName, "getField");
        return ModuleClient::Field::fromC(result);
    }

  private:
    const HaylenLuaModuleTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
