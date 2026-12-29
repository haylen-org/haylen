// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `80dd2db9a1f038116a9ace7d72f1f9907ad6ee4fea96e831f360994441778283`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WindowProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Window`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWindow final : public haylen::platform::WindowProvider {
  public:
    struct Answers {
        std::function<void(haylen::gpu::Api api)> openFor;
        std::function<haylen::gpu::Api()> getApi;
        std::function<bool()> hasArea;
        std::function<haylen::platform::GpuSurface()> getSurface;
        std::function<bool()> isContextLost;
        std::function<void()> renewContext;
        std::function<void()> closeSurface;
        std::function<haylen::math::Vec2()> getFramebufferSize;
        std::function<float()> getPixelDensity;
        std::function<bool()> isFullscreen;
        std::function<void(const haylen::platform::WindowClient::FullscreenTarget& target, HaylenCallback answer)> enterFullscreen;
        std::function<void(HaylenCallback answer)> leaveFullscreen;
        std::function<void(std::string_view value)> setTitle;
        std::function<void(haylen::platform::WindowClient::Cursor value)> setCursor;
        std::function<void(haylen::platform::WindowClient::MouseMode mode, const haylen::platform::WindowClient::MouseModeOptions& options, HaylenCallback answer)> setMouseMode;
        std::function<bool()> canBeTransparent;
        std::function<bool()> isTakingFrames;
        std::function<void()> requestClose;
        std::function<void()> close;
        std::function<bool()> canQuit;
        std::function<void(float fadeOutSeconds)> endSplashScreen;
        std::function<bool()> pumpHaltedEvents;
        std::function<void(bool value)> setFocusable;
        std::function<void(HaylenCallback answer)> suspendScreenSaver;
        std::function<void(HaylenCallback answer)> resumeScreenSaver;
        std::function<void(std::int32_t framesPerSecond)> setFrameRate;
        std::function<void(bool value)> setVsync;
        std::function<void(float cap)> setMaxPixelDensity;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void openFor(haylen::gpu::Api api) override {
        calls.emplace_back("openFor");
        if (answers.openFor) {
            answers.openFor(api);
        }
    }

    [[nodiscard]] haylen::gpu::Api getApi() noexcept override {
        calls.emplace_back("getApi");
        if (answers.getApi) {
            return answers.getApi();
        }
        return {};
    }

    [[nodiscard]] bool hasArea() noexcept override {
        calls.emplace_back("hasArea");
        if (answers.hasArea) {
            return answers.hasArea();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::GpuSurface getSurface() override {
        calls.emplace_back("getSurface");
        if (answers.getSurface) {
            return answers.getSurface();
        }
        return {};
    }

    [[nodiscard]] bool isContextLost() noexcept override {
        calls.emplace_back("isContextLost");
        if (answers.isContextLost) {
            return answers.isContextLost();
        }
        return {};
    }

    void renewContext() override {
        calls.emplace_back("renewContext");
        if (answers.renewContext) {
            answers.renewContext();
        }
    }

    void closeSurface() noexcept override {
        calls.emplace_back("closeSurface");
        if (answers.closeSurface) {
            answers.closeSurface();
        }
    }

    [[nodiscard]] haylen::math::Vec2 getFramebufferSize() noexcept override {
        calls.emplace_back("getFramebufferSize");
        if (answers.getFramebufferSize) {
            return answers.getFramebufferSize();
        }
        return {};
    }

    [[nodiscard]] float getPixelDensity() noexcept override {
        calls.emplace_back("getPixelDensity");
        if (answers.getPixelDensity) {
            return answers.getPixelDensity();
        }
        return {};
    }

    [[nodiscard]] bool isFullscreen() noexcept override {
        calls.emplace_back("isFullscreen");
        if (answers.isFullscreen) {
            return answers.isFullscreen();
        }
        return {};
    }

    void enterFullscreen(const haylen::platform::WindowClient::FullscreenTarget& target, HaylenCallback answer) override {
        calls.emplace_back("enterFullscreen");
        if (answers.enterFullscreen) {
            answers.enterFullscreen(target, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void leaveFullscreen(HaylenCallback answer) noexcept override {
        calls.emplace_back("leaveFullscreen");
        if (answers.leaveFullscreen) {
            answers.leaveFullscreen(answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void setTitle(std::string_view value) noexcept override {
        calls.emplace_back("setTitle");
        if (answers.setTitle) {
            answers.setTitle(value);
        }
    }

    void setCursor(haylen::platform::WindowClient::Cursor value) noexcept override {
        calls.emplace_back("setCursor");
        if (answers.setCursor) {
            answers.setCursor(value);
        }
    }

    void setMouseMode(haylen::platform::WindowClient::MouseMode mode, const haylen::platform::WindowClient::MouseModeOptions& options, HaylenCallback answer) override {
        calls.emplace_back("setMouseMode");
        if (answers.setMouseMode) {
            answers.setMouseMode(mode, options, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    [[nodiscard]] bool canBeTransparent() noexcept override {
        calls.emplace_back("canBeTransparent");
        if (answers.canBeTransparent) {
            return answers.canBeTransparent();
        }
        return {};
    }

    [[nodiscard]] bool isTakingFrames() noexcept override {
        calls.emplace_back("isTakingFrames");
        if (answers.isTakingFrames) {
            return answers.isTakingFrames();
        }
        return {};
    }

    void requestClose() noexcept override {
        calls.emplace_back("requestClose");
        if (answers.requestClose) {
            answers.requestClose();
        }
    }

    void close() noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close();
        }
    }

    [[nodiscard]] bool canQuit() noexcept override {
        calls.emplace_back("canQuit");
        if (answers.canQuit) {
            return answers.canQuit();
        }
        return {};
    }

    void endSplashScreen(float fadeOutSeconds) noexcept override {
        calls.emplace_back("endSplashScreen");
        if (answers.endSplashScreen) {
            answers.endSplashScreen(fadeOutSeconds);
        }
    }

    [[nodiscard]] bool pumpHaltedEvents() noexcept override {
        calls.emplace_back("pumpHaltedEvents");
        if (answers.pumpHaltedEvents) {
            return answers.pumpHaltedEvents();
        }
        return {};
    }

    void setFocusable(bool value) noexcept override {
        calls.emplace_back("setFocusable");
        if (answers.setFocusable) {
            answers.setFocusable(value);
        }
    }

    void suspendScreenSaver(HaylenCallback answer) noexcept override {
        calls.emplace_back("suspendScreenSaver");
        if (answers.suspendScreenSaver) {
            answers.suspendScreenSaver(answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void resumeScreenSaver(HaylenCallback answer) noexcept override {
        calls.emplace_back("resumeScreenSaver");
        if (answers.resumeScreenSaver) {
            answers.resumeScreenSaver(answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void setFrameRate(std::int32_t framesPerSecond) noexcept override {
        calls.emplace_back("setFrameRate");
        if (answers.setFrameRate) {
            answers.setFrameRate(framesPerSecond);
        }
    }

    void setVsync(bool value) noexcept override {
        calls.emplace_back("setVsync");
        if (answers.setVsync) {
            answers.setVsync(value);
        }
    }

    void setMaxPixelDensity(float cap) noexcept override {
        calls.emplace_back("setMaxPixelDensity");
        if (answers.setMaxPixelDensity) {
            answers.setMaxPixelDensity(cap);
        }
    }
};

} // namespace haylen::test
