#pragma once

#include <array>
#include <atomic>
#include <chrono>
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

#include "gpu/NullDevice.hpp"
#include "haylen/audio/OutputClient.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/AudioRouteClient.hpp"
#include "haylen/platform/Battery.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeHandlesClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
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
#include "platform/ClipboardService.hpp"
#include "platform/DesktopService.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "platform/OutputReport.hpp"
#include "platform/OutputsService.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemVideoDecodersService.hpp"
#include "platform/TextInputService.hpp"
#include "runtime/AccessibilityService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/SharedContainerService.hpp"
#include "runtime/SystemFontsService.hpp"
#include "runtime/cldr/Formatter.hpp"
#include "runtime/headless/BackgroundAudio.hpp"
#include "runtime/headless/CrashReports.hpp"
#include "runtime/headless/Network.hpp"
#include "runtime/headless/System.hpp"
#include "runtime/headless/TextInput.hpp"
#include "runtime/headless/TurnScreen.hpp"
#include "runtime/headless/UserData.hpp"
#include "runtime/headless/WindowService.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::io {}

namespace haylen::platform {
class Package;
}

namespace haylen::platform::headless {

// The device of the headless runtime, a desktop without a screen, a GPU or a sound device that the runtime provides as the services of its platform, so the player and the service window of every app run on it as they run on a real device. Its window draws through the null GPU device, which the API `port` makes, and records what each frame did. It records what the engine asks of the platform, which the test device of the engine tests reads back, and that device also changes what the platform reports.
class Device : public NativeWindow {
  public:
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

    // A rumble of a gamepad that the engine asked for.
    struct Rumble {
        std::size_t index = 0;
        float low = 0.0F;
        float high = 0.0F;
        float seconds = 0.0F;
    };

    // A tree of accessible elements the engine handed the platform for the window or an output, with how many elements the update that made it changed.
    struct AccessibilityTree {
        std::uint32_t output = 0;
        std::vector<AccessibilityElement> elements{};
        std::uint64_t focused = 0;
        std::size_t changed = 0;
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
    explicit Device(std::filesystem::path directory, math::Vec2 size = {1920.0F, 1080.0F});

    // The runtime `haylen.platform.headless` of the process that plays on the device, which provides the services of the device, makes the application of every app with the first function, adds the plugins of the process with the second one, the plugins of the contract that every engine adds after the built-ins with the third one and the native libraries that the app links in with the fourth one.
    [[nodiscard]] Process::Runtime getRuntime(std::function<std::unique_ptr<core::Application>()> createApplication = &core::Application::create, std::function<void(core::PluginSet& set)> configureProcess = &core::Application::configureProcess, std::function<std::span<const core::AppPlugins::Entry>()> appPlugins = &core::AppPlugins::getEntries, std::function<void(NativeLibraries& libraries)> nativeLibraries = &AppNativeLibraries::add);

    // The package that the player plays when its command line names none, as the bundled package of an app.
    void setPackage(std::shared_ptr<io::Package> value) {
        package = std::move(value);
    }

    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage();

    // The size of the drawable and of the window, which the pixel density cap may shrink.
    [[nodiscard]] gpu::Surface::Size getSurfaceSize() const noexcept;
    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept;
    [[nodiscard]] float getDpiScale() const noexcept;

    // Resizes the window in pixels, whose drawable the pixel density cap may shrink, and tells the app, as a window that the person resizes does.
    void resize(math::Vec2 size);

    // Makes the devices of the apps that run instead of the null device, such as a real device that draws offscreen in the GPU tests.
    void setGpuDeviceMaker(std::function<std::unique_ptr<gpu::Device>()> maker) {
        gpuDeviceMaker = std::move(maker);
    }

    // Whether the window fills the screen, whether the app closed it and whether it is transparent, as the engine asked for them.
    [[nodiscard]] bool isFullscreen() const noexcept {
        return fullscreen;
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }
    [[nodiscard]] bool isTransparent() const noexcept {
        return style.transparent;
    }

    // Where the window is on the desktop, which the person moves and which follows what the app asks for.
    [[nodiscard]] math::Rect2D getFrame() const noexcept {
        return frame;
    }

