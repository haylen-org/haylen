// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `101a6bfccf553a284719a6a27a8753b893835ae5137fa4a02f9833055b23f5c8`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.CurveShape`, whose object fills the table of the contract with the functions of the class.
class CurveShapeProvider {
  public:
    virtual ~CurveShapeProvider() = default;

    CurveShapeProvider(const CurveShapeProvider&) = delete;
    CurveShapeProvider& operator=(const CurveShapeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CurveShapeClient getClient() noexcept {
        return CurveShapeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CurveShapeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CurveShapeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual float evaluate(float input, const CurveShapeClient::Curve& curve) = 0;

  protected:
    CurveShapeProvider() = default;

  private:
    static HaylenResult evaluateEntry(void* self, float input, const HaylenAiCurveShapeCurve* curve, float* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CurveShapeClient::kName, "evaluate", {{curve == nullptr ? nullptr : &curve->header, HAYLEN_AI_CURVE_SHAPE_CURVE_TYPE, "haylen.ai.CurveShape.Curve"}}}, [&] {
            haylen::core::ContractChain::requireKnown(curve->header.next, static_cast<CurveShapeProvider*>(self)->getKnownChains(), CurveShapeClient::kName, "evaluate");
            *result = static_cast<CurveShapeProvider*>(self)->evaluate(input, CurveShapeClient::Curve::fromC(*curve));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAiCurveShapeTable& getTable() noexcept {
        static constexpr HaylenAiCurveShapeTable table{.evaluate = &CurveShapeProvider::evaluateEntry};
        return table;
    }
};

} // namespace haylen::ai
