#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/BackgroundAudioClient.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/FoldSimulation.hpp"
#include "haylen/platform/NativeCallsClient.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/OutputsClient.hpp"
#include "haylen/platform/SafeAreaSimulation.hpp"
#include "haylen/platform/plugins/NativePlugin.hpp"
#include "platform/SafeAreaService.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::graphics {
class FrameComposer;
}

namespace haylen::core {
struct EngineState;
}

namespace haylen::platform {

class Accessibility;
class Bridge;
class Displays;
class NativeEventForwarder;
class NativeOverlays;
class Outputs;
class Screens;
class System;

// The side of one engine that faces the platform: the services of the platform that the engine owns, the state of the app with its focus, covers and window, the sound in the background, the news of the window and of the system that the app hears as events, the links, the safe area, the fold, the cutouts, the status bar and the turn screen.
class EnginePlatform final {
  public:
    // Makes the services of the platform once the GPU device, the job system and the event bus of the engine exist.
    EnginePlatform(core::Engine& owner, core::EngineState& engineState);
    ~EnginePlatform();

    EnginePlatform(const EnginePlatform&) = delete;
    EnginePlatform& operator=(const EnginePlatform&) = delete;

    // Reads the window as the app first hears of it, once the viewport mapped it.
    void readWindow();

    // Applies the window options of `haylen.json`, which every start of the app does again.
    void applyWindowOptions();

    // Takes the covers of native UI and presents the screen that the app asked for, at the start of every frame.
    void beginFrame();

    // Publishes what changed of the window since the last frame.
    void publishWindowChanges();

    // Handles what the displays of plugins reported, ends the background tasks that ran past their seconds, pumps the replies of the platform, the answers of the system, the links, the background tasks, the accessibility and the screens of plugins, and returns whether anything arrived.
    [[nodiscard]] bool pump();

    // Handles a fact of the platform that the engine received, except the input of the player.
    void receive(const Event& event);

    void paintStatusBar();
    void presentOutputs(graphics::FrameComposer& composer);
    void markFrameDrawn() noexcept;

    // Frees the mouse for the buttons of the error screen above every request of a mouse mode, and hands the error to the platform.
    void reportError(const core::Json& record);

    // Gives the mouse back to the app and the requests once the app resumes from the error screen.
    void leaveError() noexcept;

    // Hands the platform the record of a failure that stopped the app, the JSON report of `core::AppError::toJson`, for an embedder that follows the errors of the app, where the platform provides `haylen.platform.NativeCalls`.
    static void reportToPlatform(const NativeCallsClient& calls, const core::Json& report);

    // Ends the services of the platform in the order that the engine ends, before the job system stops.
    void shutdown();

    [[nodiscard]] bool canDraw() const noexcept;

    // Whether the window has pixels, which a canvas that its page hides lacks, while an app without a window lays out at the size of its design.
    [[nodiscard]] bool hasWindowArea() const noexcept;
    [[nodiscard]] bool isTakingFrames() const noexcept;
    [[nodiscard]] bool isWindowShown() const noexcept;
    [[nodiscard]] bool isFrameTransparent() const noexcept;
    [[nodiscard]] bool isHalted() const noexcept;
    [[nodiscard]] bool isHidden() const noexcept;

    // Whether the loads that finished decoding reach the app, which they always do in an app that shows and, in the background, in one that plays there.
    [[nodiscard]] bool isFinishingLoads() const noexcept;
    [[nodiscard]] bool isAppCovered() const noexcept;
    [[nodiscard]] core::Engine::AppState getAppState() const noexcept;
    [[nodiscard]] core::Engine::NetworkState getNetworkState() const noexcept;
    [[nodiscard]] bool isWindowAttached() const noexcept;
    [[nodiscard]] std::string_view getLaunchReason() const noexcept;
    [[nodiscard]] const core::AppConfig::Lifecycle& getOptions() const noexcept;
    void setOptions(const core::AppConfig::Lifecycle& value);
    void setBackgroundAudio(bool value);
    [[nodiscard]] bool isBackgroundAudio() const noexcept;
    void setSafeAreaSimulation(std::optional<SafeAreaSimulation> value);
    [[nodiscard]] const std::optional<SafeAreaSimulation>& getSafeAreaSimulation() const noexcept;
    [[nodiscard]] std::optional<Fold> getFold() const;
    void setFoldSimulation(std::optional<FoldSimulation> value);
    [[nodiscard]] const std::optional<FoldSimulation>& getFoldSimulation() const noexcept;
    [[nodiscard]] std::span<const math::Rect2D> getCutouts() const noexcept;
    [[nodiscard]] const math::Insets& getReservedInsets() const noexcept;

    // The plugins that `haylen.json` lists with whether their native part runs, and the ids of the plugins whose native part runs, as `core::Engine` describes them.
    [[nodiscard]] std::vector<NativePlugin> getNativePlugins() const;
    [[nodiscard]] std::vector<std::string> getNativeParts() const;

    // Takes the screen edges that native views reserve, which the viewport reads before it maps the screen again.
    void refreshReservedInsets();

    // The safe area of the device, or the simulated one, widened edge by edge by the square inside a round screen and by the screen edges that native views reserve.
    [[nodiscard]] math::Insets getSafeAreaInsets() const;

