#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/math/Insets.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/FullscreenTarget.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "platform/Host.hpp"
#include "platform/KeyboardTranslator.hpp"
#include "platform/NativeViews.hpp"
#include "platform/SharedTextInput.hpp"
#include "platform/SystemState.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform {

// The host of every platform layer on a real device, which reaches the system through the services of the platform folder compiled into the runtime. A platform layer derives its host from it and adds what its window does: its size, scale, fullscreen, title, cursor, clipboard, closing, focus, transparency and GPU device.
class NativeHost : public Host {
  public:
    explicit NativeHost(TextInput& platformInput) noexcept : textInput(platformInput) {}

    [[nodiscard]] bool isResizable() const noexcept override;
    void setResizable(bool value) override;
    void setKeyboardVisible(bool value) override;
    [[nodiscard]] TextInput& getTextInput() noexcept final {
        return textInput;
    }
    void requestQuit() override;
    [[nodiscard]] bool canQuit() const noexcept override;
    [[nodiscard]] Orientation getOrientation() const override;
    [[nodiscard]] std::optional<Fold> getFold() const override;
    void getCutouts(std::vector<math::Rect>& cutouts) const override;
    [[nodiscard]] StatusBar getStatusBar() const noexcept override;
    void setStatusBar(StatusBar value) override;
    [[nodiscard]] SystemGestures getSystemGestures() const noexcept override;
    void setSystemGestures(SystemGestures value) override;
    [[nodiscard]] bool hasPointerDevice() const noexcept override;
    [[nodiscard]] bool hasKeyRepeats() const noexcept override;
    [[nodiscard]] bool isScreenKeptOn() const noexcept override;
    [[nodiscard]] int getFrameRate() const noexcept override;
    void setFrameRate(int value) override;
    [[nodiscard]] float getMaxPixelDensity() const noexcept override;
    void setMaxPixelDensity(float value) override;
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
    [[nodiscard]] math::Rect getFrame() const override;
    void setFrame(const math::Rect& value) override;
    [[nodiscard]] Passthrough getMousePassthrough() const noexcept override;
    void setMousePassthrough(Passthrough mode, std::span<const math::Polygon::Outline> regions) override;
    void startDrag() override;
    [[nodiscard]] std::vector<Display> getDisplays() const override;
    [[nodiscard]] bool hasUnlistedDisplays() const override;
    void requestEveryScreen(std::function<void(SystemAnswer answer)> callback) override;

