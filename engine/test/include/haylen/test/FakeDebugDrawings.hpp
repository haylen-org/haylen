// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `9cc31a6b58fa0ec0ad83698ded3631e55c9a6bcfb87b0c29a9510de0b3765ee2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/DrawingsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.Drawings`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugDrawings final : public haylen::debug::DrawingsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::debug::DrawerClient drawer, HaylenOwner owner)> add;
        std::function<void(HaylenHandle drawer)> remove;
        std::function<void(std::string_view name)> enable;
        std::function<void(std::string_view name)> disable;
        std::function<bool(std::string_view name)> isEnabled;
        std::function<void()> toggle;
        std::function<void(haylen::debug::DebugDrawClient target)> draw;
        std::function<void(haylen::math::Vec2 position, std::string_view text, float size, haylen::math::Color color)> drawLabel;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::debug::DrawerClient drawer, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, drawer, owner);
        }
        return {};
    }

    void remove(HaylenHandle drawer) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(drawer);
        }
    }

    void enable(std::string_view name) noexcept override {
        calls.emplace_back("enable");
        if (answers.enable) {
            answers.enable(name);
        }
    }

    void disable(std::string_view name) noexcept override {
        calls.emplace_back("disable");
        if (answers.disable) {
            answers.disable(name);
        }
    }

    [[nodiscard]] bool isEnabled(std::string_view name) noexcept override {
        calls.emplace_back("isEnabled");
        if (answers.isEnabled) {
            return answers.isEnabled(name);
        }
        return {};
    }

    void toggle() noexcept override {
        calls.emplace_back("toggle");
        if (answers.toggle) {
            answers.toggle();
        }
    }

    void draw(haylen::debug::DebugDrawClient target) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(target);
        }
    }

    void drawLabel(haylen::math::Vec2 position, std::string_view text, float size, haylen::math::Color color) noexcept override {
        calls.emplace_back("drawLabel");
        if (answers.drawLabel) {
            answers.drawLabel(position, text, size, color);
        }
    }
};

} // namespace haylen::test
