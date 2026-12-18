#pragma once

#include <algorithm>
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

#include "gpu/NullDevice.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/AudioOutputClient.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/PixelDensityCap.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "platform/AccessibilityService.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/ContractTextInput.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/Host.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/NativeViews.hpp"
#include "platform/OutputReport.hpp"
#include "platform/OutputsService.hpp"
#include "platform/RuntimePlugin.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SharedTextInput.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemFontReader.hpp"
#include "platform/SystemFontsService.hpp"
#include "platform/SystemStateService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/VideoDecodersService.hpp"
#include "platform/headless/HeadlessBackgroundAudio.hpp"
#include "platform/headless/HeadlessCrashReports.hpp"
#include "platform/headless/HeadlessNetwork.hpp"
#include "platform/headless/HeadlessSystem.hpp"
#include "platform/headless/HeadlessTextInput.hpp"
#include "platform/headless/HeadlessTurnScreen.hpp"
#include "platform/headless/HeadlessUserData.hpp"

namespace haylen::platform {

// Host without a window or GPU. It drives the engine with the null GPU device so rendering, Lua and the frame loop run in tests.
class HeadlessHost final : public Host {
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

    explicit HeadlessHost(std::filesystem::path directory, math::Vec2 size = {1920.0F, 1080.0F});

    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept override {
        const gpu::Surface::Size size = getSurfaceSize();
        return {static_cast<float>(size.width), static_cast<float>(size.height)};
    }
    [[nodiscard]] float getDpiScale() const noexcept override {
        return dpiScale * PixelDensityCap::getShare(getSurfaceSize());
    }

    // Sets the pixels per window point of the headless screen, as a dense screen would, which the framebuffer keeps unless the pixel density cap lowers it.
    void setDpiScale(float value) noexcept {
        dpiScale = value;
    }

    // The size of the drawable and of the window, which the null device of the host takes when it is made and whenever the pixel density cap changes.
    [[nodiscard]] gpu::Surface::Size getSurfaceSize() const noexcept {
        return PixelDensityCap::apply(static_cast<int>(windowSize.x), static_cast<int>(windowSize.y), dpiScale, maxPixelDensity);
    }
    [[nodiscard]] float getMaxPixelDensity() const noexcept override {
        return maxPixelDensity;
    }
    void setMaxPixelDensity(float value) override {
        requireMaxPixelDensity(value);
        maxPixelDensity = value;
        followDrawable();
    }
    [[nodiscard]] bool isFullscreen() const noexcept override {
        return fullscreen;
    }
    [[nodiscard]] const Fullscreen& getFullscreenTarget() const noexcept {
        return fullscreenTarget;
    }
    [[nodiscard]] bool isResizable() const noexcept override {
        return resizable;
    }
    void setResizable(bool value) override {
        resizable = value;
    }
    void setTitle(std::string_view value) override {
        title = value;
    }
    void setCursor(Cursor value) override {
        cursor = value;
    }
    void setKeyboardVisible(bool value) override {
        textInput.setKeyboardVisible(value);
    }
    void requestQuit() override {
        quitRequested = true;
    }
    [[nodiscard]] bool canQuit() const noexcept override {
        return true;
    }

    // The headless screen turns with its framebuffer, like the screen of a phone.
    [[nodiscard]] Orientation getOrientation() const override {
        return windowSize.y > windowSize.x ? Orientation::Portrait : Orientation::Landscape;
    }

    // The headless screen has no fold until a test gives it one, as a foldable device reports it.
    void getCutouts(std::vector<math::Rect>& cutouts) const override {
        cutouts.assign(screenCutouts.begin(), screenCutouts.end());
    }

    // The cutouts of the screen that the headless window reports, in framebuffer pixels.
    void setCutouts(std::vector<math::Rect> value) {
        screenCutouts = std::move(value);
    }

    [[nodiscard]] std::optional<Fold> getFold() const override {
        return fold;
    }
    void setFold(std::optional<Fold> value) noexcept {
        fold = value;
    }

