#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/PipelineFile.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "platform/LaunchStack.hpp"
#include "runtime/GraphicsStartup.hpp"
#include "runtime/HeldInput.hpp"
#include "runtime/ReportedState.hpp"
#include "runtime/ServiceWindow.hpp"

namespace haylen::gpu {
class Device;
}

namespace haylen::io {
class OverlayPackage;
class Package;
} // namespace haylen::io

namespace haylen::platform {

// Plays apps on a real device for the platform layer that hosts them. It reads the command line, plays the package it names or the bundled one, replaces the running app whenever a package restarts it and hands the app the events of the window and the platform. The platform layer opens the window for the app that `getOpeningConfig` describes, installs its `NativeWindow` and calls `initialize`, `frame` and `cleanup` while the window lives.
class Player final {
  public:
    // Where a press of the back button of the platform goes: to the system, which leaves the app, or to the app, which receives it as an event.
    enum class Back : std::uint8_t {
        System,
        App,
    };

    // What the runtime that drives the player allows: whether the audio library of the engine plays through the device of the system while the runtime provides no audio output, whether the window stays on the error screen after a failure that no app recovers from, whether every package plays under an overlay that the embedder edits file by file, whether the Lua debugger may halt the frame thread inside a frame, and whether nobody sees the apps, as on a dedicated server, with the reporter of the platform that hears what every batch of changes of a development session did, such as the web page, or none.
    struct Options {
        bool audioDevice = false;
        bool keepsWindowAfterFailure = false;
        bool overlaysEveryPackage = false;
        bool canHaltFrames = false;
        bool unseen = false;
        DevelopmentSession::Reporter reportReloaded{};
    };

    explicit Player(const Options& options);

    // Creates the player of the process for the command line with what its runtime allows. A process that a link launched, with `--link`, hands the link to the instance of the app that runs already where the platform starts a process for every link, and then plays nothing, as `isLaunchForwarded` tells.
    static void create(int argc, char** argv, const Options& options);
    [[nodiscard]] static bool isLaunchForwarded() noexcept;

    // What the runtime of the player that plays allows.
    [[nodiscard]] static const Options& getOptions() noexcept;

    // The kernel of the process, which every app of the process stands on.
    [[nodiscard]] static core::Kernel& getKernel() noexcept;

    // What the player hands every engine that it makes and the plugin set of each one: the kernel, the window and the launches of the player, the native views of the process, why the engine of the app that plays started and whether the mix may play through the audio device of the system.
    [[nodiscard]] static core::Engine::Setup getEngineSetup() noexcept;

    // Loads the libraries of the plugins of the app that the list of `--plugins` names, before the first launch phase starts the plugins of the process among them, unless the program carries the bootstrap of a release, which links in the plugins of its app. An empty list loads nothing. Returns `false` once a library cannot load, which ends the process with the status 1 and the failure in the log.
    static bool loadPlugins(const std::filesystem::path& list);

    // Starts the plugin of the runtime and the plugins of the process that the runtime of the process adds, those of `core::Application::configureProcess` unless it names others, and runs the launch phases up to this one, which each platform runtime calls at the point of the platform that the phase names, while the first app runs the phases that are left. Returns `false` once the process ends before its first app, because a plugin of the process asked for it or could not start, with the status that `getExitStatus` then answers.
    static bool launchProcess(core::Kernel::Phase phase);

    // Stops the plugins of the process, where the platform runtime reports the end of the process.
    static void shutdownProcess() noexcept;

    // The configuration of the app that the window opens for.
    [[nodiscard]] static const core::AppConfig& getOpeningConfig() noexcept;

    // Where the window opens on the desktop, in desktop points, when `haylen.json` places it, which the platform layer opens it at.
    [[nodiscard]] static std::optional<math::Rect2D> getOpeningFrame();

    // The size in points that `haylen.json` gives the window the process opened with.
    [[nodiscard]] static math::Vec2 getOpeningSize() noexcept;

    // Opens the window through `haylen.platform.Window` and starts the GPU device of the next app on it, as `GraphicsStartup::open` describes, through the graphics APIs that `--graphics-api` names, or else the ones of `window.graphicsApis` of `haylen.json`, then the other APIs of the build in the order of the platform. Returns whether the device started, and `false` while an API prepares or the window has no area, so the platform layer asks again in a later frame. Throws `std::runtime_error` once no API starts. The player starts the device of every app after the first, and of the one that replaces a lost device, by itself.
    [[nodiscard]] static bool openGpuDevice();

    // Resizes the GPU device of the running app to the surface of the window, whose drawable changed size, as the player does before the app hears the event `Resized`. A window without area leaves the device with the last surface that had one, since the engine draws nothing until the window has an area again. It runs on the frame thread.
    static void followSurface();