    // Whether the window takes frames, which a window that a Wayland compositor holds or suspends does not.
    [[nodiscard]] bool isTakingFrames() const noexcept {
        return takingFrames;
    }

    // The events of the engine that native listeners heard, in order.
    [[nodiscard]] const std::vector<NativeDelivery>& getNativeDeliveries() const noexcept {
        return nativeDeliveries;
    }

    // The JSON reports of the errors that stopped the apps of the device, in order.
    [[nodiscard]] const std::vector<core::Json>& getErrorReports() const noexcept {
        return errorReports;
    }

    // The clipboard keeps the text unless its answer refuses it, the way a browser refuses a page, and answers at once.
    void setClipboard(std::string_view value, const std::function<void(SystemAnswer answer)>& callback);
    [[nodiscard]] std::string getClipboard() const {
        return clipboard;
    }

    // What the window service of the device answers, which `WindowService` hands to the engine.
    void openWindowFor(gpu::Api value);
    [[nodiscard]] gpu::Api getWindowApi() const noexcept {
        return api;
    }
    void closeSurface() noexcept {
        api = gpu::Api::None;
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
    // The time between two refreshes of the display of the device.
    static constexpr std::chrono::nanoseconds kRefresh{16'666'667};

    // Offers the frame driver of the process the frame of the next refresh of the display, which comes `kRefresh` after the one before on a clock of the device, so every run offers the same frames whatever the machine, and plays the frame that the driver starts. Returns whether a frame played.
    bool refresh();

    // The frame rate that the app asks for with `window.frameRate`, or 0 for the refresh of the display.
    [[nodiscard]] int getFrameRate() const noexcept {
        return frameRate;
    }
    void setFrameRate(int value) noexcept {
        frameRate = value;
    }
    void setMaxPixelDensity(float value) noexcept {
        maxPixelDensity = value;
    }

  protected:
    [[nodiscard]] bool queryOpen() const noexcept override {
        return api != gpu::Api::None;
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
        explicit GpuDevices(Device& owner) noexcept : device(owner) {}

        [[nodiscard]] bool prepare(const gpu::DeviceOptions& options) override;
        [[nodiscard]] std::unique_ptr<gpu::Device> create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) override;

      private:
        Device& device;
    };

    // Provides a service of the device, which outlives the process that provides it.
    template <typename T> [[nodiscard]] static port::Provision borrow(T& provider) {
        return {.service = decltype(provider.getClient())::kName, .object = provider.getObject(), .provider = nullptr};
    }