    // Platforms without outputs end every output they are asked for, with the reason.
    void openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) override;
    void closeOutput(std::uint32_t number) override;
    [[nodiscard]] OutputReport getOutputReport(std::uint32_t number) const override;

    // The GPU device draws into the native surface itself, unless the platform says otherwise.
    [[nodiscard]] gpu::Surface prepareProvidedSurface(std::uint32_t, const gpu::Surface& native) override {
        return native;
    }
    void releaseProvidedSurface(std::uint32_t) noexcept override {}

    // Platforms that connect external displays to every app need nothing.
    void setExternalDisplays(bool value) override;
    [[nodiscard]] std::string getDisplayId() const override;

    [[nodiscard]] std::string_view getPlatformName() const noexcept override;
    [[nodiscard]] bool isFrameTransparent() const noexcept override;

    [[nodiscard]] bool isTakingFrames() const noexcept override {
        return takingFrames;
    }

    // Tells whether the window system takes the frame that plays next, which only the platform layer of a Wayland session turns off.
    void setTakingFrames(bool value) noexcept {
        takingFrames = value;
    }
    [[nodiscard]] std::filesystem::path getUserDataDirectory(std::string_view identifier) override;
    void persistUserData() override;
    [[nodiscard]] std::string getUserDataRefusal() override;
    [[nodiscard]] math::Insets getSafeAreaInsets() const override;
    [[nodiscard]] float getStatusBarHeight() const override;
    void dispatchPlatformCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) override;
    void cancelPlatformCall(std::uint64_t id) override;
    [[nodiscard]] math::Insets getReservedInsets() const override;
    [[nodiscard]] bool isAppCovered() const override;
    [[nodiscard]] bool isWindowShapeFree() const override;
    [[nodiscard]] bool isWindowFillingScreen() const override;
    void showTurnScreen(const port::TurnScreenService::Request& value) override;
    void hideTurnScreen() override;
    [[nodiscard]] std::vector<std::string> getNativePlugins() const override;
    void reportError(const core::Json& report) override;
    [[nodiscard]] SystemInfo getSystemInfo() const override;
    [[nodiscard]] Theme getTheme() const override;
    [[nodiscard]] Battery getBattery() const override;
    [[nodiscard]] std::optional<bool> getPowerSaving() const override;
    [[nodiscard]] ThermalState getThermalState() const override;
    [[nodiscard]] bool isBackgroundAudioDeclared() const override;
    void setBackgroundAudio(bool value) override;
    [[nodiscard]] std::string getTimeZone() const override;
    [[nodiscard]] std::vector<std::string> getLanguages() const override;
    [[nodiscard]] std::uint64_t getLanguagesRevision() const override;
    [[nodiscard]] AccessibilitySettings getAccessibilitySettings() const override;
    [[nodiscard]] bool isAccessibilityTreeWanted() const override;
    void updateAccessibility(std::span<const AccessibilityElement> elements, std::uint64_t focused) override;
    void announce(std::string_view text, bool interrupt) override;
    [[nodiscard]] std::unique_ptr<VideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) override;
    [[nodiscard]] std::optional<SystemFont> findSystemFont(char32_t codePoint) override;
    [[nodiscard]] std::vector<std::uint8_t> readSystemFont(const SystemFont& font) override;
    void guardCrashes(const std::filesystem::path& report) override;
    void setCrashContext(std::string_view json) override;
    [[nodiscard]] BlockedReason getBlockedReason() const override;
    [[nodiscard]] std::string getNetworkRequirement() const override;
    void openScreen(const ScreenRequest& request) override;
    void cancelScreen(std::uint64_t id) override;
    [[nodiscard]] core::Kernel& getKernel() noexcept override;
    [[nodiscard]] DevelopmentSession* getDevelopmentSession() const noexcept override {
        return developmentSession.get();
    }
    [[nodiscard]] bool canHaltFrames() const noexcept override {
        return true;
    }
    [[nodiscard]] bool isLaunched() const noexcept override {
        return launched;
    }
    void setLaunched(bool value) noexcept {
        launched = value;
    }
    [[nodiscard]] std::span<const std::string> getLaunchArguments() const noexcept override {
        return launchArguments;
    }
    void setLaunchArguments(std::vector<std::string> value) noexcept {
        launchArguments = std::move(value);
    }
    [[nodiscard]] std::string_view getLaunchReason() const noexcept override {
        return launchReason;
    }
    void setLaunchReason(std::string value) noexcept {
        launchReason = std::move(value);
    }
    [[nodiscard]] bool hasNativeAccess() const noexcept override {
        return nativeAccess;
    }
    void setNativeAccess(bool value) noexcept {
        nativeAccess = value;
    }

    // Plays the apps of this runtime in development, with a session that scans the package folder it is given or connects to the development server whose address the launch gave.
    void enableDevelopment(std::optional<std::filesystem::path> folder, std::string server) {
        developmentSession = std::make_unique<DevelopmentSession>(*this, std::move(folder), std::move(server));
    }

    // Takes the development session of the next app and hands back the one of the app before it, such as when a launched app plays with a session of its own, or with none, while the app that launched it keeps its own for its return.
    [[nodiscard]] std::unique_ptr<DevelopmentSession> exchangeDevelopmentSession(std::unique_ptr<DevelopmentSession> value) noexcept {
        return std::exchange(developmentSession, std::move(value));
    }

    // The native views of plugins over the app, which the platform services update from any thread. They belong to the process, so a reservation or a cover outlives the apps that restart under it.
    [[nodiscard]] static NativeViews& getNativeViews() noexcept;

    // The theme, the battery and the accessibility settings that the platform services report from any thread, at initialize and whenever the system changes them. They belong to the process, so every app that starts hears the last report.
    [[nodiscard]] static SystemState& getSystemState() noexcept;

    // Records the options the window opens with, before it exists, so the options the engine applies when the app starts find the window as it already is.
    void prepare(const WindowStyle& openingStyle, bool openingFocusable) noexcept {
        style = openingStyle;
        focusable = openingFocusable;
    }

    // Turns the edits and actions of the plain keyboard that `setKeyboardVisible` opens into key and character events.
    [[nodiscard]] std::vector<Event> translateKeyboard(const Event& event) {
        return keyboard.translate(event);
    }

    // What the platform layer does as the player starts, plays and stops its apps, where its platform needs it, and nothing elsewhere: when an app started or could not start, before and after an app stops, after each frame that an app played and after each frame that it keeps running, when development starts, and with an event that other threads posted before the app hears it.
    virtual void appStarted(core::Engine&, bool) {}
    virtual void appStartFailed(const core::Json&) {}
    virtual void appStopping() {}
    virtual void appStopped(bool) {}
    virtual void framePlayed(core::Engine&) {}
    virtual void frameFinished(core::Engine&) {}
    virtual void developmentEnabled(DevelopmentSession&) {}
    virtual void preparePostedEvent(Event&) const {}

    // Whether the window stays after an app that cannot go on, so its host shows the failure, as a page does, instead of closing with the status 1.
    [[nodiscard]] virtual bool keepsWindowAfterFailure() const noexcept {
        return false;
    }

    // Whether every package plays under an overlay that the platform edits file by file, as a page does, and not only one that a development server sends files to.
    [[nodiscard]] virtual bool overlaysEveryPackage() const noexcept {
        return false;
    }

    // Closes the window at once, without asking the app, which ends the process of desktop apps.
    virtual void closeWindow() = 0;

    // Takes the splash screen of the platform away over the seconds, once the app drew its first complete frame, and shows a window that opened hidden until then.
    virtual void endSplashScreen(float fadeOutSeconds) = 0;

    // Prepares the GPU device of the next app and returns whether `createGpuDevice` creates it now. A graphics API whose device the platform hands over in a later turn of its event loop, as WebGPU does in browsers, answers false until the device is ready, while the platform layer keeps running its frames.
    [[nodiscard]] virtual bool prepareGpuDevice() = 0;

  protected:
    void applyKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) override;
    void applyOrientationLock(Orientation value, std::function<void(SystemAnswer answer)> callback) override;
    // Platforms whose window stays on its display go fullscreen only on that display, in the mode that the system picks.
    void applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) override;
    // Finds what a fullscreen asks for among the displays of the platform. Throws `std::invalid_argument` as `enterFullscreen` describes.
    [[nodiscard]] FullscreenTarget resolveFullscreen(const Fullscreen& value) const;

    // Ends the output with `Output::Ending::Unsupported` and the reason, which the frame thread reads after the announcement.
    void refuseOutput(std::uint32_t number, std::string reason);

    // Whether an app may end itself on the platform, which the apps of phones, TVs and web pages may not.
    [[nodiscard]] virtual bool allowsQuit() const noexcept = 0;

    // Asks the window to close as its close button does, which the app hears before it closes.
    virtual void requestWindowClose() = 0;
    virtual void setWindowFocusable(bool value) = 0;
    virtual void setScreenSaverSuspended(bool value, std::function<void(SystemAnswer answer)> callback) = 0;

    // Paces the frames of the platform at the frames per second, or at every refresh of the display for 0.
    virtual void applyFrameRate(int framesPerSecond) = 0;

    // Sizes the drawable of the window for the pixel density cap, or for every pixel of the display for 0, and the GPU device after it.
    virtual void applyMaxPixelDensity(float cap) = 0;

    // Fullscreen windows keep the style of the platform, and leaving fullscreen brings this one back.
    void applyStyle();

  private:
    SharedTextInput textInput;
    KeyboardTranslator keyboard;
    std::unordered_map<std::uint32_t, OutputReport> refusedOutputs;
    std::unique_ptr<DevelopmentSession> developmentSession;
    bool launched = false;
    std::string launchReason = std::string(kWindowLaunchReason);
    std::vector<std::string> launchArguments;
    bool nativeAccess = true;
    WindowStyle style;
    Passthrough passthrough = Passthrough::Off;
    StatusBar statusBar = StatusBar::Hidden;
    SystemGestures systemGestures = SystemGestures::System;
    bool focusable = true;
    bool takingFrames = true;
    bool screenKeptOn = false;
    int frameRate = 0;
    float maxPixelDensity = 0.0F;
};

} // namespace haylen::platform
