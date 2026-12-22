// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `ff22f61ab35387fd8699e06bdb14ba5fbb8b3e04808998418451c27a21fa8f8f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/DebugDrawProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.debug.DebugDraw`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugDebugDraw final : public haylen::debug::DebugDrawProvider {
  public:
    struct Answers {
        std::function<haylen::debug::DrawingDestination()> getDestination;
        std::function<float()> getUnitSize;
        std::function<void(haylen::math::Vec3 from, haylen::math::Vec3 to, float thickness, haylen::math::Color color)> drawLine;
        std::function<void(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color)> drawPolyline;
        std::function<void(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color)> drawOutline;
        std::function<void(haylen::math::Vec3 center, float radius, haylen::math::Color color)> drawCircle;
        std::function<void(haylen::math::Vec3 center, float radius, float thickness, haylen::math::Color color)> drawRing;
        std::function<void(haylen::math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, haylen::math::Color color)> drawArc;
        std::function<void(haylen::math::Vec3 position, std::string_view text, float size, haylen::math::Color color)> drawText;
        std::function<void(bool enabled)> setDepthTest;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::debug::DrawingDestination getDestination() noexcept override {
        calls.emplace_back("getDestination");
        if (answers.getDestination) {
            return answers.getDestination();
        }
        return {};
    }

    [[nodiscard]] float getUnitSize() noexcept override {
        calls.emplace_back("getUnitSize");
        if (answers.getUnitSize) {
            return answers.getUnitSize();
        }
        return {};
    }

    void drawLine(haylen::math::Vec3 from, haylen::math::Vec3 to, float thickness, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawLine");
        if (answers.drawLine) {
            answers.drawLine(from, to, thickness, color);
        }
    }

    void drawPolyline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawPolyline");
        if (answers.drawPolyline) {
            answers.drawPolyline(points, thickness, color);
        }
    }

    void drawOutline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawOutline");
        if (answers.drawOutline) {
            answers.drawOutline(points, thickness, color);
        }
    }

    void drawCircle(haylen::math::Vec3 center, float radius, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawCircle");
        if (answers.drawCircle) {
            answers.drawCircle(center, radius, color);
        }
    }

    void drawRing(haylen::math::Vec3 center, float radius, float thickness, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawRing");
        if (answers.drawRing) {
            answers.drawRing(center, radius, thickness, color);
        }
    }

    void drawArc(haylen::math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawArc");
        if (answers.drawArc) {
            answers.drawArc(center, radius, thickness, startAngle, endAngle, color);
        }
    }

    void drawText(haylen::math::Vec3 position, std::string_view text, float size, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawText");
        if (answers.drawText) {
            answers.drawText(position, text, size, color);
        }
    }

    void setDepthTest(bool enabled) noexcept override {
        calls.emplace_back("setDepthTest");
        if (answers.setDepthTest) {
            answers.setDepthTest(enabled);
        }
    }
};

} // namespace haylen::test
