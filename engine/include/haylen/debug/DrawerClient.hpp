// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `a77e59f2b5627a7a29cd6d8a4cc8a33f7a1fde1dfe7763daffe5a51b05963ba9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/DebugDrawClient.hpp"

namespace haylen::debug {

// The client of the interface `haylen.debug.Drawer`, which calls the table of its provider. A part of a debug drawing, such as the shapes of the physics worlds, which draws while its drawing is on.
class DrawerClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.Drawer";

    DrawerClient() = default;
    explicit DrawerClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugDrawerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->draw == nullptr) {
            return "the function \"draw\"";
        }
        return {};
    }

    void draw(DebugDrawClient target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->draw(self, target.getObject(), failure.getError());
        failure.check(code, kName, "draw");
    }

  private:
    const HaylenDebugDrawerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
