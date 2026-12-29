#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/platform/ScreenRequest.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/ScreensService.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/headless/Device.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::test {

// The headless device of the engine tests, which changes what the platform reports, such as the safe area, the battery or the displays, holds and settles the answers of the system and reads back what the engine asked of the platform, such as the calls of plugins, the rumbles of gamepads and the trees of screen readers.
class TestDevice final : public platform::headless::Device {
  public:
    // A call that reached the native parts of plugins.
    struct PlatformCall {
        std::uint64_t id = 0;
        std::string method;
        std::string paramsJson;
        std::vector<std::vector<std::byte>> buffers;
        std::vector<varn::dataview::DataView> views;
    };

    // An event of the engine that the engine handed the native listeners of the device.
    struct NativeDelivery {
        std::string event;
        core::Json payload;
    };

    // Which native parts of plugins the device stands for: parts whose calls and screens wait for the test to answer them, none, as the headless player and the dedicated server play, or a platform that provides no service of native parts, such as Windows and Linux.
    enum class NativeParts {
        Recorded,
        None,
        Unavailable,
    };

    using platform::headless::Device::Device;

    // Sets the pixels per window point of the headless screen, as a dense screen would, which the framebuffer keeps unless the pixel density cap lowers it.
    void setPixelDensity(float value) noexcept {
        pixelDensity = value;
    }

    // The null device of the app that runs, which tests read what the frames did from.
    [[nodiscard]] gpu::NullDevice& getGpu() const;

    // Provides the audio output of a test, before the process starts, whose playbacks the mixers of the engines open their devices through, which simulates an output that plays, refuses or never answers.
    void setAudioOutput(audio::OutputClient value) noexcept {
        audioOutput = value;
    }

    // Provides the route of the audio output of a test, before the process starts, which tells the mixers of the engines whether headphones play.
    void setAudioRoute(platform::AudioRouteClient value) noexcept {
        audioRoute = value;
    }

    // Provides the native views of a test, before the process starts, which the `nativeView` nodes of the GUIs show their views through.
    void setNativeViews(platform::NativeViewsClient value) noexcept {
        nativeViews = value;
    }

    // Provides the handles of a window of the system that a test stands for, before the process starts, which the engine parts of plugins read, as a platform with such a window hands them.
    void setNativeHandles(platform::NativeHandlesClient value) noexcept {
        nativeHandles = value;
    }

    // Sets the native parts of plugins before the process starts.
    void setNativeParts(NativeParts value) noexcept {
        nativeParts = value;
    }

    // What the window shows and how the platform answered the engine.
    [[nodiscard]] float getMaxPixelDensity() const noexcept {
        return maxPixelDensity;
    }

    [[nodiscard]] const platform::Window::Fullscreen& getFullscreenTarget() const noexcept {
        return fullscreenTarget;
    }
    [[nodiscard]] const std::string& getTitle() const noexcept {
        return title;
    }
    [[nodiscard]] platform::Window::Cursor getCursor() const noexcept {
        return cursor;
    }
    [[nodiscard]] bool isQuitRequested() const noexcept {
        return quitRequested;
    }

    [[nodiscard]] bool isScreenKeptOn() const noexcept {
        return screenKeptOn;
    }
    [[nodiscard]] int getFrameRate() const noexcept {
        return frameRate;
    }
    [[nodiscard]] bool isFocusable() const noexcept {
        return focusable;
    }
    [[nodiscard]] platform::Orientation getOrientationLock() const noexcept {
        return orientationLock;
    }
    [[nodiscard]] platform::Window::StatusBar getStatusBar() const noexcept {
        return statusBar;
    }
    [[nodiscard]] bool isNavigationBarVisible() const noexcept {
        return navigationBarVisible;
    }
    [[nodiscard]] platform::Window::SystemGestures getSystemGestures() const noexcept {
        return systemGestures;
    }

    // The desktop options that the window has, as the engine applies them.
    [[nodiscard]] bool isResizable() const noexcept {
        return style.resizable;
    }