    // Makes the surfaces of the GPU device wait for the refresh of the display, or not, as the window asks now.
    static void followVsync();

    // Starts the app once the window of the platform layer is open.
    static void initialize();

    // Plays one frame of the app, the seconds since the last one. A GPU device that stopped working gives way to a new one first, on which the app goes on. A frame that the GPU cannot take yet, because it still runs as many frames as the device keeps in flight, which only a device whose frame thread may never wait for them reports, such as the one of a web page, plays nothing and hands its seconds to the next frame that plays. A platform that tells the refresh of the display that the frame belongs to hands it on in the clock of `Event::time`.
    static void frame(double seconds, std::uint64_t refreshTime = 0);

    // Ends the app as the window closes.
    static void cleanup();

    // The status that the last app quit with, or 1 when the engine could not start, which desktop processes exit with.
    [[nodiscard]] static int getExitStatus() noexcept;

    // Replaces the running app, and every app that launched it, with another package, as if the process had started with it. The window stays open, and a package that fails to open or load shows its error on screen. A restart of an app whose package did not open calls the function again, so it holds what it opens and never refers to its caller.
    static void restart(std::shared_ptr<io::Package> source);
    static void restart(const std::function<std::shared_ptr<io::Package>()>& open);

    // Starts the app of the process again from its package, which reloads every script, and ends the apps that it launched.
    static void restart();

    // Stops the running app and makes the package the one that `restart` starts, such as an empty package that a page fills file by file.
    static void stage(std::shared_ptr<io::Package> source);

    // The overlay of the package that `restart` starts, whose files a page replaces, also while an app that it launched plays. Throws for a protected release, which plays without one.
    [[nodiscard]] static io::OverlayPackage& getOverlay();

    // The development session of the process, or null when it plays the app the way it ships.
    [[nodiscard]] static DevelopmentSession* getDevelopmentSession() noexcept;

    // Whether the Lua debugger halts the app inside a frame, while the events that reach the player wait for the frames after the halt and the platform layer runs no frame.
    [[nodiscard]] static bool isHalted() noexcept;

    // Ends the running app, and every app that launched it, and leaves an empty screen until the next restart.
    static void stop();

    // Ends the player of the process and closes its window, such as when the page that hosts the web runtime disposes of it, which no app follows.
    static void end();

    // Ends the running app with a failure that no app can recover from, such as a GPU that keeps no device for it. The reason reaches the log and the web page, and a window of the desktop closes with the exit status 1.
    static void fail(std::string_view reason);

    // Tells the native parts of plugins about a failure that stopped the app or its start, with the JSON report of `core::AppError::toJson`, once the plugins of the process provide them.
    static void reportFailure(const core::Json& report);

    // Whether an app plays, which a stop or an app without its package ends.
    [[nodiscard]] static bool isPlaying() noexcept;

    // Pauses or resumes the running app. A paused app keeps its last frame on screen, and the engine sees it as suspended until it resumes or another app takes its place.
    static void setPaused(bool value);
    [[nodiscard]] static bool isPaused() noexcept;

    // Hands the running app an event of the window or the platform, such as the keyboard and mouse of Mac Catalyst. It runs on the frame thread.
    static void handleEvent(const Event& event);

    // Routes a press or a release of the back button of the platform, which the platform layer leaves to the system or hands to the app as an event. It runs on the frame thread.
    [[nodiscard]] static Back routeBack(bool pressed);

    // Queues such an event from any thread, or from inside a call of the engine, such as the edits of a native text field. The running app receives it at the start of the next frame.
    static void postEvent(Event event);
    // Queues a press of the back button of the activity from any thread, which the next frame hands to the app.
    static void postBack();

    // Whether the next press of the back button of the platform goes to the system, which leaves the app. It goes there while no app runs and from an app that nothing launched, that played its first frame and that does not take back, as the engine decides from its app and its open popups, so no single press ever ends a launched app or an app that plays its first frame. It runs on the frame thread.
    [[nodiscard]] static bool isBackToSystem();

    // The engine of the running app, which the listeners of the reports of the player read, or null while no app runs. It runs on the frame thread.
    [[nodiscard]] static core::Engine* getEngine() noexcept;

    // The GPU device of the running app, which the platform layer tells when the surface of its window changes, or null while no app runs. It runs on the frame thread.
    [[nodiscard]] static gpu::Device* getGpuDevice() noexcept;

    // Whether the last frame of the running app drew and presented, whose present then paced the frame thread. A frame that draws nothing, such as one of an app that redraws on change while nothing changed or one that the GPU could not take, leaves the pace to the platform layer. It runs on the frame thread.
    [[nodiscard]] static bool isDrawing() noexcept;

