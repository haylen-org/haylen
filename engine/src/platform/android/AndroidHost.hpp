#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "platform/NativeHost.hpp"

namespace haylen::platform {

class AndroidRuntime;

// The host of Android apps, whose window is the surface of the `GameActivity` that `AndroidRuntime` runs. The window always fills the screen, so it is always fullscreen and has no title, no cursor and no style.
class AndroidHost final : public NativeHost {
  public:
    explicit AndroidHost(AndroidRuntime& activityRuntime) noexcept : runtime(activityRuntime) {}

    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept override;
    [[nodiscard]] float getDpiScale() const noexcept override;
    [[nodiscard]] bool isFullscreen() const noexcept override {
        return true;
    }
    void setTitle(std::string_view) override {}
    void setCursor(Cursor) override {}
    [[nodiscard]] bool canBeTransparent() const noexcept override {
        return false;
    }
    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice() override;
    [[nodiscard]] bool prepareGpuDevice() override;
    [[nodiscard]] audio::Mixer::Setup getAudioSetup() const override;
    [[nodiscard]] math::Insets getReservedInsets() const override;
    void closeWindow() override;
    void appStarted(core::Engine&, bool playing) override;
    void appStopping() override;
    void framePlayed(core::Engine& engine) override;
    void preparePostedEvent(Event& event) const override;
    void endSplashScreen(float fadeOutSeconds) override;
    [[nodiscard]] bool pumpHaltedEvents() override;

  protected:
    void applyFullscreen(bool value, std::function<void(SystemAnswer answer)> callback) override;
    void applyMouseMode(MouseMode value, std::function<void(SystemAnswer answer)> callback) override;
    [[nodiscard]] bool allowsQuit() const noexcept override {
        return true;
    }
    void requestWindowClose() override;
    void setWindowFocusable(bool) override {}
    void setScreenSaverSuspended(bool value, std::function<void(SystemAnswer answer)> callback) override;
    void applyFrameRate(int framesPerSecond) override;
    void applyMaxPixelDensity(float cap) override;

  private:
    void reportBack(bool captured);

    // Whether the activity last heard that the app takes the back button. Each activity creates its own host and starts with its back callback enabled, and every app that starts holds back until its first frame.
    bool backReported = true;
    AndroidRuntime& runtime;
};

} // namespace haylen::platform