    void provide(RuntimePlugin& runtime);
    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options);
    [[nodiscard]] std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options);
    void closeOutput(std::uint32_t number);
    void answerEveryScreen(const std::function<void(SystemAnswer answer)>& callback);
    void lockOrientation(Orientation value, const std::function<void(SystemAnswer answer)>& callback);
    void applyStyle(const WindowStyle& value);
    void setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions);
    [[nodiscard]] std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) const;
    void recordCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);
    [[nodiscard]] std::optional<SystemFont> findSystemFont(char32_t codePoint);
    [[nodiscard]] std::vector<std::uint8_t> readSystemFont(const SystemFont& font);
    void showAccessibilityTree(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    // Adds the children of an element in the order that a reader moves through them, each with its bounds on the screen, and their children after each.
    static void addAccessibilityElements(const AccessibilityElements& elements, std::uint64_t parent, std::vector<AccessibilityElement>& placed);
    void announce(std::string_view text, bool interrupt);

    static constexpr int kMaxHaltedPumps = 2000;

  protected:
    struct TestSystemFont {
        SystemFont font;
        std::unordered_set<char32_t> codePoints;
    };

    std::shared_ptr<io::Package> package;
    core::LifetimeSource gpuOwner;
    gpu::NullDevice* gpu = nullptr;
    std::function<std::unique_ptr<gpu::Device>()> gpuDeviceMaker;
    gpu::Api api = gpu::Api::None;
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
    std::chrono::nanoseconds refreshTime{0};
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
    std::vector<math::Rect2D> screenCutouts;
    bool screenRound = false;
    Ambient ambient;
    WindowStyle style;
    math::Rect2D frame;
    Window::Passthrough passthrough = Window::Passthrough::Off;
    std::vector<math::Polygon2D::Outline> passthroughRegions;
    int dragCount = 0;
    DesktopClient::Limits windowLimits{};
    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepads{};
    input::GamepadMotion::Sensors gamepadMotion;
    std::vector<Rumble> rumbles;
    std::vector<PlatformCall> platformCalls;
    std::vector<std::uint64_t> cancelledCalls;
    std::vector<std::string> nativePlugins;
    std::vector<core::Json> errorReports;
    std::vector<NativeDelivery> nativeDeliveries;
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
    audio::OutputClient audioOutput;
    AudioRouteClient audioRoute;
    NativeViewsClient nativeViews;
    NativeHandlesClient nativeHandles;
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

    // What the parts of the device report, which a device that a test drives changes.
    System::State systemState;
    std::string userDataRefusal;
    bool backgroundAudioDeclared = true;
    std::string networkRequirement;
    TurnScreen::Shape windowShape;
    bool nativeTextInput = false;

    System system{systemState};
    UserData userData;
    BackgroundAudio backgroundAudio{backgroundAudioDeclared};
    CrashReports crashReports;
    Network network{networkRequirement};
    TurnScreen turnScreen{windowShape};
    TextInput platformInput{nativeTextInput};

  private:
    WindowService windowService{*this};
    SharedContainerService appGroups{[this](std::string_view group) { return userData.getFolder() / "app-groups" / std::string(group); }};

    // clang-format off
    AccessibilityService screenReader{
        [this] { return accessibilityWanted; },
        [this](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { showAccessibilityTree(0, elements, changes); },
        [this](std::string_view text, bool interrupt) { announce(text, interrupt); },
        AccessibilityService::LiveRegions::Platform,
        {
            .wanted = [this](std::uint32_t) { return accessibilityWanted; },
            .show = [this](std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { showAccessibilityTree(output, elements, changes); },
        }
    };
    SystemFontsService fonts{[this](char32_t codePoint) { return findSystemFont(codePoint); }, [this](const SystemFont& font) { return readSystemFont(font); }};
    cldr::Formatter formatter;
    SystemVideoDecodersService videos{[this](std::shared_ptr<io::PackageReader> file, std::string_view path) { return openVideo(std::move(file), path); }};
    NativeCallsService nativeCalls{
        [this] { return nativePlugins; },
        [this](std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) { recordCall(id, method, paramsJson, buffers, views); },
        [this](std::uint64_t id) { cancelledCalls.push_back(id); },
        [this](std::string_view event, std::string_view payload) { nativeDeliveries.push_back({.event = std::string(event), .payload = core::Json::parse(payload)}); },
        [this](std::string_view report) { errorReports.push_back(core::Json::parse(report)); }};
    ScreensService screens{[this](const ScreenRequest& request) { screenRequests.push_back(request); }, [this](std::uint64_t id) { cancelledScreens.push_back(id); }};
    SystemDisplaysService systemDisplays{
        [this] { return displays; },
        [this] { return Display::findHolding(displays, frame).id; },
        [this] { return unlistedDisplays; },
        [this](const std::function<void(SystemAnswer answer)>& callback) { answerEveryScreen(callback); },
        [this] { return frame; }};
    TextInputService textInputService{[this]() -> platform::TextInput& { return platformInput; }};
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
        .cutouts = [this](std::vector<math::Rect2D>& cutouts) { cutouts.assign(screenCutouts.begin(), screenCutouts.end()); },
        .round = [this] { return screenRound; },
        .ambient = [this] { return ambient; }}};
    DesktopService desktop{{
        .style = [this](const WindowStyle& value) { applyStyle(value); },
        .background = [](const math::Color&) {},
        .frame = [this](const math::Rect2D& value) { frame = value; },
        .passthrough = [this](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) { setPassthrough(mode, regions); },
        .drag = [this] { ++dragCount; },
        .limits = [this] { return windowLimits; },
        .watch = [] {},
        .update = [] {}}};
    // clang-format on
};

} // namespace haylen::platform::headless