    // The headless screen has a status bar of the height a test gives it, which covers the top of the screen while it shows, like the status bar of a phone.
    [[nodiscard]] StatusBar getStatusBar() const noexcept override {
        return statusBar;
    }
    void setStatusBar(StatusBar value) override {
        statusBar = value;
    }
    [[nodiscard]] SystemGestures getSystemGestures() const noexcept override {
        return systemGestures;
    }
    void setSystemGestures(SystemGestures value) override {
        systemGestures = value;
    }
    [[nodiscard]] TextInput& getTextInput() noexcept override {
        return textInput;
    }
    [[nodiscard]] bool hasPointerDevice() const noexcept override {
        return systemClient.hasPointerDevice();
    }
    [[nodiscard]] bool hasKeyRepeats() const noexcept override {
        return systemClient.hasKeyRepeats();
    }
    [[nodiscard]] bool isScreenKeptOn() const noexcept override {
        return screenKeptOn;
    }
    [[nodiscard]] int getFrameRate() const noexcept override {
        return frameRate;
    }
    void setFrameRate(int value) override {
        requireFrameRate(value);
        frameRate = value;
    }
    [[nodiscard]] bool canBeTransparent() const noexcept override {
        return transparencySupported;
    }
    [[nodiscard]] bool isTransparent() const noexcept override {
        return transparent;
    }
    void setTransparent(bool value) override;
    [[nodiscard]] bool isDecorated() const noexcept override {
        return decorated;
    }
    void setDecorated(bool value) override {
        decorated = value;
    }
    [[nodiscard]] bool isAlwaysOnTop() const noexcept override {
        return alwaysOnTop;
    }
    void setAlwaysOnTop(bool value) override {
        alwaysOnTop = value;
    }
    [[nodiscard]] bool isShownInTaskbar() const noexcept override {
        return shownInTaskbar;
    }
    void setShowInTaskbar(bool value) override {
        shownInTaskbar = value;
    }
    [[nodiscard]] bool isFocusable() const noexcept override {
        return focusable;
    }
    void setFocusable(bool value) override {
        focusable = value;
    }
    [[nodiscard]] math::Rect getFrame() const override {
        return frame;
    }
    void setFrame(const math::Rect& value) override {
        frame = value;
    }
    [[nodiscard]] Passthrough getMousePassthrough() const noexcept override {
        return passthrough;
    }
    void setMousePassthrough(Passthrough mode, std::span<const math::Polygon::Outline> regions) override {
        passthrough = mode;
        passthroughRegions.assign(regions.begin(), regions.end());
    }
    void startDrag() override {
        ++dragCount;
    }
    // The displays of the headless desktop, which `setDisplays` changes.
    [[nodiscard]] const std::vector<Display>& getDisplays() const noexcept {
        return displays;
    }

    // Outputs open on the headless platform as the requests record them, unless `setOutputRefusal` refuses them, and tests report them with `setOutputReport` and the event `OutputChanged`.
    [[nodiscard]] bool hasExternalDisplays() const noexcept {
        return externalDisplays;
    }

    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice() override;

    // The null device of the app that runs, which tests read what the frames did from, while the host draws through it.
    [[nodiscard]] gpu::NullDevice& getGpu() const {
        return *gpu;
    }

    // Makes the devices of the apps that run instead of the null device, such as a real device that draws offscreen in the GPU tests.
    void setGpuDeviceMaker(std::function<std::unique_ptr<gpu::Device>()> maker) {
        gpuDeviceMaker = std::move(maker);
    }
    // Without an audio output the mixer has no device and mixes only when a test asks it to.
    [[nodiscard]] audio::Mixer::Setup getAudioSetup() const override {
        return {.device = audioOutput.isPresent(), .keepsTime = true, .output = audioOutput};
    }

    // Provides the audio output of a test, before the plugins of the process start, whose playbacks the mixers of the engines open their devices through, which simulates an output that plays, refuses or never answers.
    void setAudioOutput(AudioOutputClient value) noexcept {
        audioOutput = value;
    }
    [[nodiscard]] bool isFrameTransparent() const noexcept override;

