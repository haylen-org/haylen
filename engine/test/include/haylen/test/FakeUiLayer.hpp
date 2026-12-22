// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `bc4ee7a8ac340d4d3e5b3e36ea9aa2a26a7d40aa1fd0ec1436796be484438d76`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/LayerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.Layer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiLayer final : public haylen::ui::LayerProvider {
  public:
    struct Answers {
        std::function<bool(haylen::math::Vec2 point)> hitTest;
        std::function<bool(const haylen::ui::LayerClient::Pointer& event)> handlePointer;
        std::function<bool(const haylen::ui::LayerClient::Key& event)> handleKey;
        std::function<bool(const haylen::ui::LayerClient::Action& event)> handleAction;
        std::function<void(haylen::ui::PainterClient painter)> draw;
        std::function<bool()> isAnimating;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool hitTest(haylen::math::Vec2 point) noexcept override {
        calls.emplace_back("hitTest");
        if (answers.hitTest) {
            return answers.hitTest(point);
        }
        return {};
    }

    [[nodiscard]] bool handlePointer(const haylen::ui::LayerClient::Pointer& event) override {
        calls.emplace_back("handlePointer");
        if (answers.handlePointer) {
            return answers.handlePointer(event);
        }
        return {};
    }

    [[nodiscard]] bool handleKey(const haylen::ui::LayerClient::Key& event) override {
        calls.emplace_back("handleKey");
        if (answers.handleKey) {
            return answers.handleKey(event);
        }
        return {};
    }

    [[nodiscard]] bool handleAction(const haylen::ui::LayerClient::Action& event) override {
        calls.emplace_back("handleAction");
        if (answers.handleAction) {
            return answers.handleAction(event);
        }
        return {};
    }

    void draw(haylen::ui::PainterClient painter) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(painter);
        }
    }

    [[nodiscard]] bool isAnimating() noexcept override {
        calls.emplace_back("isAnimating");
        if (answers.isAnimating) {
            return answers.isAnimating();
        }
        return {};
    }
};

} // namespace haylen::test
