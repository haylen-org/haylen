// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `db6dc7dcead7cb5f81fb33cebd0cc46302b303adfb0cd8a499063a9b598e1f3d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::ai {

// The client of the interface `haylen.ai.CurveShape`, which calls the table of its provider. A shape of response curves that a plugin adds by name, such as a curve of steps or of a table of points, which the considerations of utility selectors name next to the shapes of the engine. The selector clamps the input and the result to the range from 0 to 1.
class CurveShapeClient final {
  public:
    // The numbers of a curve, which each shape reads as it needs.
    struct Curve {
        static constexpr std::uint64_t kType = HAYLEN_AI_CURVE_SHAPE_CURVE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.CurveShape.Curve";

        float slope{};
        float exponent{};
        float shift{};
        float offset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiCurveShapeCurve toC(const Curve& value) noexcept {
            HaylenAiCurveShapeCurve result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slope = value.slope;
            result.exponent = value.exponent;
            result.shift = value.shift;
            result.offset = value.offset;
            return result;
        }
        [[nodiscard]] static Curve fromC(const HaylenAiCurveShapeCurve& value) noexcept {
            Curve result;
            result.slope = value.slope;
            result.exponent = value.exponent;
            result.shift = value.shift;
            result.offset = value.offset;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ai.CurveShape";

    CurveShapeClient() = default;
    explicit CurveShapeClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiCurveShapeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->evaluate == nullptr) {
            return "the function \"evaluate\"";
        }
        return {};
    }

    [[nodiscard]] float evaluate(float input, const CurveShapeClient::Curve& curve) const {
        const HaylenAiCurveShapeCurve curveValue = CurveShapeClient::Curve::toC(curve);
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->evaluate(self, input, &curveValue, &result, failure.getError());
        failure.check(code, kName, "evaluate");
        return result;
    }

  private:
    const HaylenAiCurveShapeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