    [[nodiscard]] bool isDecorated() const noexcept {
        return style.decorated;
    }
    [[nodiscard]] bool isAlwaysOnTop() const noexcept {
        return style.alwaysOnTop;
    }
    [[nodiscard]] bool isShownInTaskbar() const noexcept {
        return style.shownInTaskbar;
    }
    [[nodiscard]] platform::Window::Passthrough getMousePassthrough() const noexcept {
        return passthrough;
    }
    [[nodiscard]] const std::vector<math::Polygon2D::Outline>& getPassthroughRegions() const noexcept {
        return passthroughRegions;
    }
    [[nodiscard]] int getDragCount() const noexcept {
        return dragCount;
    }

    // Gives the desktop a window system that keeps what the limits say to itself, as a Wayland compositor does.
    void setWindowLimits(const platform::DesktopClient::Limits& value) noexcept {
        windowLimits = value;
    }

    // Moves the window on the desktop, as the person does.
    void setFrame(const math::Rect2D& value) noexcept {
        frame = value;
    }

    // Makes the window take frames or not, the way a Wayland compositor that holds its frame callbacks or suspends the window takes none.
    void setTakingFrames(bool value) noexcept {
        takingFrames = value;
    }

    // Whether the platform asks a halted frame to finish, as a quit does.
    void setFinishingHalts(bool value) noexcept {
        finishingHalts = value;
    }

    // How often the debugger kept the platform responsive while it halted, which ends at a bound, since no person lets a headless halt go on.
    [[nodiscard]] int getHaltedPumps() const noexcept {
        return haltedPumps;
    }

    // How the window answers fullscreen, the modes of the mouse and keeping the screen on, at once, the way a browser refuses them without an input of the person.
    void setWindowAnswer(platform::SystemAnswer value) {
        windowAnswer = std::move(value);
    }

    // Keeps the answer of the next mode of the mouse until `answerHeldMouseMode` gives it, the way a browser answers a lock of the pointer only once the person clicks.
    void holdMouseModeAnswer() noexcept {
        holdingMouseModeAnswer = true;
    }
    void answerHeldMouseMode(platform::SystemAnswer value);

    // The screen around the app: its cutouts in framebuffer pixels, its fold, its safe area, the height of its status bar, which covers the top of the screen while it shows, like the status bar of a phone, whether it is round and its ambient mode, like the screen of a watch.
    void setCutouts(std::vector<math::Rect2D> value) {
        screenCutouts = std::move(value);
    }
    void setFold(std::optional<platform::Fold> value) noexcept {
        fold = value;
    }
    void setSafeAreaInsets(const math::Insets& value) noexcept {
        safeAreaInsets = value;
    }
    void setStatusBarHeight(float value) noexcept {
        statusBarHeight = value;
    }
    void setRound(bool value) noexcept {
        screenRound = value;
    }
    void setAmbient(const platform::Ambient& value) noexcept {
        ambient = value;
    }

    // The turn screen of the device, which the engine covers a window of the other shape with.
    void setWindowShapeFree(bool value) noexcept {
        windowShape.free = value;
    }
    void setWindowFillingScreen(bool value) noexcept {
        windowShape.fillingScreen = value;
    }
    [[nodiscard]] const std::optional<platform::TurnScreenClient::Request>& getTurnScreen() const noexcept {
        return turnScreen.getShown();
    }

    // The controllers of the device, their motion sensors that run now and the rumbles that the engine asked for.
    void setGamepad(std::size_t index, input::GamepadState state) {
        gamepads.at(index) = std::move(state);
    }
    [[nodiscard]] input::GamepadMotion::Sensors getGamepadMotion() const noexcept {
        return gamepadMotion;
    }
    [[nodiscard]] const std::vector<Rumble>& getRumbles() const noexcept {
        return rumbles;
    }

