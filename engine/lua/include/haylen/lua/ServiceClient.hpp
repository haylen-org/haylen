// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `b9d10405c8b0a4cddeec241d2e22532d7bc1cdd3ef5e19055d4a1f0c459351b7`.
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

    [[nodiscard]] HaylenInstance getInstance() const noexcept {
        return table->getInstance(self);
    }

  private:
    const HaylenLuaServiceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
