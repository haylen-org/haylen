// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `41c90e7bc63467f289c9b80f2dd8f64b70a335f6f3b047589f8d4c3c9963d366`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::lua {

// The client of the interface `haylen.lua.Autoload`, which calls the table of its provider. An autoload of a plugin.
class AutoloadClient final {
  public:
    static constexpr std::string_view kName = "haylen.lua.Autoload";

    AutoloadClient() = default;
    explicit AutoloadClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaAutoloadTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getModule() const noexcept {
        return haylen::core::ContractValues::fromC(table->getModule(self));
    }

  private:
    const HaylenLuaAutoloadTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