    // Whether the screen is round, or the screen of the simulated device while a safe area simulation names one.
    [[nodiscard]] bool isRound() const noexcept;
    [[nodiscard]] Ambient getAmbient() const noexcept;

    // The service `haylen.platform.SafeArea` of the engine, which publishes every change of the safe area that a frame finds.
    [[nodiscard]] SafeAreaService& getSafeArea() noexcept;

    void setStatusBarColor(std::optional<math::Color> value) noexcept;
    [[nodiscard]] std::optional<math::Color> getStatusBarColor() const noexcept;
    void setBackLeavesApp(bool value) noexcept;
    [[nodiscard]] bool canBackLeaveApp() const noexcept;

    [[nodiscard]] Bridge& getBridge() noexcept;
    [[nodiscard]] System& getSystem() noexcept;
    [[nodiscard]] Displays& getDisplays() noexcept;
    [[nodiscard]] Outputs& getOutputs() noexcept;
    [[nodiscard]] Accessibility& getAccessibility() noexcept;
    [[nodiscard]] Screens& getScreens() noexcept;

  private:
    static void reportWindowLimits(const core::AppConfig::Window& window, const DesktopClient::Limits& limits);
    [[nodiscard]] static std::string joinWords(std::span<const std::string> words);
    [[nodiscard]] static math::Insets getRoundInsets(math::Vec2 framebuffer) noexcept;
    [[nodiscard]] static math::Insets widen(const math::Insets& insets, const math::Insets& other) noexcept;
    void applyCover();
    void publishKeyboard(const math::Rect2D& value);
    void publishLinks();
    bool publishFileDrops();
    [[nodiscard]] bool publishBackgroundTasks();
    void setAppState(core::Engine::AppState value);
    void refreshForegroundState();
    void applyWindowAttachment(bool attached);
    void receiveOutputEvent(const Event& event);
    void dispatchNative(std::uint64_t id, std::string_view method, std::string_view params, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);
    void cancelNative(std::uint64_t id, std::string_view method);
    [[nodiscard]] core::Engine::AppState getForegroundState() const noexcept;
    [[nodiscard]] core::Engine::AppState getWindowState() const noexcept;
    [[nodiscard]] core::Engine::AppState getSuspendedState() const noexcept;

    core::Engine& engine;
    core::EngineState& state;

    // Where the files that the person drags over the window were last, in design units.
    math::Vec2 draggedTo;

    NativeCallsClient nativeCalls;
    OutputsClient platformOutputs;
    DesktopClient desktop;
    std::unique_ptr<Bridge> bridge;
    std::unique_ptr<System> system;
    std::unique_ptr<Displays> displays;
    std::unique_ptr<Outputs> outputs;
    std::unique_ptr<Accessibility> accessibility;
    std::unique_ptr<Screens> screens;
    std::unique_ptr<NativeEventForwarder> nativeEvents;

    core::AppConfig::Lifecycle options;
    core::Engine::AppState appState = core::Engine::AppState::Active;
    core::Engine::NetworkState network = core::Engine::NetworkState::Unknown;

    // What the displays that plugins provide reported since the last frame, which the platform stage handles like the reports of the platform, in storage that every frame reuses.
    std::vector<Event> displayNews;

    // The window and the keyboard as the app last heard of them, so every change is published once.
    bool fullscreen = false;
    math::Vec2 windowPosition;
    Orientation orientation = Orientation::Landscape;
    math::Insets reservedInsets;
    std::optional<SafeAreaSimulation> safeAreaSimulation;
    SafeAreaService safeArea{[this] { return getSafeAreaInsets(); }};
    std::optional<FoldSimulation> foldSimulation;
    std::optional<Fold> fold;
    Ambient ambient;
    math::Rect2D keyboardFrame;

    // The cutouts of the screen over the window in framebuffer pixels, and the storage that each frame reads them into.
    std::vector<math::Rect2D> cutouts;
    std::vector<math::Rect2D> readCutouts;

    // The background tasks as the app last heard of them with the revision of the tasks it heard, and the storage that each change reads them into.
    std::uint64_t backgroundRevision = 0;
    std::vector<core::BackgroundTasks::Running> backgroundTasks;
    std::vector<core::BackgroundTasks::Running> readBackgroundTasks;

    bool backLeavesApp = true;
    std::optional<math::Color> statusBarColor;
    // The request that frees the mouse while the error screen shows.
    core::Connection errorMouse;

    // An app in the foreground is active only while its window has the focus and no native UI of a plugin covers it.
    bool focused = true;
    // Whether the platform put the window of the app in the background, while a display that a plugin provides may still show the app, such as a car display while the phone is locked.
    bool windowSuspended = false;
    // Whether the app has a window, which an engine that a hold started without one lacks.
    bool windowAttached;
    bool covered = false;

    // Whether the screen of a plugin that covers the app is opaque, so the app draws nothing under it.
    bool hiddenByScreen = false;

    // The audio in the background of the platform, whether the app declared to the system that it plays audio there, which the output then does from the start, whether the output keeps playing there now, and whether it stands still there because no voice plays, so the system may suspend the app.
    BackgroundAudioClient backgroundAudioService;
    const bool backgroundAudioDeclared;
    bool backgroundAudio;

    // Whether the covered app drew the frame that stays on screen under the cover, which a halted app would only draw again the same, until the window changes size or the app comes back from the background.
    bool coveredFrameDrawn = false;
};

} // namespace haylen::platform