    [[nodiscard]] bool isTakingFrames() const noexcept override {
        return takingFrames;
    }

    // Makes the window take frames or not, the way a Wayland compositor that holds its frame callbacks or suspends the window takes none.
    void setTakingFrames(bool value) noexcept {
        takingFrames = value;
    }
    // Keeps the user data from the apps that start afterwards with the sentence, as a web page whose user data another tab holds does, or gives it back with an empty text.
    void setUserDataRefusal(std::string value) {
        userData.setRefusal(std::move(value));
    }
    [[nodiscard]] math::Insets getSafeAreaInsets() const override {
        return safeAreaInsets;
    }
    [[nodiscard]] float getStatusBarHeight() const override {
        return statusBar == StatusBar::Hidden ? 0.0F : statusBarHeight;
    }
    [[nodiscard]] math::Insets getReservedInsets() const override {
        return nativeViews.getReservedInsets();
    }
    [[nodiscard]] bool isAppCovered() const override {
        return nativeViews.isAppCovered();
    }

    // Every socket of the headless platform reads the reason a test set, the way a platform explains a socket it blocked.

    // The kernel of the process of the host, which every engine of the host shares, as the engines of a process share its kernel.
    [[nodiscard]] core::Kernel& getKernel() noexcept override {
        return kernel;
    }
    [[nodiscard]] DevelopmentSession* getDevelopmentSession() const noexcept override {
        return developmentSession.get();
    }
    [[nodiscard]] bool canHaltFrames() const noexcept override {
        return haltable;
    }
    // No person watches a headless app, so a halt whose client never lets it go on ends at a bound instead of holding a test forever.
    [[nodiscard]] bool pumpHaltedEvents() override {
        ++haltedPumps;
        return finishingHalts || haltedPumps > kMaxHaltedPumps;
    }

    // Whether the debugger may halt the frames, which a test turns off to play a web page, and whether the platform asks a halted frame to finish, as a quit does.
    void setHaltable(bool value) noexcept {
        haltable = value;
    }
    void setFinishingHalts(bool value) noexcept {
        finishingHalts = value;
    }

