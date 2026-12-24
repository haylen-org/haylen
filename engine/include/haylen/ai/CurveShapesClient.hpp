// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `9527d2275416e4ec3356e7de88eaccb382bde3e7105f3144368512ea1ecd97b9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The client of the service `haylen.ai.CurveShapes`, which calls the table of its provider. The shapes of response curves that plugins add by name, which the considerations of utility selectors name as their shape.
class CurveShapesClient final {
  public:
    static constexpr std::string_view kName = "haylen.ai.CurveShapes";

    CurveShapesClient() = default;
    explicit CurveShapesClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiCurveShapesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, CurveShapeClient entry, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), entry.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle entry) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, entry, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] CurveShapeClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<CurveShapeClient>(result, kName, "find");
        return CurveShapeClient(result);
    }

  private:
    const HaylenAiCurveShapesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
