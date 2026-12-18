#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "gpu/Devices.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Polygon.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/AudioOutputClient.hpp"
#include "haylen/platform/Battery.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/ScreenRequest.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemFont.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/platform/ThermalState.hpp"
#include "haylen/platform/TurnScreenClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "haylen/port/Provision.hpp"
#include "haylen/port/Services.hpp"
#include "platform/AccessibilityService.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/DesktopService.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "platform/NativeViews.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/OutputReport.hpp"
#include "platform/OutputsService.hpp"
#include "platform/Process.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemFontsService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/VideoDecodersService.hpp"
#include "platform/headless/HeadlessBackgroundAudio.hpp"
#include "platform/headless/HeadlessCrashReports.hpp"
#include "platform/headless/HeadlessNetwork.hpp"
#include "platform/headless/HeadlessSystem.hpp"
#include "platform/headless/HeadlessTextInput.hpp"
#include "platform/headless/HeadlessTurnScreen.hpp"
#include "platform/headless/HeadlessUserData.hpp"
#include "platform/headless/HeadlessWindowService.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::io {
class Package;
}

namespace haylen::platform {

// The device of the headless runtime, a desktop without a screen, a GPU or a sound device that the runtime provides as the services of its platform, so the player and the host of every app run on it as they run on a real device. Its window draws through the null GPU device, which the API `port` makes, and records what each frame did. It records what the engine asks of the platform, and the program that runs it changes what the platform reports, as the engine tests do.
class HeadlessDevice final : public port::PlatformService, public NativeWindow {
  public:
    struct PlatformCall {
        std::uint64_t id = 0;
        std::string method;
        std::string paramsJson;
        std::vector<std::vector<std::byte>> buffers;
        std::vector<varn::dataview::DataView> views;
    };

    // A rumble of a gamepad that the engine asked for.
    struct Rumble {
        std::size_t index = 0;
        float low = 0.0F;
        float high = 0.0F;
        float seconds = 0.0F;
    };

    // A tree of accessible elements the engine handed the platform.
    struct AccessibilityTree {
        std::vector<AccessibilityElement> elements;
        std::uint64_t focused = 0;
    };

    struct Announcement {
        std::string text;
        bool interrupt = false;
    };

    // An output that the app asked the headless platform to open.
    struct OutputRequest {
        std::uint32_t number = 0;
        std::string display;
        Output::Options options;
    };

    // Decodes the video files of the apps that open videos from now on, from a worker of the I/O pool, the way the decoder of a platform does.
    using VideoOpener = std::function<std::unique_ptr<NativeVideoDecoder>(std::shared_ptr<io::PackageReader> file, std::string_view path)>;

    // A device whose apps keep their user data in folders of the directory, with a window of the size in pixels.
    explicit HeadlessDevice(std::filesystem::path directory, math::Vec2 size = {1920.0F, 1080.0F});

    // The runtime `haylen.platform.headless` of the process that plays on the device, which provides the services of the device, makes the application of every app with the function and adds the plugins of the process with the other one.
    [[nodiscard]] Process::Runtime getRuntime(std::function<std::unique_ptr<core::Application>()> createApplication = &core::Application::create, std::function<void(core::PluginSet& set)> configureProcess = &core::Application::configureProcess);

    // The package that the player plays when its command line names none, as the bundled package of an app.
    void setPackage(std::shared_ptr<io::Package> value) {
        package = std::move(value);
    }

    void initialize() override;
    void shutdown() noexcept override;
    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() override;

    // The size of the drawable and of the window, which the pixel density cap may shrink.
    [[nodiscard]] gpu::Surface::Size getSurfaceSize() const noexcept;
    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept;
    [[nodiscard]] float getDpiScale() const noexcept;

    // Sets the pixels per window point of the headless screen, as a dense screen would, which the framebuffer keeps unless the pixel density cap lowers it.
    void setDpiScale(float value) noexcept {
        dpiScale = value;
    }

    // Resizes the window in pixels, whose drawable the pixel density cap may shrink, and tells the app, as a window that the person resizes does.
    void resize(math::Vec2 size);

