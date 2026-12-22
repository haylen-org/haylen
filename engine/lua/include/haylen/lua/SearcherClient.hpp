// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `fb4f1ff02c72b6f448a854d9fe10efe4595f372de4d590fa89521c879f4f7913`.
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

    [[nodiscard]] std::string_view find(std::string_view name) const noexcept {
        return haylen::core::ContractValues::fromC(table->find(self, haylen::core::ContractValues::toC(name)));
    }

  private:
    const HaylenLuaSearcherTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
