// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `588bf681350e2398fbbe0b948a9e741a4877468532a38da60b43f6290d2b62f0`.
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

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenTestCanvasTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::test