    // How often the debugger kept the platform responsive while it halted.
    [[nodiscard]] int getHaltedPumps() const noexcept {
        return haltedPumps;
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

    // Plays the apps of this host in development from now on, with a session that scans the package folder when one is given, the way the player does with "--dev", and that connects to a development server when its address is given.
    void enableDevelopment(std::optional<std::filesystem::path> folder = std::nullopt, std::string server = {}) {
        developmentSession = std::make_unique<DevelopmentSession>(*this, std::move(folder), std::move(server));
    }

    // Takes the development session of the next app and hands back the one of the app before it, such as when a launched app plays with a session of its own, or with none, while the app that launched it keeps its own for its return.
    [[nodiscard]] std::unique_ptr<DevelopmentSession> exchangeDevelopmentSession(std::unique_ptr<DevelopmentSession> value) noexcept {
        return std::exchange(developmentSession, std::move(value));
    }

    // Resizes the window in pixels, whose drawable the pixel density cap may shrink and the null device of the host follows.
    void resize(math::Vec2 size) {
        windowSize = size;
        followDrawable();
    }
    void setSafeAreaInsets(const math::Insets& value) noexcept {
        safeAreaInsets = value;
    }
    void setStatusBarHeight(float value) noexcept {
        statusBarHeight = value;
    }
    void setGamepad(std::size_t index, input::GamepadState state) {
        gamepads.at(index) = std::move(state);
    }
    void setPointerDevice(bool value) noexcept {
        system.setPointerDevice(value);
    }

    // Makes the keyboard of the headless platform report presses and releases alone, as the hardware keyboards of iPhones and iPads do, for the UIs that the engine creates afterwards.
    void setKeyRepeats(bool value) noexcept {
        system.setKeyRepeats(value);
    }

    // Opens the headless window with the samples of `window.sampleCount` of `haylen.json`, which the null device then draws the window with.
    void setWindowSampleCount(int value) noexcept {
        windowSamples = value;
    }

    // Opens the headless window able to be transparent, and transparent, the way `window.transparent` of `haylen.json` opens a real one.
    void setTransparencySupported(bool value) noexcept {
        transparencySupported = value;
        transparent = value;
    }
    // Stands for a browser that knows of more screens than the page sees.
    void setUnlistedDisplays(bool value) noexcept {
        unlistedDisplays = value;
    }

    // The answer of the person to the next requests to see every screen.
    void setEveryScreenAnswer(SystemAnswer value) {
        everyScreenAnswer = std::move(value);
    }

    void setDisplays(std::vector<Display> value) {
        displays = std::move(value);
    }

    // An output that the app asked the headless platform to open.
    struct OutputRequest {
        std::uint32_t number = 0;
        std::string display;
        Output::Options options;
    };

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

    // The sentence that the headless platform refuses the outputs that open next with, where an empty one opens them.
    void setOutputRefusal(std::string value) {
        outputRefusal = std::move(value);
    }

    // How the headless window answers fullscreen, the modes of the mouse and keeping the screen on, at once, the way a browser refuses them without an input of the person.
    void setWindowAnswer(SystemAnswer value) {
        windowAnswer = std::move(value);
    }

    // Keeps the answer of the next mode of the mouse until `answerHeldMouseMode` gives it, the way a browser answers a lock of the pointer only once the person clicks.
    void holdMouseModeAnswer() noexcept {
        holdingMouseModeAnswer = true;
    }
    void answerHeldMouseMode(SystemAnswer value) {
        std::exchange(heldMouseModeAnswer, {})(std::move(value));
    }

    // Runs the process without native parts of plugins, as a platform without them does, before the plugins of the process start.
    void removeNativeParts() noexcept {
        nativeParts = false;
    }

    // The ids of the plugins whose native part the headless platform reports as loaded.
    void setNativePlugins(std::vector<std::string> value) {
        nativePlugins = std::move(value);
    }

    // What the headless system reports to the apps that start after the change. It starts as a desktop of the operating system the tests run on.
    void setSystemInfo(SystemInfo value) {
        system.setInfo(std::move(value));
    }

    // Change the theme, the battery, the power saving, the time zone, the accessibility settings and the languages from any thread, the way platform services report them. The engine publishes the change at its next frame.
    void setTheme(Theme value) {
        systemState.reportTheme(value);
    }
    void setBattery(const Battery& value) {
        systemState.reportBattery(value);
    }
    void setPowerSaving(std::optional<bool> value) {
        systemState.reportPowerSaving(value);
    }
    void setThermalState(ThermalState value) {
        systemState.reportThermalState(value);
    }
    void setTimeZone(std::string value) {
        systemState.reportTimeZone(std::move(value));
    }
    void setAccessibilitySettings(const AccessibilitySettings& value) {
        systemState.reportAccessibilitySettings(value);
    }
    void setLanguages(std::span<const std::string> value) {
        systemState.reportLanguages(value);
    }

    // Decodes the video files of the apps that open videos from now on, from a worker of the I/O pool, the way the decoder of a platform does.
    using VideoOpener = std::function<std::unique_ptr<NativeVideoDecoder>(std::shared_ptr<io::PackageReader> file, std::string_view path)>;
    void setVideoOpener(VideoOpener value) {
        videoOpener = std::move(value);
    }

    // Makes the face of the file a font of the system that draws the code points, before the app looks any of them up from the I/O pool.
    void addSystemFont(std::u32string_view codePoints, const std::filesystem::path& file, int face = 0) {
        systemFonts.push_back({.font = {.name = file.string() + "#" + std::to_string(face), .file = file, .face = face}, .codePoints = {codePoints.begin(), codePoints.end()}});
    }

    // How many code points the engine looked up and how many font files it read.
    [[nodiscard]] int getSystemFontLookups() const noexcept {
        return systemFontLookups;
    }
    [[nodiscard]] int getSystemFontReads() const noexcept {
        return systemFontReads;
    }

    // Whether the headless platform wants the tree of accessible elements, as a platform does while a screen reader runs.
    void setAccessibilityTreeWanted(bool value) noexcept {
        accessibilityWanted = value;
    }

    // Whether the app that starts next declared to the system that it plays audio in the background. The headless platform keeps every app running in the background, as a desktop does, until a test says otherwise.
    void setBackgroundAudioDeclared(bool value) noexcept {
        backgroundAudio.setDeclared(value);
    }

    // Whether the app that started last plays audio in the background, as it told the platform.
    [[nodiscard]] bool isBackgroundAudio() const noexcept {
        return backgroundAudio.isEnabled();
    }

    // The trees of accessible elements and the announcements the engine handed the headless platform, in order.
    [[nodiscard]] const std::vector<AccessibilityTree>& getAccessibilityTrees() const noexcept {
        return accessibilityTrees;
    }
    [[nodiscard]] const std::vector<Announcement>& getAnnouncements() const noexcept {
        return announcements;
    }

    // The answer of every write and read of the clipboard, which a browser or the person may refuse on a real device.
    void setClipboardAnswer(SystemAnswer value) {
        clipboardAnswer = std::move(value);
    }

    // The clipboard of the headless platform, which keeps the text unless the test refuses it, the way a browser refuses a page, and answers at once.
    void setClipboard(std::string_view value, const std::function<void(SystemAnswer answer)>& callback) {
        if (clipboardAnswer.state == SystemAnswer::State::Granted) {
            clipboard = value;
        }

        callback(clipboardAnswer);
    }
    [[nodiscard]] std::string getClipboard() const {
        return clipboard;
    }

    // The motion sensors that run now on the gamepads of the headless host.
    [[nodiscard]] input::GamepadMotion::Sensors getGamepadMotion() const noexcept {
        return gamepadMotion;
    }

    // What the failures of the sockets that open after the change end with, the way a platform reports what the project of the app lacks for network access.
    void setNetworkRequirement(std::string value) noexcept {
        network.setRequirement(std::move(value));
    }

    // The native views of the headless screen, which tests reserve edges and cover the app with from any thread, the way native code does. They outlive the engines a test restarts on this host.
    [[nodiscard]] NativeViews& getNativeViews() noexcept {
        return nativeViews;
    }

    [[nodiscard]] const std::string& getTitle() const noexcept {
        return title;
    }
    [[nodiscard]] Cursor getCursor() const noexcept {
        return cursor;
    }
    // The text input of the platform under the one that the engine shares, which records what reaches it.
    [[nodiscard]] HeadlessTextInput& getPlatformTextInput() noexcept {
        return platformInput;
    }

    // Whether the platform shows the plain keyboard, as the last field that it edits.
    [[nodiscard]] bool isKeyboardVisible() const noexcept {
        return platformInput.isEditing() && platformInput.getPublished().back().id == TextInput::kKeyboardField;
    }
    [[nodiscard]] bool isQuitRequested() const noexcept {
        return quitRequested;
    }
    [[nodiscard]] Orientation getOrientationLock() const noexcept {
        return orientationLock;
    }
    void setWindowShapeFree(bool value) noexcept {
        turnScreen.setWindowShapeFree(value);
    }
    void setWindowFillingScreen(bool value) noexcept {
        turnScreen.setWindowFillingScreen(value);
    }

    // What the turn screen shows while the engine covers the window with it.
    [[nodiscard]] const std::optional<TurnScreenClient::Request>& getTurnScreen() const noexcept {
        return turnScreen.getShown();
    }
    [[nodiscard]] int getPersistCount() const noexcept {
        return userData.getPersists();
    }
    [[nodiscard]] const std::vector<PlatformCall>& getPlatformCalls() const noexcept {
        return platformCalls;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& getCancelledCalls() const noexcept {
        return cancelledCalls;
    }
    [[nodiscard]] const std::vector<math::Polygon::Outline>& getPassthroughRegions() const noexcept {
        return passthroughRegions;
    }
    [[nodiscard]] int getDragCount() const noexcept {
        return dragCount;
    }

    // The JSON reports of the errors that stopped the apps of this host, in order.
    [[nodiscard]] const std::vector<core::Json>& getErrorReports() const noexcept {
        return errorReports;
    }

    [[nodiscard]] const std::vector<Rumble>& getRumbles() const noexcept {
        return rumbles;
    }

    // The screens the engine opened on the headless platform and the ids of those it gave up, which tests end through `ScreenRelay::finish` the way native code does.
    [[nodiscard]] const std::vector<ScreenRequest>& getScreenRequests() const noexcept {
        return screenRequests;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& getCancelledScreens() const noexcept {
        return cancelledScreens;
    }

    // Starts the plugins of the process before the first engine, the plugin of the headless runtime first and then the plugins that the function adds, as the process of a platform does.
    void launchProcess(const std::function<void(core::PluginSet& process)>& configure = {}) {
        core::PluginSet process(kernel);
        process.addBuiltIn(createRuntimePlugin());
        if (configure) {
            configure(process);
        }

        kernel.configure(std::move(process));
        kernel.launch(core::Kernel::Phase::Ready);
    }

    // The report file and the context that the engine handed the reports of native crashes.
    [[nodiscard]] const HeadlessCrashReports& getCrashReports() const noexcept {
        return crashReports;
    }

  protected:
    void applyFullscreen(bool value, std::function<void(SystemAnswer answer)> callback) override {
        if (windowAnswer.state == SystemAnswer::State::Granted) {
            fullscreen = value;
            fullscreenTarget = {};
        }

        callback(windowAnswer);
    }

    // Goes fullscreen like a desktop, on the display and in the mode of the target, which `getFullscreenTarget` reports.
    void applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) override;

    void applyMouseMode(MouseMode, std::function<void(SystemAnswer answer)> callback) override {
        if (std::exchange(holdingMouseModeAnswer, false)) {
            heldMouseModeAnswer = std::move(callback);
            return;
        }

        callback(windowAnswer);
    }

    void applyKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) override {
        if (windowAnswer.state == SystemAnswer::State::Granted) {
            screenKeptOn = value;
        }

        callback(windowAnswer);
    }

    void applyOrientationLock(Orientation value, std::function<void(SystemAnswer answer)> callback) override {
        if (windowAnswer.state == SystemAnswer::State::Granted) {
            orientationLock = value;
        }

        callback(windowAnswer);
    }

  private:
    [[nodiscard]] std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) {
        outputRequests.push_back({.number = number, .display = std::string(display), .options = options});
        if (outputRefusal.empty()) {
            outputReports[number] = {};
        }

        return outputRefusal;
    }
    void closeOutput(std::uint32_t number) {
        outputReports.erase(number);
        closedOutputs.push_back(number);
        surfacesAtClose.push_back(gpu != nullptr ? gpu->getAddedSurfaces().size() : 0);
    }