    // What the system reports to the apps that start after the change. It starts as a desktop of the operating system that runs the device, with a pointer.
    void setSystemInfo(platform::SystemInfo value) {
        systemState.info = std::move(value);
    }
    void setPointerDevice(bool value) noexcept {
        systemState.pointerDevice = value;
    }

    // Makes the keyboard report presses and releases alone, as the hardware keyboards of iPhones and iPads do, for the UIs that the engine creates afterwards.
    void setKeyRepeats(bool value) noexcept {
        systemState.keyRepeats = value;
    }
    void setEdgeBack(bool value) noexcept {
        systemState.edgeBack = value;
    }

    // Changes the theme, the battery, the power saving, the thermal state, the time zone, the accessibility settings and the languages from any thread, the way platform services report them. The engine publishes the change at its next frame.
    void setTheme(platform::Theme value);
    void setBattery(const platform::Battery& value);
    void setPowerSaving(std::optional<bool> value);
    void setThermalState(platform::ThermalState value);
    void setTimeZone(std::string value);
    void setAccessibilitySettings(const platform::AccessibilitySettings& value);
    void setLanguages(std::span<const std::string> value);

    // Keeps the user data from the apps that start afterwards with the sentence, as a web page whose user data another tab holds does, or gives it back with an empty text.
    void setUserDataRefusal(std::string value) {
        userDataRefusal = std::move(value);
    }
    [[nodiscard]] int getPersistCount() const noexcept {
        return userData.getPersists();
    }

    // The displays of the desktop. The window is on the display that holds most of its frame, like a desktop window, and a browser may know of more screens than the page sees until the person answers.
    [[nodiscard]] const std::vector<platform::Display>& getDisplays() const noexcept {
        return displays;
    }
    void setDisplays(std::vector<platform::Display> value) {
        displays = std::move(value);
    }
    void setUnlistedDisplays(bool value) noexcept {
        unlistedDisplays = value;
    }
    void setEveryScreenAnswer(platform::SystemAnswer value) {
        everyScreenAnswer = std::move(value);
    }

    // Outputs open as the requests record them, unless `setOutputRefusal` refuses them with its sentence, and tests report them with `setOutputReport` and the event `OutputChanged`.
    [[nodiscard]] const std::vector<OutputRequest>& getOutputRequests() const noexcept {
        return outputRequests;
    }
    [[nodiscard]] const std::vector<std::uint32_t>& getClosedOutputs() const noexcept {
        return closedOutputs;
    }

    // The surfaces beyond the window that the null device still had as each output closed.
    [[nodiscard]] const std::vector<std::size_t>& getSurfacesAtClose() const noexcept {
        return surfacesAtClose;
    }
    void setOutputReport(std::uint32_t number, platform::OutputReport value) {
        outputReports[number] = std::move(value);
    }
    void setOutputRefusal(std::string value) {
        outputRefusal = std::move(value);
    }
    [[nodiscard]] bool hasExternalDisplays() const noexcept {
        return externalDisplays;
    }

