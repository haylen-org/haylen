// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `7f8e97dd7c5bd3c68c3f6ed1a59214617d9516e2e618909321194ccdc4b9a56c`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::lua {

// The client of the interface `haylen.lua.Searcher`, which calls the table of its provider. A searcher of Lua modules of a plugin, which the Lua layer asks for a name that no other module takes.
class SearcherClient final {
  public:
    static constexpr std::string_view kName = "haylen.lua.Searcher";

    SearcherClient() = default;
    explicit SearcherClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaSearcherTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->find == nullptr) {
            return "the function \"find\"";
        }
        return {};
    }

    [[nodiscard]] std::string_view find(std::string_view name) const noexcept {
        return haylen::core::ContractValues::fromC(table->find(self, haylen::core::ContractValues::toC(name)));
    }

  private:
    const HaylenLuaSearcherTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