    // Answers with the answer that `setEveryScreenAnswer` gave, and a granted answer lists every display.
    void answerEveryScreen(const std::function<void(SystemAnswer answer)>& callback) {
        if (everyScreenAnswer.state == SystemAnswer::State::Granted) {
            unlistedDisplays = false;
        }

        callback(everyScreenAnswer);
    }

    // The plugin of the headless runtime, which provides the services of the capabilities that the headless platform keeps for the tests, such as the system, the user data, the audio of apps in the background, the reports of native crashes, the network, the turn screen, the screen reader, the fonts of the system, the decoder of video files, the native parts of plugins with their screens and answers, the displays of its desktop, the clipboard, the controllers, the text input, the outputs of the app on other displays, and the audio output of a test. The plugins of the process of the host take it first.
    [[nodiscard]] std::unique_ptr<core::Plugin> createRuntimePlugin() {
        auto plugin = std::make_unique<RuntimePlugin>("headless");
        plugin->provide(system);
        plugin->provide(userData);
        plugin->provide(systemState);
        plugin->provide(backgroundAudio);
        plugin->provide(crashReports);
        plugin->provide(network);
        plugin->provide(turnScreen);
        plugin->provide(screenReader);
        plugin->provide(fonts);
        plugin->provide(videos);
        plugin->provide(nativeReplies);
        plugin->provide(systemDisplays);
        plugin->provide(clipboardService);
        plugin->provide(gamepadsService);
        plugin->provide(textInputService);
        plugin->provide(outputsService);
        if (nativeParts) {
            plugin->provide(nativeCalls);
            plugin->provide(screens);
        }

        if (audioOutput.isPresent()) {
            plugin->provide(port::Provision{.service = AudioOutputClient::kName, .object = audioOutput.getObject(), .provider = nullptr});
        }

        return plugin;
    }