    // The ids of the plugins whose native part the platform reports as loaded, the calls, the screens and the reports that reach the native parts, which tests answer through the `BridgeRelay` and the `ScreenRelay` of the process the way native code does.
    void setNativePlugins(std::vector<std::string> value) {
        nativePlugins = std::move(value);
    }
    [[nodiscard]] const std::vector<PlatformCall>& getPlatformCalls() const noexcept {
        return platformCalls;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& getCancelledCalls() const noexcept {
        return cancelledCalls;
    }
    [[nodiscard]] const std::vector<platform::ScreenRequest>& getScreenRequests() const noexcept {
        return screenRequests;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& getCancelledScreens() const noexcept {
        return cancelledScreens;
    }

    // The events of the engine that native listeners heard, in order.
    [[nodiscard]] const std::vector<NativeDelivery>& getNativeDeliveries() const noexcept {
        return nativeDeliveries;
    }

    void setVideoOpener(VideoOpener value) {
        videoOpener = std::move(value);
    }

    // Makes the face of the file a font of the system that draws the code points, before the app looks any of them up from the I/O pool, and counts the lookups and the reads.
    void addSystemFont(std::u32string_view codePoints, const std::filesystem::path& file, int face = 0);
    [[nodiscard]] int getSystemFontLookups() const noexcept {
        return systemFontLookups;
    }
    [[nodiscard]] int getSystemFontReads() const noexcept {
        return systemFontReads;
    }

    // Whether the platform wants the tree of accessible elements, as a platform does while a screen reader runs, and the trees and the announcements that the engine handed it, in order.
    void setAccessibilityTreeWanted(bool value) noexcept {
        accessibilityWanted = value;
    }
    [[nodiscard]] const std::vector<AccessibilityTree>& getAccessibilityTrees() const noexcept {
        return accessibilityTrees;
    }
    [[nodiscard]] const std::vector<Announcement>& getAnnouncements() const noexcept {
        return announcements;
    }

    // Whether the app that starts next declared to the system that it plays audio in the background, and whether the app that started last plays there. The device keeps every app running in the background, as a desktop does, until a test says otherwise.
    void setBackgroundAudioDeclared(bool value) noexcept {
        backgroundAudioDeclared = value;
    }
    [[nodiscard]] bool isBackgroundAudio() const noexcept {
        return backgroundAudio.isEnabled();
    }

    // The answer of the writes and reads of the clipboard, which stays `Granted` until a test changes it.
    void setClipboardAnswer(platform::SystemAnswer value) {
        clipboardAnswer = std::move(value);
    }

    // What the failures of the sockets that open after the change end with, the way a platform reports what the project of the app lacks for network access.
    void setNetworkRequirement(std::string value) noexcept {
        networkRequirement = std::move(value);
    }

    // The native views of plugins over the app, which tests reserve edges and cover the app with from any thread, the way native code does.
    [[nodiscard]] static platform::NativeOverlays& getNativeOverlays() {
        return platform::Process::getCurrent().getNativeOverlays();
    }

    // The text input of the platform under the one that the engine shares, which records what reaches it, and whether it shows the plain keyboard, as the last field that it edits.
    // Edits the fields of the UI in a native field of the platform, as macOS, iOS, Android and the web do, or through the text events of the window.
    void setNativeTextInput(bool value) noexcept {
        nativeTextInput = value;
    }

    [[nodiscard]] platform::headless::TextInput& getPlatformTextInput() noexcept {
        return platformInput;
    }
    [[nodiscard]] bool isKeyboardVisible() const noexcept;

    // The report file and the context that the engine handed the reports of native crashes.
    [[nodiscard]] const platform::headless::CrashReports& getCrashReports() const noexcept {
        return crashReports;
    }

  protected:
    void provideNativeParts(platform::RuntimePlugin& runtime) override;

  private:
    void recordCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);

    NativeParts nativeParts = NativeParts::Recorded;
    std::vector<std::string> nativePlugins;
    std::vector<PlatformCall> platformCalls;
    std::vector<std::uint64_t> cancelledCalls;
    std::vector<NativeDelivery> nativeDeliveries;
    std::vector<platform::ScreenRequest> screenRequests;
    std::vector<std::uint64_t> cancelledScreens;

    // clang-format off
    platform::NativeCallsService recordedCalls{
        [this] { return nativePlugins; },
        [this](std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) { recordCall(id, method, paramsJson, buffers, views); },
        [this](std::uint64_t id) { cancelledCalls.push_back(id); },
        [this](std::string_view event, std::string_view payload) { nativeDeliveries.push_back({.event = std::string(event), .payload = core::Json::parse(payload)}); },
        [this](std::string_view report) { errorReports.push_back(core::Json::parse(report)); }};
    platform::ScreensService recordedScreens{[this](const platform::ScreenRequest& request) { screenRequests.push_back(request); }, [this](std::uint64_t id) { cancelledScreens.push_back(id); }};
    // clang-format on
};

} // namespace haylen::test
