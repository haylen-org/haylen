#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "haylen/platform/WindowSizeClient.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "platform/ContractDesktop.hpp"
#include "platform/ContractTextInput.hpp"
#include "runtime/KeyboardTranslator.hpp"
#include "runtime/SharedTextInput.hpp"

namespace haylen::core {
class Kernel;
}

namespace haylen::platform {

class LaunchStack;

// The window of the app on every platform, which reaches the window and the system through the services of the platform that the runtime of the process provides. The player owns it and hands it to every engine that it makes, so what it keeps, such as the style of a desktop window and the plain keyboard, outlives the apps that restart in it.
class ServiceWindow final : public Window {
  public:
    // The services of the runtime exist once the plugins of the process started, before the player makes its window. An app that the launches tell was launched quits back to the app that launched it.
    ServiceWindow(core::Kernel& kernel, const LaunchStack& launches);

    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept override;
    [[nodiscard]] float getPixelDensity() const noexcept override;
    [[nodiscard]] bool isFullscreen() const noexcept override;
    void setTitle(std::string_view value) override;
    [[nodiscard]] bool canBeTransparent() const noexcept override;

    [[nodiscard]] bool isResizable() const noexcept override;
    void setResizable(bool value) override;
    void setKeyboardVisible(bool value) override;
    [[nodiscard]] TextInput& getTextInput() noexcept override {
        return textInput;
    }
    void requestQuit() override;
    [[nodiscard]] bool canQuit() const noexcept override;
    [[nodiscard]] Orientation getOrientation() const override;
    [[nodiscard]] std::optional<Fold> getFold() const override;
    void getCutouts(std::vector<math::Rect2D>& cutouts) const override;
    [[nodiscard]] math::Insets getSafeAreaInsets() const noexcept override;
    [[nodiscard]] bool isRound() const noexcept override;
    [[nodiscard]] Ambient getAmbient() const noexcept override;
    [[nodiscard]] float getStatusBarHeight() const noexcept override;
    [[nodiscard]] bool isTakingFrames() const noexcept override;
    [[nodiscard]] SystemGestures getSystemGestures() const noexcept override;
    void setSystemGestures(SystemGestures value) override;
    [[nodiscard]] bool hasPointerDevice() const noexcept override;
    [[nodiscard]] bool hasKeyRepeats() const noexcept override;
    [[nodiscard]] bool hasEdgeBack() const noexcept override;
    [[nodiscard]] bool isScreenKeptOn() const noexcept override;
    [[nodiscard]] bool isVsync() const noexcept override;
    void setVsync(bool value) override;
    [[nodiscard]] std::optional<float> getMaxPixelDensity() const noexcept override;
    void setMaxPixelDensity(std::optional<float> value) override;
    [[nodiscard]] bool isTransparent() const noexcept override;
    void setTransparent(bool value) override;
    [[nodiscard]] bool isDecorated() const noexcept override;
    void setDecorated(bool value) override;
    [[nodiscard]] bool isAlwaysOnTop() const noexcept override;
    void setAlwaysOnTop(bool value) override;
    [[nodiscard]] bool isShownInTaskbar() const noexcept override;
    void setShowInTaskbar(bool value) override;
    [[nodiscard]] bool isFocusable() const noexcept override;
    void setFocusable(bool value) override;
    [[nodiscard]] math::Rect2D getFrame() const override;
    void setFrame(const math::Rect2D& value) override;
    [[nodiscard]] Passthrough getMousePassthrough() const noexcept override;
    void setMousePassthrough(Passthrough mode, std::span<const math::Polygon2D::Outline> regions) override;
    void startDrag() override;

    // Records the options the window opens with, before it exists, so the options the engine applies when the app starts find the window as it already is.
    void prepare(const WindowStyle& openingStyle, bool openingFocusable) noexcept {
        style = openingStyle;
        focusable = openingFocusable;
    }

    // Turns the edits and actions of the plain keyboard that `setKeyboardVisible` opens into key and character events.
    [[nodiscard]] std::vector<Event> translateKeyboard(const Event& event) {
        return keyboard.translate(event);
    }

    // Closes the window at once, without asking the app, which ends the process of desktop apps.
    void closeWindow();

    // Takes the splash screen of the platform away over the seconds, once the app drew its first complete frame, and shows a window that opened hidden until then.
    void endSplashScreen(float fadeOutSeconds);

  protected:
    void requireFullscreenTarget(const Fullscreen& value) const override;
    void applyFullscreen(bool value, std::function<void(SystemAnswer answer)> callback) override;
    void applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) override;
    void applyMouseMode(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback) override;
    void applyKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) override;
    void applyOrientationLock(Orientation value, std::function<void(SystemAnswer answer)> callback) override;
    void applyStatusBar(StatusBar value) override;
    void applyNavigationBar(bool visible) override;
    void applyCursor(Cursor value) override;
    void applyFrameRate(std::optional<int> value) override;
    [[nodiscard]] std::optional<int> pickFrameRate(std::optional<int> asked) const noexcept override;

  private:
    // The desktop keeps the style while the window fills its screen, and gives it back once the window leaves fullscreen.
    void applyStyle();

    const LaunchStack& launchStack;
    SystemClient system;
    WindowClient window;
    WindowSizeClient windowSize;
    SystemDisplaysClient systemDisplays;
    DeviceScreenClient deviceScreen;
    DesktopClient desktop;
    ContractDesktop::Regions passthroughRegions;
    ContractTextInput platformText;
    SharedTextInput textInput{platformText};
    KeyboardTranslator keyboard;
    WindowStyle style;
    Passthrough passthrough = Passthrough::Off;
    SystemGestures systemGestures = SystemGestures::System;
    bool focusable = true;
    bool screenKeptOn = false;
    std::optional<float> maxPixelDensity{};
    bool vsync = true;
};

} // namespace haylen::platform