    // The null device of the app that runs, which tests read what the frames did from.
    [[nodiscard]] gpu::NullDevice& getGpu() const;

    // Makes the devices of the apps that run instead of the null device, such as a real device that draws offscreen in the GPU tests.
    void setGpuDeviceMaker(std::function<std::unique_ptr<gpu::Device>()> maker) {
        gpuDeviceMaker = std::move(maker);
    }

    // Provides the audio output of a test, before the process starts, whose playbacks the mixers of the engines open their devices through, which simulates an output that plays, refuses or never answers.
    void setAudioOutput(AudioOutputClient value) noexcept {
        audioOutput = value;
    }

    // Runs the process without native parts of plugins, as a platform without them does, before the process starts.
    void removeNativeParts() noexcept {
        nativeParts = false;
    }

    // What the window shows and how the platform answered the engine.
    [[nodiscard]] float getMaxPixelDensity() const noexcept {
        return maxPixelDensity;
    }
    [[nodiscard]] bool isFullscreen() const noexcept {
        return fullscreen;
    }
    [[nodiscard]] const Window::Fullscreen& getFullscreenTarget() const noexcept {
        return fullscreenTarget;
    }
    [[nodiscard]] const std::string& getTitle() const noexcept {
        return title;
    }
    [[nodiscard]] Window::Cursor getCursor() const noexcept {
        return cursor;
    }
    [[nodiscard]] bool isQuitRequested() const noexcept {
        return quitRequested;
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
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
    [[nodiscard]] Orientation getOrientationLock() const noexcept {
        return orientationLock;
    }
    [[nodiscard]] Window::StatusBar getStatusBar() const noexcept {
        return statusBar;
    }
    [[nodiscard]] Window::SystemGestures getSystemGestures() const noexcept {
        return systemGestures;
    }

    // The desktop options that the window has, as the engine applies them.
    [[nodiscard]] bool isResizable() const noexcept {
        return style.resizable;
    }
    [[nodiscard]] bool isTransparent() const noexcept {
        return style.transparent;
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
    [[nodiscard]] Window::Passthrough getMousePassthrough() const noexcept {
        return passthrough;
    }
    [[nodiscard]] const std::vector<math::Polygon::Outline>& getPassthroughRegions() const noexcept {
        return passthroughRegions;
    }
    [[nodiscard]] int getDragCount() const noexcept {
        return dragCount;
    }

    // Where the window is on the desktop, which the person moves and which follows what the app asks for.
    [[nodiscard]] math::Rect getFrame() const noexcept {
        return frame;
    }
    void setFrame(const math::Rect& value) noexcept {
        frame = value;
    }

    // Makes the window take frames or not, the way a Wayland compositor that holds its frame callbacks or suspends the window takes none.
    [[nodiscard]] bool isTakingFrames() const noexcept {
        return takingFrames;
    }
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
    void setWindowAnswer(SystemAnswer value) {
        windowAnswer = std::move(value);
    }

    // Keeps the answer of the next mode of the mouse until `answerHeldMouseMode` gives it, the way a browser answers a lock of the pointer only once the person clicks.
    void holdMouseModeAnswer() noexcept {
        holdingMouseModeAnswer = true;
    }
    void answerHeldMouseMode(SystemAnswer value);

    // The screen around the app: its cutouts in framebuffer pixels, its fold, its safe area and the height of its status bar, which covers the top of the screen while it shows, like the status bar of a phone.
    void setCutouts(std::vector<math::Rect> value) {
        screenCutouts = std::move(value);
    }
    void setFold(std::optional<Fold> value) noexcept {
        fold = value;
    }
    void setSafeAreaInsets(const math::Insets& value) noexcept {
        safeAreaInsets = value;
    }
    void setStatusBarHeight(float value) noexcept {
        statusBarHeight = value;
    }

    // The turn screen of the device, which the engine covers a window of the other shape with.
    void setWindowShapeFree(bool value) noexcept {
        turnScreen.setWindowShapeFree(value);
    }
    void setWindowFillingScreen(bool value) noexcept {
        turnScreen.setWindowFillingScreen(value);
    }
    [[nodiscard]] const std::optional<TurnScreenClient::Request>& getTurnScreen() const noexcept {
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
    void setSystemInfo(SystemInfo value) {
        system.setInfo(std::move(value));
    }
    void setPointerDevice(bool value) noexcept {
        system.setPointerDevice(value);
    }

    // Makes the keyboard report presses and releases alone, as the hardware keyboards of iPhones and iPads do, for the UIs that the engine creates afterwards.
    void setKeyRepeats(bool value) noexcept {
        system.setKeyRepeats(value);
    }

    // Changes the theme, the battery, the power saving, the thermal state, the time zone, the accessibility settings and the languages from any thread, the way platform services report them. The engine publishes the change at its next frame.
    void setTheme(Theme value);
    void setBattery(const Battery& value);
    void setPowerSaving(std::optional<bool> value);
    void setThermalState(ThermalState value);
    void setTimeZone(std::string value);
    void setAccessibilitySettings(const AccessibilitySettings& value);
    void setLanguages(std::span<const std::string> value);

    // Keeps the user data from the apps that start afterwards with the sentence, as a web page whose user data another tab holds does, or gives it back with an empty text.
    void setUserDataRefusal(std::string value) {
        userData.setRefusal(std::move(value));
    }
    [[nodiscard]] int getPersistCount() const noexcept {
        return userData.getPersists();
    }

    // The displays of the desktop. The window is on the display that holds most of its frame, like a desktop window, and a browser may know of more screens than the page sees until the person answers.
    [[nodiscard]] const std::vector<Display>& getDisplays() const noexcept {
        return displays;
    }
    void setDisplays(std::vector<Display> value) {
        displays = std::move(value);
    }
    void setUnlistedDisplays(bool value) noexcept {
        unlistedDisplays = value;
    }
    void setEveryScreenAnswer(SystemAnswer value) {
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
    void setOutputReport(std::uint32_t number, OutputReport value) {
        outputReports[number] = std::move(value);
    }
    void setOutputRefusal(std::string value) {
        outputRefusal = std::move(value);
    }
    [[nodiscard]] bool hasExternalDisplays() const noexcept {
        return externalDisplays;
    }

    // The ids of the plugins whose native part the platform reports as loaded, the calls, the screens and the reports that reach the native parts, which tests answer through `BridgeRelay` and `ScreenRelay` the way native code does.
    void setNativePlugins(std::vector<std::string> value) {
        nativePlugins = std::move(value);
    }
    [[nodiscard]] const std::vector<PlatformCall>& getPlatformCalls() const noexcept {
        return platformCalls;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& getCancelledCalls() const noexcept {
        return cancelledCalls;
    }
    [[nodiscard]] const std::vector<ScreenRequest>& getScreenRequests() const noexcept {
        return screenRequests;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& getCancelledScreens() const noexcept {
        return cancelledScreens;
    }

    // The JSON reports of the errors that stopped the apps of the device, in order.
    [[nodiscard]] const std::vector<core::Json>& getErrorReports() const noexcept {
        return errorReports;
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
        backgroundAudio.setDeclared(value);
    }
    [[nodiscard]] bool isBackgroundAudio() const noexcept {
        return backgroundAudio.isEnabled();
    }

    // The clipboard keeps the text unless the answer refuses it, the way a browser refuses a page, and answers at once.
    void setClipboardAnswer(SystemAnswer value) {
        clipboardAnswer = std::move(value);
    }
    void setClipboard(std::string_view value, const std::function<void(SystemAnswer answer)>& callback);
    [[nodiscard]] std::string getClipboard() const {
        return clipboard;
    }

    // What the failures of the sockets that open after the change end with, the way a platform reports what the project of the app lacks for network access.
    void setNetworkRequirement(std::string value) noexcept {
        network.setRequirement(std::move(value));
    }

    // The native views of plugins over the app, which tests reserve edges and cover the app with from any thread, the way native code does.
    [[nodiscard]] static NativeViews& getNativeViews() {
        return Process::getCurrent().getNativeViews();
    }

    // The text input of the platform under the one that the engine shares, which records what reaches it, and whether it shows the plain keyboard, as the last field that it edits.
    [[nodiscard]] HeadlessTextInput& getPlatformTextInput() noexcept {
        return platformInput;
    }
    [[nodiscard]] bool isKeyboardVisible() const noexcept;

    // The report file and the context that the engine handed the reports of native crashes.
    [[nodiscard]] const HeadlessCrashReports& getCrashReports() const noexcept {
        return crashReports;
    }

    // What the window service of the device answers, which `HeadlessWindowService` hands to the engine.
    void openWindowFor(GpuApi value);
    [[nodiscard]] GpuApi getWindowApi() const noexcept {
        return api;
    }
    void closeSurface() noexcept {
        api = GpuApi::None;
    }
    [[nodiscard]] GpuSurface getSurface() const;
    void enterFullscreen(const Window::Fullscreen& target, const std::function<void(SystemAnswer answer)>& callback);
    void leaveFullscreen(const std::function<void(SystemAnswer answer)>& callback);
    void setTitle(std::string_view value) {
        title = value;
    }
    void setCursor(Window::Cursor value) noexcept {
        cursor = value;
    }
    void setMouseMode(std::function<void(SystemAnswer answer)> callback);
    [[nodiscard]] bool canBeTransparent() const noexcept;
    void requestClose() noexcept {
        quitRequested = true;
    }
    void close() noexcept {
        closed = true;
    }
    [[nodiscard]] bool pumpHaltedEvents() noexcept;
    void setFocusable(bool value) noexcept {
        focusable = value;
    }
    void keepScreenOn(bool value, const std::function<void(SystemAnswer answer)>& callback);
    void setFrameRate(int value) noexcept {
        frameRate = value;
    }
    void setMaxPixelDensity(float value) noexcept {
        maxPixelDensity = value;
    }

  protected:
    [[nodiscard]] bool queryOpen() const noexcept override {
        return api != GpuApi::None;
    }
    [[nodiscard]] void* queryHandle() const noexcept override {
        return nullptr;
    }
    [[nodiscard]] void* queryDisplay() const noexcept override {
        return nullptr;
    }
    [[nodiscard]] math::Vec2 queryFramebufferSize() const noexcept override {
        return getFramebufferSize();
    }
    [[nodiscard]] float queryScale() const noexcept override {
        return dpiScale;
    }

  private:
    // The null devices of the device, which the API `port` makes for every app that the player starts, or the devices that a test makes instead.
    class GpuDevices final : public gpu::Devices::Provider {
      public:
        explicit GpuDevices(HeadlessDevice& owner) noexcept : device(owner) {}

        [[nodiscard]] bool prepare(const gpu::DeviceOptions& options) override;
        [[nodiscard]] std::unique_ptr<gpu::Device> create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) override;

      private:
        HeadlessDevice& device;
    };

    // Provides a service of the device, which outlives the process that provides it.
    template <typename T> [[nodiscard]] static port::Provision borrow(T& provider) {
        return {.service = decltype(provider.getClient())::kName, .object = provider.getObject(), .provider = nullptr};
    }

    [[nodiscard]] port::Services createServices();
    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice(const std::optional<gpu::Surface>& surface);
    [[nodiscard]] std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options);
    void closeOutput(std::uint32_t number);
    void answerEveryScreen(const std::function<void(SystemAnswer answer)>& callback);
    void lockOrientation(Orientation value, const std::function<void(SystemAnswer answer)>& callback);
    void applyStyle(const WindowStyle& value);
    void setPassthrough(Window::Passthrough mode, std::span<const math::Polygon::Outline> regions);
    [[nodiscard]] std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) const;
    void recordCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);
    [[nodiscard]] std::optional<SystemFont> findSystemFont(char32_t codePoint);
    [[nodiscard]] std::vector<std::uint8_t> readSystemFont(const SystemFont& font);
    void showAccessibilityTree(std::span<const AccessibilityElement> elements, std::uint64_t focused);
    void announce(std::string_view text, bool interrupt);

    static constexpr int kMaxHaltedPumps = 2000;

    struct TestSystemFont {
        SystemFont font;
        std::unordered_set<char32_t> codePoints;
    };

    std::shared_ptr<io::Package> package;
    core::LifetimeSource gpuOwner;
    gpu::NullDevice* gpu = nullptr;
    std::function<std::unique_ptr<gpu::Device>()> gpuDeviceMaker;
    GpuApi api = GpuApi::None;
    int sampleCount = 1;
    bool transparencySupported = false;
    math::Vec2 windowSize;
    float dpiScale = 1.0F;
    float maxPixelDensity = 0.0F;
    bool fullscreen = false;
    Window::Fullscreen fullscreenTarget;
    std::string title;
    Window::Cursor cursor = Window::Cursor::Default;
    bool quitRequested = false;
    bool closed = false;
    bool screenKeptOn = false;
    int frameRate = 0;
    bool focusable = true;
    bool takingFrames = true;
    bool finishingHalts = false;
    int haltedPumps = 0;
    SystemAnswer windowAnswer{.state = SystemAnswer::State::Granted};
    bool holdingMouseModeAnswer = false;
    std::function<void(SystemAnswer answer)> heldMouseModeAnswer;
    Orientation orientationLock = Orientation::Any;
    Window::StatusBar statusBar = Window::StatusBar::Hidden;
    Window::SystemGestures systemGestures = Window::SystemGestures::System;
    float statusBarHeight = 0.0F;
    math::Insets safeAreaInsets{};
    std::optional<Fold> fold;
    std::vector<math::Rect> screenCutouts;
    WindowStyle style;
    math::Rect frame;
    Window::Passthrough passthrough = Window::Passthrough::Off;
    std::vector<math::Polygon::Outline> passthroughRegions;
    int dragCount = 0;
    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepads{};
    input::GamepadMotion::Sensors gamepadMotion;
    std::vector<Rumble> rumbles;
    std::vector<PlatformCall> platformCalls;
    std::vector<std::uint64_t> cancelledCalls;
    std::vector<std::string> nativePlugins;
    std::vector<core::Json> errorReports;
    std::vector<ScreenRequest> screenRequests;
    std::vector<std::uint64_t> cancelledScreens;
    bool nativeParts = true;
    std::vector<AccessibilityTree> accessibilityTrees;
    std::vector<Announcement> announcements;
    bool accessibilityWanted = false;
    VideoOpener videoOpener;
    std::vector<TestSystemFont> systemFonts;
    std::atomic<int> systemFontLookups = 0;
    std::atomic<int> systemFontReads = 0;
    AudioOutputClient audioOutput;
    SystemAnswer clipboardAnswer{.state = SystemAnswer::State::Granted};
    std::string clipboard;

    // The desktop is one 1920 by 1080 display at 60 frames per second whose work area leaves a 40 point taskbar at the bottom, with the window at the top left corner of it.
    std::vector<Display> displays{{.id = "headless", .name = "headless", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 0.0F, 1920.0F, 1040.0F}, .scale = 1.0F, .refreshRate = 60.0F, .primary = true, .modes = {{.width = 1920, .height = 1080, .refreshRate = 60.0F, .scale = 1.0F}, {.width = 1280, .height = 720, .refreshRate = 60.0F, .scale = 1.0F}}}};
    bool unlistedDisplays = false;
    SystemAnswer everyScreenAnswer{.state = SystemAnswer::State::Granted};
    bool externalDisplays = false;
    std::vector<OutputRequest> outputRequests;
    std::vector<std::uint32_t> closedOutputs;
    std::vector<std::size_t> surfacesAtClose;
    std::unordered_map<std::uint32_t, OutputReport> outputReports;
    std::string outputRefusal;

    HeadlessSystem system;
    HeadlessUserData userData;
    HeadlessBackgroundAudio backgroundAudio;
    HeadlessCrashReports crashReports;
    HeadlessNetwork network;
    HeadlessTurnScreen turnScreen;
    HeadlessTextInput platformInput;
    HeadlessWindowService windowService{*this};

    // clang-format off
    AccessibilityService screenReader{
        [this] { return accessibilityWanted; },
        [this](std::span<const AccessibilityElement> elements, std::uint64_t focused) { showAccessibilityTree(elements, focused); },
        [this](std::string_view text, bool interrupt) { announce(text, interrupt); }
    };
    SystemFontsService fonts{[this](char32_t codePoint) { return findSystemFont(codePoint); }, [this](const SystemFont& font) { return readSystemFont(font); }};
    VideoDecodersService videos{[this](std::shared_ptr<io::PackageReader> file, std::string_view path) { return openVideo(std::move(file), path); }};
    NativeCallsService nativeCalls{
        [this] { return nativePlugins; },
        [this](std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) { recordCall(id, method, paramsJson, buffers, views); },
        [this](std::uint64_t id) { cancelledCalls.push_back(id); },
        [this](std::string_view report) { errorReports.push_back(core::Json::parse(report)); }};
    ScreensService screens{[this](const ScreenRequest& request) { screenRequests.push_back(request); }, [this](std::uint64_t id) { cancelledScreens.push_back(id); }};
    SystemDisplaysService systemDisplays{
        [this] { return displays; },
        [this] { return Display::findHolding(displays, frame).id; },
        [this] { return unlistedDisplays; },
        [this](const std::function<void(SystemAnswer answer)>& callback) { answerEveryScreen(callback); },
        [this] { return frame; }};
    TextInputService textInputService{[this]() -> TextInput& { return platformInput; }};
    GamepadsService gamepadsService{{
        .poll = [this](std::span<input::GamepadState> states) { std::copy_n(gamepads.begin(), std::min(states.size(), gamepads.size()), states.begin()); },
        .motion = [this](input::GamepadMotion::Sensors sensors) { gamepadMotion = sensors; },
        .rumble = [this](std::size_t index, float low, float high, float seconds) { rumbles.push_back({.index = index, .low = low, .high = high, .seconds = seconds}); }}};
    ClipboardService clipboardService{{
        .write = [this](std::string_view value, const std::function<void(SystemAnswer answer)>& callback) { setClipboard(value, callback); },
        .text = [this] { return getClipboard(); },
        .read = [this](const std::function<void(SystemAnswer answer, std::string text)>& callback) { callback(clipboardAnswer, clipboardAnswer.state == SystemAnswer::State::Granted ? clipboard : std::string()); }}};
    OutputsService outputsService{{
        .open = [this](std::uint32_t number, std::string_view display, const Output::Options& options) { return openOutput(number, display, options); },
        .close = [this](std::uint32_t number) { closeOutput(number); },
        .report = [this](std::uint32_t number) { return outputReports.at(number); },
        .externalDisplays = [this](bool value) { externalDisplays = value; }}};
    DeviceScreenService deviceScreen{{
        .safeArea = [this] { return safeAreaInsets; },
        .orientation = [this] { return windowSize.y > windowSize.x ? Orientation::Portrait : Orientation::Landscape; },
        .lockOrientation = [this](Orientation value, std::function<void(SystemAnswer answer)> callback) { lockOrientation(value, callback); },
        .statusBar = [this](Window::StatusBar value) { statusBar = value; },
        .statusBarHeight = [this] { return statusBar == Window::StatusBar::Hidden ? 0.0F : statusBarHeight; },
        .systemGestures = [this](Window::SystemGestures value) { systemGestures = value; },
        .fold = [this] { return fold; },
        .cutouts = [this](std::vector<math::Rect>& cutouts) { cutouts.assign(screenCutouts.begin(), screenCutouts.end()); }}};
    DesktopService desktop{{
        .style = [this](const WindowStyle& value) { applyStyle(value); },
        .background = [](const math::Color&) {},
        .frame = [this](const math::Rect& value) { frame = value; },
        .passthrough = [this](Window::Passthrough mode, std::span<const math::Polygon::Outline> regions) { setPassthrough(mode, regions); },
        .drag = [this] { ++dragCount; },
        .watch = [] {},
        .update = [] {},
        .nativeWindow = [] { return HaylenNativeWindow{}; }}};
    // clang-format on
};

} // namespace haylen::platform