    // Asks the running app for the next frame because the platform lost what its window showed, such as a window of a desktop that the system shows again without keeping its picture. It runs on the frame thread.
    static void requestRedraw() noexcept;

  private:
    static void prepare(int argc, char** argv, const Options& options);
    [[nodiscard]] static std::optional<gpu::PipelineFile::Location> findPipelineCache(const core::AppConfig& config);

    // Keeps the window alive with an empty screen after the page stops the app.
    class StoppedApplication final : public core::Application {
      public:
        void start(core::Engine&) override {}
    };

    // An app that waits for its engine. How its package opens is empty for a package that opened.
    struct App {
        std::shared_ptr<io::Package> package;
        std::function<std::shared_ptr<io::Package>()> reopen{};
        core::AppConfig config;
        std::unique_ptr<core::Application> application;
        std::optional<core::PluginSet> plugins;
        bool playing = true;

        // Whether the app shows why it did not load, which draws nothing of the package.
        bool failed = false;
    };

    [[nodiscard]] static Player& getCurrent() noexcept;

    [[nodiscard]] App load(const std::function<std::shared_ptr<io::Package>()>& open);
    [[nodiscard]] App makeStopped(std::shared_ptr<io::Package> source);
    [[nodiscard]] std::unique_ptr<core::Application> createApplication(std::string_view kind);
    void failLoad(App& app, const std::exception& error);
    [[nodiscard]] std::vector<gpu::Api> resolveGraphicsApis(std::string_view requested, std::span<const gpu::Api> configured);
    void pressBack();

    [[nodiscard]] std::shared_ptr<io::Package> withOverlay(std::shared_ptr<io::Package> source) const;
    void play(double seconds, std::uint64_t refreshTime);
    void replaceLostDevice();
    void restoreGraphics();
    void endSplashScreenWhenDue();
    void waitBeforeInput();
    void launch();
    void leaveFailedStart();
    void closeAfterFailure();
    static void reportFailedStart(const std::string& reason);
    void launchWhenReady();
    void close() noexcept;
    void replace(App app);
    void restartApp();
    void endLaunched();
    void enableDevelopment(std::optional<std::filesystem::path> folder, std::string server);
    void launchPackage(const core::Engine::Launch& request);
    void returnToLauncher();
    void deliver(const Event& event);
    void hand(const Event& event);
    void keepMissed(const Event& event);
    [[nodiscard]] static bool isLatestAlone(Event::Type type) noexcept;

    Options allowed;
    DesktopClient desktop;
    WindowClient window;

    // The apps that launched the one that plays with what it started with, the window that every app of the player plays in, and why the engine of the app that plays started.
    LaunchStack launches;
    ServiceWindow appWindow;
    std::string launchReason = std::string(core::Engine::kWindowLaunchReason);
    math::Vec2 openingSize;
    std::optional<GraphicsStartup> graphics;

    // The device that the window started for the next app, until its engine takes it.
    std::unique_ptr<gpu::Device> openedDevice;
    App pending;

    // The package that a restart plays, and how it opens again when it did not open.
    std::shared_ptr<io::Package> package;
    std::function<std::shared_ptr<io::Package>()> reopen;
    std::unique_ptr<core::Engine> engine;

    // What the platform reported last, which every new app hears when it starts, so an app that restarts in the background, such as under the activity of a screen on Android, starts there and draws nothing.
    ReportedState reported;
    bool playing = false;

    // Whether the window of the platform layer opened, from when on the player plays the apps that replace each other.
    bool initialized = false;

    // Whether the pending app waits for the platform to prepare its GPU device.
    bool waiting = false;

    // Whether the app that plays lost its GPU device and waits for the platform to prepare the next one, while it runs no frame and hears nothing.
    bool recovering = false;

    // What the platform reported while the app waited for a GPU device, without the input of the player, and what the player held as the app heard it.
    std::vector<Event> missed;
    HeldInput heldInput;

    // Whether the app took the last press of the back button, so its release goes to the same place.
    bool backTaken = false;

    // Whether the GPU could not take the last frame, and the seconds of the frames it could not take, which the next frame that plays takes.
    bool frameHeld = false;
    double heldSeconds = 0.0;

    // Whether the app that plays played its first frame, which decides whether it takes back, since the scenes it pushed as it started enter only then.
    bool played = false;

    // Whether the app that plays drew a complete frame, which ends the launch screen.
    bool shown = false;

    // When the player started, which the duration of the splash counts from, and whether the launch screen ended.
    std::chrono::steady_clock::time_point launched = std::chrono::steady_clock::now();
    bool splashEnded = false;
};

} // namespace haylen::platform
