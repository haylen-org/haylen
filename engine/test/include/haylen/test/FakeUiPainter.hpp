// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `43e1a04e2222ea2748904e6ebed06ef707b32eab60b3cecac4d9c090ae9be59a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/PainterProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.Painter`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiPainter final : public haylen::ui::PainterProvider {
  public:
    struct Answers {
        std::function<void(haylen::math::Rect2D bounds, float radius, haylen::math::Color color)> fillRect;
        std::function<void(haylen::math::Rect2D bounds, float radius, float width, haylen::math::Color color)> strokeRect;
        std::function<void(haylen::math::Vec2 center, float radius, haylen::math::Color color)> fillCircle;
        std::function<void(haylen::math::Vec2 from, haylen::math::Vec2 to, float width, haylen::math::Color color)> drawLine;
        std::function<void(haylen::math::Rect2D bounds, std::string_view text, haylen::math::Color color)> drawText;
        std::function<void(std::string_view path, haylen::math::Rect2D bounds, haylen::math::Color tint)> drawImage;
        std::function<void(haylen::math::Rect2D bounds, float radius)> pushClip;
        std::function<void()> popClip;
        std::function<void(std::string_view part, haylen::math::Rect2D bounds)> drawBox;
        std::function<haylen::math::Color(std::string_view part)> getTextColor;
        std::function<haylen::math::Color(std::string_view part, std::string_view property)> getStyleColor;
        std::function<float(std::string_view part, std::string_view property)> getStyleNumber;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void fillRect(haylen::math::Rect2D bounds, float radius, haylen::math::Color color) noexcept override {
        calls.emplace_back("fillRect");
        if (answers.fillRect) {
            answers.fillRect(bounds, radius, color);
        }
    }

    void strokeRect(haylen::math::Rect2D bounds, float radius, float width, haylen::math::Color color) noexcept override {
        calls.emplace_back("strokeRect");
        if (answers.strokeRect) {
            answers.strokeRect(bounds, radius, width, color);
        }
    }

    void fillCircle(haylen::math::Vec2 center, float radius, haylen::math::Color color) noexcept override {
        calls.emplace_back("fillCircle");
        if (answers.fillCircle) {
            answers.fillCircle(center, radius, color);
        }
    }

    void drawLine(haylen::math::Vec2 from, haylen::math::Vec2 to, float width, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawLine");
        if (answers.drawLine) {
            answers.drawLine(from, to, width, color);
        }
    }

    void drawText(haylen::math::Rect2D bounds, std::string_view text, haylen::math::Color color) override {
        calls.emplace_back("drawText");
        if (answers.drawText) {
            answers.drawText(bounds, text, color);
        }
    }

    void drawImage(std::string_view path, haylen::math::Rect2D bounds, haylen::math::Color tint) override {
        calls.emplace_back("drawImage");
        if (answers.drawImage) {
            answers.drawImage(path, bounds, tint);
        }
    }

    void pushClip(haylen::math::Rect2D bounds, float radius) noexcept override {
        calls.emplace_back("pushClip");
        if (answers.pushClip) {
            answers.pushClip(bounds, radius);
        }
    }

    void popClip() override {
        calls.emplace_back("popClip");
        if (answers.popClip) {
            answers.popClip();
        }
    }

    void drawBox(std::string_view part, haylen::math::Rect2D bounds) override {
        calls.emplace_back("drawBox");
        if (answers.drawBox) {
            answers.drawBox(part, bounds);
        }
    }

    [[nodiscard]] haylen::math::Color getTextColor(std::string_view part) override {
        calls.emplace_back("getTextColor");
        if (answers.getTextColor) {
            return answers.getTextColor(part);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Color getStyleColor(std::string_view part, std::string_view property) override {
        calls.emplace_back("getStyleColor");
        if (answers.getStyleColor) {
            return answers.getStyleColor(part, property);
        }
        return {};
    }

    [[nodiscard]] float getStyleNumber(std::string_view part, std::string_view property) override {
        calls.emplace_back("getStyleNumber");
        if (answers.getStyleNumber) {
            return answers.getStyleNumber(part, property);
        }
        return {};
    }
};

} // namespace haylen::test
