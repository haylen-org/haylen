// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f54be5f66ca3e5e80f0f159293f4b292a593b97350dbdd49a79fe2503a0b72ba`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/DesktopProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Desktop`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformDesktop final : public haylen::platform::DesktopProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::DesktopClient::Style& style)> setWindowStyle;
        std::function<void(haylen::math::Color color)> setWindowBackground;
        std::function<void(haylen::math::Rect2D frame)> setWindowFrame;
        std::function<void(haylen::platform::DesktopClient::Passthrough mode, std::span<const HaylenPlatformDesktopRegion> regions)> setMousePassthrough;
        std::function<void()> startWindowDrag;
        std::function<haylen::platform::DesktopClient::Limits()> getWindowLimits;
        std::function<void()> watchWindow;
        std::function<void()> updateWindow;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setWindowStyle(const haylen::platform::DesktopClient::Style& style) override {
        calls.emplace_back("setWindowStyle");
        if (answers.setWindowStyle) {
            answers.setWindowStyle(style);
        }
    }

    void setWindowBackground(haylen::math::Color color) noexcept override {
        calls.emplace_back("setWindowBackground");
        if (answers.setWindowBackground) {
            answers.setWindowBackground(color);
        }
    }

    void setWindowFrame(haylen::math::Rect2D frame) override {
        calls.emplace_back("setWindowFrame");
        if (answers.setWindowFrame) {
            answers.setWindowFrame(frame);
        }
    }

    void setMousePassthrough(haylen::platform::DesktopClient::Passthrough mode, std::span<const HaylenPlatformDesktopRegion> regions) override {
        calls.emplace_back("setMousePassthrough");
        if (answers.setMousePassthrough) {
            answers.setMousePassthrough(mode, regions);
        }
    }

    void startWindowDrag() override {
        calls.emplace_back("startWindowDrag");
        if (answers.startWindowDrag) {
            answers.startWindowDrag();
        }
    }

    [[nodiscard]] haylen::platform::DesktopClient::Limits getWindowLimits() noexcept override {
        calls.emplace_back("getWindowLimits");
        if (answers.getWindowLimits) {
            return answers.getWindowLimits();
        }
        return {};
    }

    void watchWindow() noexcept override {
        calls.emplace_back("watchWindow");
        if (answers.watchWindow) {
            answers.watchWindow();
        }
    }

    void updateWindow() noexcept override {
        calls.emplace_back("updateWindow");
        if (answers.updateWindow) {
            answers.updateWindow();
        }
    }
};

} // namespace haylen::test
