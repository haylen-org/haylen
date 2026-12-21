// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `2d9ed907519ff402ec376a59f4d85ee44bff636bdc9b2f22dd2ec43142153315`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTest.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::test {

// The client of the interface `haylen.test.Painter`, which calls the table of its provider. Paints strokes for the registry of painters, which a plugin implements and adds under an owner.
class PainterClient final {
  public:
    static constexpr std::string_view kName = "haylen.test.Painter";

    PainterClient() = default;
    explicit PainterClient(HaylenObject object) noexcept : table(static_cast<const HaylenTestPainterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint32_t paint(std::uint32_t strokes) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->paint(self, strokes, &result, failure.getError());
        failure.check(code, kName, "paint");
        return result;
    }

  private:
    const HaylenTestPainterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::test