    // The headless platform has no decoder of video files until a test gives it one.
    [[nodiscard]] std::unique_ptr<NativeVideoDecoder> openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) const {
        if (!videoOpener) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(VideoDecodersClient::kAbsent));
        }

        return videoOpener(std::move(file), path);
    }

    void followDrawable();
    void recordCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);

    // The headless platform has no font of the system until a test gives it one, which draws the code points the test names from a font file.
    [[nodiscard]] std::optional<SystemFont> findSystemFont(char32_t codePoint) {
        ++systemFontLookups;

        for (const TestSystemFont& font : systemFonts) {
            if (font.codePoints.contains(codePoint)) {
                return font.font;
            }
        }

        return std::nullopt;
    }
    [[nodiscard]] std::vector<std::uint8_t> readSystemFont(const SystemFont& font) {
        ++systemFontReads;
        return SystemFontReader::read(font);
    }

    HeadlessBackgroundAudio backgroundAudio;
    HeadlessCrashReports crashReports;
    HeadlessNetwork network;
    HeadlessTurnScreen turnScreen;
    void showAccessibilityTree(std::span<const AccessibilityElement> elements, std::uint64_t focused) {
        accessibilityTrees.push_back({.elements = {elements.begin(), elements.end()}, .focused = focused});
    }

    void announce(std::string_view text, bool interrupt) {
        announcements.push_back({.text = std::string(text), .interrupt = interrupt});
    }

    // clang-format off
    AccessibilityService screenReader{
        [this] { return accessibilityWanted; },
        [this](std::span<const AccessibilityElement> elements, std::uint64_t focused) { showAccessibilityTree(elements, focused); },
        [this](std::string_view text, bool interrupt) { announce(text, interrupt); }
    };
    // clang-format on
    HeadlessSystem system;
    SystemClient systemClient = system.getClient();
    HeadlessUserData userData;
    SystemStateService systemState;
    SystemFontsService fonts{[this](char32_t codePoint) { return findSystemFont(codePoint); }, [this](const SystemFont& font) { return readSystemFont(font); }};
    VideoDecodersService videos{[this](std::shared_ptr<io::PackageReader> file, std::string_view path) { return openVideo(std::move(file), path); }};
    core::Kernel kernel;
    gpu::NullDevice* gpu = nullptr;
    std::function<std::unique_ptr<gpu::Device>()> gpuDeviceMaker;
    math::Vec2 windowSize;
    float dpiScale = 1.0F;
    float maxPixelDensity = 0.0F;
    math::Insets safeAreaInsets{};
    StatusBar statusBar = StatusBar::Hidden;
    SystemGestures systemGestures = SystemGestures::System;
    float statusBarHeight = 0.0F;
    std::optional<Fold> fold;
    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepads{};
    std::vector<PlatformCall> platformCalls;
    std::vector<std::uint64_t> cancelledCalls;
    NativeViews nativeViews;
    std::vector<std::string> nativePlugins;
    std::vector<core::Json> errorReports;
    std::vector<Rumble> rumbles;
    input::GamepadMotion::Sensors gamepadMotion;
    std::vector<AccessibilityTree> accessibilityTrees;
    std::vector<Announcement> announcements;
    bool accessibilityWanted = false;
    VideoOpener videoOpener;

    struct TestSystemFont {
        SystemFont font;
        std::unordered_set<char32_t> codePoints;
    };
    std::vector<TestSystemFont> systemFonts;
    std::atomic<int> systemFontLookups = 0;
    std::atomic<int> systemFontReads = 0;
    std::vector<ScreenRequest> screenRequests;
    std::vector<std::uint64_t> cancelledScreens;

    // The headless platform records the calls, the screens and the reports that reach the native parts of its plugins, which tests answer through `BridgeRelay` and `ScreenRelay` the way native code does.
    // clang-format off
    NativeCallsService nativeCalls{
        [this] { return nativePlugins; },
        [this](std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) { recordCall(id, method, paramsJson, buffers, views); },
        [this](std::uint64_t id) { cancelledCalls.push_back(id); },
        [this](std::string_view report) { errorReports.push_back(core::Json::parse(report)); }};
    ScreensService screens{[this](const ScreenRequest& request) { screenRequests.push_back(request); }, [this](std::uint64_t id) { cancelledScreens.push_back(id); }};
    // clang-format on
    NativeRepliesService nativeReplies;
    bool nativeParts = true;
    static constexpr int kMaxHaltedPumps = 2000;

    std::unique_ptr<DevelopmentSession> developmentSession;
    bool haltable = true;
    bool finishingHalts = false;
    int haltedPumps = 0;
    bool launched = false;
    std::string launchReason = std::string(kWindowLaunchReason);
    std::vector<std::string> launchArguments;
    bool nativeAccess = true;
    AudioOutputClient audioOutput;
    SystemAnswer clipboardAnswer{.state = SystemAnswer::State::Granted};

    // The headless desktop is one 1920 by 1080 display at 60 frames per second whose work area leaves a 40 point taskbar at the bottom, with the window at the top left corner of it.
    std::vector<Display> displays{{.id = "headless", .name = "headless", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 0.0F, 1920.0F, 1040.0F}, .scale = 1.0F, .refreshRate = 60.0F, .primary = true, .modes = {{.width = 1920, .height = 1080, .refreshRate = 60.0F, .scale = 1.0F}, {.width = 1280, .height = 720, .refreshRate = 60.0F, .scale = 1.0F}}}};
    bool unlistedDisplays = false;
    SystemAnswer everyScreenAnswer{.state = SystemAnswer::State::Granted};

    // The window is on the display that holds most of its frame, like a desktop window.
    // clang-format off
    SystemDisplaysService systemDisplays{
        [this] { return displays; },
        [this] { return Display::findHolding(displays, frame).id; },
        [this] { return unlistedDisplays; },
        [this](const std::function<void(SystemAnswer answer)>& callback) { answerEveryScreen(callback); },
        [this] { return frame; }};
    // clang-format on
    bool externalDisplays = false;
    SystemAnswer windowAnswer{.state = SystemAnswer::State::Granted};
    std::vector<math::Rect> screenCutouts;
    Fullscreen fullscreenTarget;
    std::vector<OutputRequest> outputRequests;
    std::vector<std::uint32_t> closedOutputs;
    std::vector<std::size_t> surfacesAtClose;
    std::unordered_map<std::uint32_t, OutputReport> outputReports;
    std::string outputRefusal;
    math::Rect frame;
    std::vector<math::Polygon::Outline> passthroughRegions;
    Passthrough passthrough = Passthrough::Off;
    int dragCount = 0;
    HeadlessTextInput platformInput;
    TextInputService textInputService{[this]() -> TextInput& { return platformInput; }};
    ContractTextInput contractInput{textInputService.getClient()};
    SharedTextInput textInput{contractInput};
    std::string title;
    std::string clipboard;

    // clang-format off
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
    // clang-format on
    Cursor cursor = Cursor::Default;
    Orientation orientationLock = Orientation::Any;
    bool fullscreen = false;
    bool resizable = true;
    bool holdingMouseModeAnswer = false;
    std::function<void(SystemAnswer answer)> heldMouseModeAnswer;
    bool quitRequested = false;
    bool screenKeptOn = false;
    int frameRate = 0;
    bool transparencySupported = false;
    int windowSamples = 1;
    bool transparent = false;
    bool takingFrames = true;
    bool decorated = true;
    bool alwaysOnTop = false;
    bool shownInTaskbar = true;
    bool focusable = true;
};

} // namespace haylen::platform
