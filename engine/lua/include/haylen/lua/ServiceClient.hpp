// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `17e3bd58e0a5a313b3c7b16dd0a6453dbfa5a7a4802f8028644186a297864f03`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::lua {

// The client of the interface `haylen.lua.Service`, which calls the table of its provider. A service that a plugin publishes for scripts.
class ServiceClient final {
  public:
    static constexpr std::string_view kName = "haylen.lua.Service";

    ServiceClient() = default;
    explicit ServiceClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaServiceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getInstance == nullptr) {
            return "the function \"getInstance\"";
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance() const noexcept {
        return table->getInstance(self);
    }

  private:
    const HaylenLuaServiceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
