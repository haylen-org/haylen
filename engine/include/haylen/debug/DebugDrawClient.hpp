// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `369b118155b4df62beddf4ea0d7e7d9783b5af9e8ecf7fed40aaa883ae11c6c6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::debug {

// The client of the interface `haylen.debug.DebugDraw`, which calls the table of its provider. Where a debug drawing draws, which knows no dimension: the canvas or view that is open, in its own coordinates, where a renderer of 2D reads `x` and `y` and a renderer of 3D reads every axis. Each renderer implements it for what it draws into, and the drawings hand it to every drawer of a drawing that is on.
class DebugDrawClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.DebugDraw";

    DebugDrawClient() = default;
    explicit DebugDrawClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugDebugDrawTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] DrawingDestination getDestination() const noexcept {
        return static_cast<DrawingDestination>(table->getDestination(self));
    }

    [[nodiscard]] float getUnitSize() const noexcept {
        return table->getUnitSize(self);
    }

    void drawLine(haylen::math::Vec3 from, haylen::math::Vec3 to, float thickness, haylen::math::Color color) const noexcept {
        table->drawLine(self, haylen::core::ContractValues::toC(from), haylen::core::ContractValues::toC(to), thickness, haylen::core::ContractValues::toC(color));
    }

    void drawPolyline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) const noexcept {
        table->drawPolyline(self, points.data(), points.size(), thickness, haylen::core::ContractValues::toC(color));
    }

    void drawOutline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) const noexcept {
        table->drawOutline(self, points.data(), points.size(), thickness, haylen::core::ContractValues::toC(color));
    }

    void drawCircle(haylen::math::Vec3 center, float radius, haylen::math::Color color) const noexcept {
        table->drawCircle(self, haylen::core::ContractValues::toC(center), radius, haylen::core::ContractValues::toC(color));
    }

    void drawRing(haylen::math::Vec3 center, float radius, float thickness, haylen::math::Color color) const noexcept {
        table->drawRing(self, haylen::core::ContractValues::toC(center), radius, thickness, haylen::core::ContractValues::toC(color));
    }

    void drawArc(haylen::math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, haylen::math::Color color) const noexcept {
        table->drawArc(self, haylen::core::ContractValues::toC(center), radius, thickness, startAngle, endAngle, haylen::core::ContractValues::toC(color));
    }

    void drawText(haylen::math::Vec3 position, std::string_view text, float size, haylen::math::Color color) const noexcept {
        table->drawText(self, haylen::core::ContractValues::toC(position), haylen::core::ContractValues::toC(text), size, haylen::core::ContractValues::toC(color));
    }

    void setDepthTest(bool enabled) const noexcept {
        table->setDepthTest(self, enabled);
    }

  private:
    const HaylenDebugDebugDrawTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
