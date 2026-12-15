#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

#include "platform/NativeHost.hpp"
#include "platform/android/AndroidTextInput.hpp"

namespace haylen::platform {

class AndroidRuntime;

// The host of Android apps, whose window is the surface of the `GameActivity` that `AndroidRuntime` runs. The window always fills the screen, so it is always fullscreen and has no title, no cursor and no style.
class AndroidHost final : public NativeHost {
  public:
    explicit AndroidHost(AndroidRuntime& activityRuntime) noexcept : NativeHost(AndroidTextInput::getShared()), runtime(activityRuntime) {}

    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept override;
    [[nodiscard]] float getDpiScale() const noexcept override;
    [[nodiscard]] bool isFullscreen() const noexcept override {
        return true;
    }
    void setTitle(std::string_view) override {}
    void setCursor(Cursor) override {}
    void setClipboard(std::string_view value, std::function<void(SystemAnswer answer)> callback) override;
    [[nodiscard]] std::string getClipboard() const override;
    void readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback) override;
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
    void pollGamepads(std::span<input::GamepadState> gamepads) override;
    void rumbleGamepad(std::size_t index, float low, float high, float seconds) override;
    void setGamepadMotion(input::GamepadMotion::Sensors sensors) override;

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
    void openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) override;
    void closeOutput(std::uint32_t number) override;
    [[nodiscard]] OutputReport getOutputReport(std::uint32_t number) const override;
    [[nodiscard]] gpu::Surface prepareProvidedSurface(std::uint32_t number, const gpu::Surface& native) override;
    void releaseProvidedSurface(std::uint32_t number) noexcept override;

  private:
    void reportBack(bool captured);

    // Whether the activity last heard that the app takes the back button. Each activity creates its own host and starts with its back callback enabled, and every app that starts holds back until its first frame.
    bool backReported = true;
    AndroidRuntime& runtime;

    // The drawables of the context of OpenGL ES that the outputs on the displays of plugins draw through, by the number of the output.
    std::unordered_map<std::uint32_t, std::unique_ptr<gpu::GlContext>> providedDrawables;
};

} // namespace haylen::platform
