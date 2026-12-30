#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::platform {

// The window of an embedded app, a surface of the size, density and safe area that the app around it gives. What the embedded app asks of its window, fullscreen, the cursor, the mouse mode and the orientation, holds for that surface alone and reaches the host as the requests of `EmbeddedRuntime::getWindowRequests`, while what belongs to the screen and the window of the host, such as keeping the screen on, the status bar, the style of a desktop window and other displays, answers `Unsupported` or stays as the app set it without effect.
class EmbeddedWindow final : public Window {
  public:
    // Takes the text input of the embedded app, which the embedded runtime keeps.
    explicit EmbeddedWindow(TextInput& input) noexcept : textInput(input) {}

    // Sets the size of the surface in pixels, the pixels of each point and the safe area in pixels.
    void setSurface(math::Vec2 pixels, float density, const math::Insets& safeArea) noexcept;

    // Sets whether the surface takes the next frame, which it does while the app around it draws.
    void setTakingFrames(bool value) noexcept {
        takingFrames = value;
    }

    // Sets the frames that the app around it asks for in a second, which the embedded app plays at most, or none for every refresh of the display.
    void setHostFrameRate(std::optional<int> value) noexcept {
        hostFrameRate = value;
    }

    [[nodiscard]] const EmbeddedRuntime::WindowRequests& getRequests() const noexcept {
        return hostRequests;
    }

    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept override;
    [[nodiscard]] float getPixelDensity() const noexcept override;
    [[nodiscard]] bool isFullscreen() const noexcept override;
    [[nodiscard]] bool isResizable() const noexcept override;
    void setResizable(bool value) override;
    void setTitle(std::string_view value) override;
    void setKeyboardVisible(bool value) override;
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
    [[nodiscard]] bool isScreenKeptOn() const noexcept override;
    [[nodiscard]] bool isVsync() const noexcept override;
    void setVsync(bool value) override;
    [[nodiscard]] std::optional<float> getMaxPixelDensity() const noexcept override;
    void setMaxPixelDensity(std::optional<float> value) override;
    [[nodiscard]] TextInput& getTextInput() noexcept override;
    [[nodiscard]] bool hasPointerDevice() const noexcept override;
    [[nodiscard]] bool hasKeyRepeats() const noexcept override;
    [[nodiscard]] bool hasEdgeBack() const noexcept override;
    [[nodiscard]] bool canBeTransparent() const noexcept override;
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
    [[nodiscard]] static SystemAnswer refuse(std::string message);

    math::Vec2 framebuffer;
    float pixelDensity = 1.0F;
    math::Insets safeArea;
    EmbeddedRuntime::WindowRequests hostRequests;
    SystemGestures systemGestures = SystemGestures::System;
    std::optional<float> maxPixelDensity{};
    std::optional<int> hostFrameRate{};
    bool vsync = true;
    bool takingFrames = true;
    bool resizable = false;
    bool transparent = false;
    TextInput& textInput;
};

} // namespace haylen::platform
