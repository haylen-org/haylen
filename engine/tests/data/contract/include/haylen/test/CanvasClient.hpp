// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `d5e593a6a7d487ff48201000d6bc30fc96c0b8297c52ffd4dba6a7823012172e`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTest.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::test {

// The client of the interface `haylen.test.Canvas`, which calls the table of its provider. What a commission is painted on, which the call that takes it hands over.
class CanvasClient final {
  public:
    static constexpr std::string_view kName = "haylen.test.Canvas";

    CanvasClient() = default;
    explicit CanvasClient(HaylenObject object) noexcept : table(static_cast<const HaylenTestCanvasTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenTestCanvasTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::test
