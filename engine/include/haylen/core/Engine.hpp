#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/ReturnHoldGestures.hpp"
#include "haylen/platform/ReturnOverlayStyle.hpp"
#include "haylen/platform/plugins/NativePlugin.hpp"

namespace haylen::platform {
class Accessibility;
class Bridge;
class BridgeHandlersService;
class ConsoleRelay;
class DevelopmentSession;
class Displays;
class LaunchStack;
class NativeLibraries;
class NativeRepliesService;
class NativeOverlays;
class Outputs;
class PluginStreams;
class ProvidedDisplays;
class ScreenOpenersService;
class Screens;
class System;
class SystemStateService;
class Window;
} // namespace haylen::platform

namespace haylen::assets {
class Manager;
}

namespace haylen::content {
class ContentManager;
}

namespace haylen::debug {
class Profiler;
}

namespace haylen::graphics {
class FrameComposer;
class ScreenCanvas;
} // namespace haylen::graphics

namespace haylen::io {
class Package;
}

namespace haylen::storage {
class UserStorage;
}

namespace haylen::core {

class Application;
class EventBus;
class FrameClock;
class Frames;
class Kernel;
class FrameQueue;
class FrameRunner;
class JobSystem;
class Snapshots;
class StartHolds;
class TypeRegistry;
struct EngineState;

// Owns every engine service for one running app and drives the frame loop. A new engine is created to restart an app.
class Engine final {
  public:
    // Where the app stands with the platform: Active in the foreground with focus, Inactive while visible without focus or interrupted by the system, and Background while hidden.
    enum class AppState : std::uint8_t {
        Active,
        Inactive,
        Background,
    };

    // Whether the device reaches the network, as the platform last reported it. Browsers, Android and Apple platforms report it from the start, and the state stays Unknown on the others.
    enum class NetworkState : std::uint8_t {
        Unknown,
        Online,
        Offline,
    };

    // Which product of the app the process runs: the app itself, or the App Clip of iOS that the system installs on demand with part of its content.
    enum class AppVariant : std::uint8_t {
        App,
        AppClip,
    };

    // Where the code that may fail runs, which decides whether a fixed error can resume the app. Frame code, such as updates, renders, events, timers, tweens and listeners, runs again in the next frame, and a reload in development changed nothing when it failed, so both can resume. A lifecycle step, such as the start of the app, a scene hook that loads, enters, exits, unloads, pauses or resumes, the start or stop of an autoload, or a task that cannot come back, stopped half way, so only a restart starts it cleanly.
    enum class Phase : std::uint8_t {
        Frame,
        Lifecycle,
        Reload,
    };

    // Sets the phase for its lifetime and restores the previous one. An error that leaves a lifecycle scope counts as a lifecycle error wherever the engine reports it.
    class PhaseScope final {
      public:
        PhaseScope(Engine& owner, Phase value) noexcept;
        ~PhaseScope();

        PhaseScope(const PhaseScope&) = delete;
        PhaseScope& operator=(const PhaseScope&) = delete;

      private:
        Engine& engine;
        Phase previous;
        int exceptions;
    };

    // What the poll of the event loop of Varn did in the last frame: the time it could take, whether any job, timer or socket callback ran, whether work remains, and the milliseconds the loop can wait before it has work of its own, which is -1 when only work from outside can bring any.
    struct EventLoopPoll {
        std::chrono::nanoseconds budget{};
        bool ran = false;
        bool pending = false;
        long long idleMilliseconds = -1;
    };

    // Hears every call of the host into the engine, the start, each frame, each event, the stop and the end of the engine, from its beginning to its end under the name of its step, such as the execution budget of development, which times the code of the app in each call. A call inside another one counts as part of the outer one.
    class EntryObserver {
      public:
        virtual ~EntryObserver() = default;

        virtual void enter(std::string_view stage) noexcept = 0;
        virtual void leave() noexcept = 0;
    };

    // The events that the engine publishes on its bus, which scripts hear by the name of each type with a lowercase first letter, such as `appBackground`. The engine registers them before its plugins start, and the texts they carry are valid while the event is delivered.
    struct AppStarted {
        static void describe(TypeBuilder<AppStarted>& type) {
            type.name("AppStarted").category(TypeDescriptor::Category::Event);
        }
    };
    struct AppActive {
        static void describe(TypeBuilder<AppActive>& type) {
            type.name("AppActive").category(TypeDescriptor::Category::Event);
        }
    };
    struct AppInactive {
        static void describe(TypeBuilder<AppInactive>& type) {
            type.name("AppInactive").category(TypeDescriptor::Category::Event);
        }
    };
    struct AppBackground {
        static void describe(TypeBuilder<AppBackground>& type) {
            type.name("AppBackground").category(TypeDescriptor::Category::Event);
        }
    };
    // A runtime that collects the memory of its scripts frees now what nothing reaches anymore: once the engine let go of the scenes that unloaded, before the scene that comes loads where the ones that leave unload first, and as the system runs short of memory, before the assets that nothing holds leave.
    struct MemoryReclaim {
        static void describe(TypeBuilder<MemoryReclaim>& type) {
            type.name("MemoryReclaim").category(TypeDescriptor::Category::Event);
        }
    };
    struct AppLowMemory {
        platform::Event::MemoryLevel level = platform::Event::MemoryLevel::Warning;

        static void describe(TypeBuilder<AppLowMemory>& type) {
            type.name("AppLowMemory").category(TypeDescriptor::Category::Event).field<&AppLowMemory::level>("level");
        }
    };
    struct AppQuitRequested {
        static void describe(TypeBuilder<AppQuitRequested>& type) {
            type.name("AppQuitRequested").category(TypeDescriptor::Category::Event);
        }
    };
    struct AppStopping {
        static void describe(TypeBuilder<AppStopping>& type) {
            type.name("AppStopping").category(TypeDescriptor::Category::Event);
        }
    };

    // The error that stopped the app, with the phase it happened in, which scripts read as the error record of `getErrorRecord` and plugins of every language read by its properties.
    struct AppErrorRaised {
        core::AppError error;
        std::string_view phase;

        [[nodiscard]] const std::string& getMessage() const noexcept {
            return error.getMessage();
        }
        [[nodiscard]] const std::string& getFile() const noexcept {
            return error.getFile();
        }
        [[nodiscard]] int getLine() const noexcept {
            return error.getLine();
        }
        [[nodiscard]] std::string getTraceback() const {
            return error.getTraceback();
        }
        // The frames of the stack from the innermost call outward, which live as long as the event.
        [[nodiscard]] std::vector<const AppError::Frame*> getFrames() const {
            std::vector<const AppError::Frame*> frames;
            frames.reserve(error.getFrames().size());
            for (const AppError::Frame& frame : error.getFrames()) {
                frames.push_back(&frame);
            }

            return frames;
        }

        static void describe(TypeBuilder<AppErrorRaised>& type) {
            type.name("AppErrorRaised").category(TypeDescriptor::Category::Event).field<&AppErrorRaised::phase>("phase").property<&AppErrorRaised::getMessage>("message").property<&AppErrorRaised::getFile>("file").property<&AppErrorRaised::getLine>("line").property<&AppErrorRaised::getTraceback>("traceback").property<&AppErrorRaised::getFrames>("frames");
        }
    };

    // The error that the app recovered from, once it left the error screen.
    struct AppRecovered {
        core::AppError error;
        std::string_view phase;

        static void describe(TypeBuilder<AppRecovered>& type) {
            type.name("AppRecovered").category(TypeDescriptor::Category::Event).field<&AppRecovered::phase>("phase");
        }
    };
    // A task that the system runs the app for in the background started, with the seconds that it has left, which every engine that runs while the task lasts hears once, so the app that starts again hears it too. The app finishes it with `BackgroundTasks::finish` of the kernel.
    struct BackgroundTaskStarted {
        std::uint64_t task = 0;
        std::string_view name;
        float seconds = 0.0F;

        static void describe(TypeBuilder<BackgroundTaskStarted>& type) {
            type.name("BackgroundTaskStarted").category(TypeDescriptor::Category::Event).field<&BackgroundTaskStarted::task>("task").field<&BackgroundTaskStarted::name>("name").field<&BackgroundTaskStarted::seconds>("seconds");
        }
    };
    struct BackgroundTaskEnded {
        std::uint64_t task = 0;
        std::string_view name;
        BackgroundTasks::End reason = BackgroundTasks::End::Finished;

        static void describe(TypeBuilder<BackgroundTaskEnded>& type) {
            type.name("BackgroundTaskEnded").category(TypeDescriptor::Category::Event).field<&BackgroundTaskEnded::task>("task").field<&BackgroundTaskEnded::name>("name").field<&BackgroundTaskEnded::reason>("reason");
        }
    };
    struct FileOpened {
        std::string_view path;
        std::string_view name;

        static void describe(TypeBuilder<FileOpened>& type) {
            type.name("FileOpened").category(TypeDescriptor::Category::Event).field<&FileOpened::path>("path").field<&FileOpened::name>("name");
        }
    };
    // The files that the person drags from the system moved over the window of the app, where the point is in design units, or left it without falling there, where `over` is false and the point is the last one. A platform that tells of a drag only as it ends publishes none.
    struct FilesDragged {
        float x = 0.0F;
        float y = 0.0F;
        bool over = true;

        static void describe(TypeBuilder<FilesDragged>& type) {
            type.name("FilesDragged").category(TypeDescriptor::Category::Event).field<&FilesDragged::x>("x").field<&FilesDragged::y>("y").field<&FilesDragged::over>("over");
        }
    };

    // The files and folders that the person dropped on the window of the app together, with the paths that the app reads, and where they fell in design units.
    struct FilesDropped {
        struct File {
            std::string_view path;
            std::string_view name;
        };

        std::span<const File> files;
        float x = 0.0F;
        float y = 0.0F;

        static void describe(TypeBuilder<FilesDropped>& type) {
            type.name("FilesDropped").category(TypeDescriptor::Category::Event).field<&FilesDropped::x>("x").field<&FilesDropped::y>("y");
        }
    };
    struct LinkOpened {
        std::string_view url;

        static void describe(TypeBuilder<LinkOpened>& type) {
            type.name("LinkOpened").category(TypeDescriptor::Category::Event).field<&LinkOpened::url>("url");
        }
    };
    struct Paused {
        static void describe(TypeBuilder<Paused>& type) {
            type.name("Paused").category(TypeDescriptor::Category::Event);
        }
    };
    struct Unpaused {
        static void describe(TypeBuilder<Unpaused>& type) {
            type.name("Unpaused").category(TypeDescriptor::Category::Event);
        }
    };
    struct PluginStarted {
        std::string_view id;

        static void describe(TypeBuilder<PluginStarted>& type) {
            type.name("PluginStarted").category(TypeDescriptor::Category::Event).field<&PluginStarted::id>("id");
        }
    };
    struct PluginStopped {
        std::string_view id;

        static void describe(TypeBuilder<PluginStopped>& type) {
            type.name("PluginStopped").category(TypeDescriptor::Category::Event).field<&PluginStopped::id>("id");
        }
    };

    // The size of the framebuffer of the window in pixels.
    struct WindowResized {
        float width = 0.0F;
        float height = 0.0F;

        static void describe(TypeBuilder<WindowResized>& type) {
            type.name("WindowResized").category(TypeDescriptor::Category::Event).field<&WindowResized::width>("width").field<&WindowResized::height>("height");
        }
    };
    // The platform gave the app a window, or took its window away while a hold of the engine keeps it running, such as when the activity of an Android app ends while a car shows the app.
    struct WindowAttached {
        static void describe(TypeBuilder<WindowAttached>& type) {
            type.name("WindowAttached").category(TypeDescriptor::Category::Event);
        }
    };
    struct WindowDetached {
        static void describe(TypeBuilder<WindowDetached>& type) {
            type.name("WindowDetached").category(TypeDescriptor::Category::Event);
        }
    };
    struct WindowFocusGained {
        static void describe(TypeBuilder<WindowFocusGained>& type) {
            type.name("WindowFocusGained").category(TypeDescriptor::Category::Event);
        }
    };
    struct WindowFocusLost {
        static void describe(TypeBuilder<WindowFocusLost>& type) {
            type.name("WindowFocusLost").category(TypeDescriptor::Category::Event);
        }
    };
    struct WindowFullscreenChanged {
        bool fullscreen = false;

        static void describe(TypeBuilder<WindowFullscreenChanged>& type) {
            type.name("WindowFullscreenChanged").category(TypeDescriptor::Category::Event).field<&WindowFullscreenChanged::fullscreen>("fullscreen");
        }
    };
    struct WindowOrientationChanged {
        platform::Orientation orientation = platform::Orientation::Any;

        static void describe(TypeBuilder<WindowOrientationChanged>& type) {
            type.name("WindowOrientationChanged").category(TypeDescriptor::Category::Event).field<&WindowOrientationChanged::orientation>("orientation");
        }
    };

    // The safe area in design units.
    struct WindowSafeAreaChanged {
        float x = 0.0F;
        float y = 0.0F;
        float width = 0.0F;
        float height = 0.0F;

        static void describe(TypeBuilder<WindowSafeAreaChanged>& type) {
            type.name("WindowSafeAreaChanged").category(TypeDescriptor::Category::Event).field<&WindowSafeAreaChanged::x>("x").field<&WindowSafeAreaChanged::y>("y").field<&WindowSafeAreaChanged::width>("width").field<&WindowSafeAreaChanged::height>("height");
        }
    };

    // The fold of the screen, or none for a flat screen, which scripts read as `window.fold` describes it.
    struct WindowFoldChanged {
        std::optional<platform::Fold> fold;

        static void describe(TypeBuilder<WindowFoldChanged>& type) {
            type.name("WindowFoldChanged").category(TypeDescriptor::Category::Event);
        }
    };

    // The cutouts of the screen in pixels, which scripts read in design units. The list is valid while the event is delivered.
    struct WindowCutoutsChanged {
        std::span<const math::Rect2D> cutouts;

        static void describe(TypeBuilder<WindowCutoutsChanged>& type) {
            type.name("WindowCutoutsChanged").category(TypeDescriptor::Category::Event);
        }
    };

    // The ambient mode of the screen of a watch began, ended or changed, which scripts read as `window.ambient` describes it.
    struct AmbientChanged {
        bool active = false;
        bool lowBit = false;
        bool burnInProtection = false;

        static void describe(TypeBuilder<AmbientChanged>& type) {
            type.name("AmbientChanged").category(TypeDescriptor::Category::Event).field<&AmbientChanged::active>("active").field<&AmbientChanged::lowBit>("lowBit").field<&AmbientChanged::burnInProtection>("burnInProtection");
        }
    };

    // The position of the window on the desktop in points.
    struct WindowMoved {
        float x = 0.0F;
        float y = 0.0F;

        static void describe(TypeBuilder<WindowMoved>& type) {
            type.name("WindowMoved").category(TypeDescriptor::Category::Event).field<&WindowMoved::x>("x").field<&WindowMoved::y>("y");
        }
    };

    // The area that the on-screen keyboard covers in design units.
    struct KeyboardShown {
        float x = 0.0F;
        float y = 0.0F;
        float width = 0.0F;
        float height = 0.0F;

        static void describe(TypeBuilder<KeyboardShown>& type) {
            type.name("KeyboardShown").category(TypeDescriptor::Category::Event).field<&KeyboardShown::x>("x").field<&KeyboardShown::y>("y").field<&KeyboardShown::width>("width").field<&KeyboardShown::height>("height");
        }
    };
    struct KeyboardHidden {
        static void describe(TypeBuilder<KeyboardHidden>& type) {
            type.name("KeyboardHidden").category(TypeDescriptor::Category::Event);
        }
    };

    // The gamepad counts from one, as `haylen.input` counts gamepads.
    struct GamepadConnected {
        int gamepad = 0;
        std::string_view name;

        static void describe(TypeBuilder<GamepadConnected>& type) {
            type.name("GamepadConnected").category(TypeDescriptor::Category::Event).field<&GamepadConnected::gamepad>("gamepad").field<&GamepadConnected::name>("name");
        }
    };
    struct GamepadDisconnected {
        int gamepad = 0;
        std::string_view name;

        static void describe(TypeBuilder<GamepadDisconnected>& type) {
            type.name("GamepadDisconnected").category(TypeDescriptor::Category::Event).field<&GamepadDisconnected::gamepad>("gamepad").field<&GamepadDisconnected::name>("name");
        }
    };
    struct NetworkOnline {
        static void describe(TypeBuilder<NetworkOnline>& type) {
            type.name("NetworkOnline").category(TypeDescriptor::Category::Event);
        }
    };
    struct NetworkOffline {
        static void describe(TypeBuilder<NetworkOffline>& type) {
            type.name("NetworkOffline").category(TypeDescriptor::Category::Event);
        }
    };

    // The app lost the audio focus of Android to another app, such as a player of music or a phone call, or has it again. The state of the app stays as it is, since only the sound is gone. The audio of the app follows it, whose `audio::Mixer::AudioInterrupted` and `AudioResumed` tell an app of every interruption on every platform.
    struct AudioFocusChanged {
        bool focused = false;

        static void describe(TypeBuilder<AudioFocusChanged>& type) {
            type.name("AudioFocusChanged").category(TypeDescriptor::Category::Event).field<&AudioFocusChanged::focused>("focused");
        }
    };

    // The audio services of the system restarted, such as the media services of iOS, which left every output silent.
    struct AudioServicesReset {
        static void describe(TypeBuilder<AudioServicesReset>& type) {
            type.name("AudioServicesReset").category(TypeDescriptor::Category::Event);
        }
    };

    // Asks whether a part of the app takes the next press of the back button of the platform, which Android and the Apple TV ask in every frame, since their system decides before the press whether it leaves the app, and the other platforms never ask, so a listener only answers. A listener that takes it consumes the event, such as the UI while a popup is open or the navigation can go back, and the press then reaches the app as input instead of leaving it.
    struct BackRequested {
        static void describe(TypeBuilder<BackRequested>& type) {
            type.name("BackRequested").category(TypeDescriptor::Category::Event);
        }
    };

    // Files of the package changed in place while the app runs in development, such as the files that hot reload applied without a restart, after the assets read from them reloaded, so a plugin rebuilds what it built from files outside the asset cache. The paths are valid while the event is delivered.
    struct PackageChanged {
        std::span<const std::string> paths;

        static void describe(TypeBuilder<PackageChanged>& type) {
            type.name("PackageChanged").category(TypeDescriptor::Category::Event);
        }
    };

    // The source-only service through which the plugins of C++ find the engine that starts them.
    static constexpr std::string_view kService = "haylen.core.Engine";

    // The launch reason of an engine that started for the window of the app.
    static constexpr std::string_view kWindowLaunchReason = "window";

    // The bounds of the Lua of an embedded app, which the Lua layer holds the app to in every entry of the host and in the memory of its Lua state, so a loop that never ends or a leak stops that app alone.
    struct Budget {
        std::chrono::milliseconds time{5000};
        std::uint64_t memory = std::uint64_t{256} * 1024 * 1024;
    };

    // The app around an embedded app: the composer of its frames, which the frames of the embedded app join, and the function that runs a part of such a frame as work of the embedded app, so its log lines and its objects count as those of that app.
    struct Outer {
        graphics::FrameComposer& composer;
        std::function<void(const std::function<void()>& work)> run;
    };

    // What the player of the platform hands every engine that it makes and the plugin set of each one: the kernel of the process, the window of the app, the apps that launched the app that plays with what it started with, the native views of plugins over the app, the state of the system, the native replies, the console requests, the native API, the handlers of the bridge and the openers of screens that plugins add, the native libraries, the plugin streams and the provided displays of the process, which carry the links, the actions of screen readers, the answers, handlers, libraries, streams and displays of native code and the lines of the console to the app, why the engine starts, as `getLaunchReason` tells, which product of the app the process runs, as `getAppVariant` tells, whether the mix may play through the audio device of the system where the platform provides no audio output, whether nobody sees the app, as `isUnseen` tells, whether the engine is an app that another app runs inside it through `platform::EmbeddedRuntime`, which reaches only the services of the process that `platform::EmbeddedScope` shares, the budget of its Lua and the app around it, and what tells the moment of its input, as `getInputTime` does.
    struct Setup {
        Kernel& kernel;
        platform::Window& window;
        const platform::LaunchStack& launches;
        const platform::NativeOverlays& nativeOverlays;
        platform::SystemStateService& systemState;
        platform::NativeRepliesService& nativeReplies;
        platform::ConsoleRelay& console;
        platform::BridgeHandlersService& bridgeHandlers;
        platform::ScreenOpenersService& screenOpeners;
        platform::NativeLibraries& nativeLibraries;
        platform::PluginStreams& pluginStreams;
        platform::ProvidedDisplays& providedDisplays;
        std::string_view launchReason = kWindowLaunchReason;
        AppVariant appVariant = AppVariant::App;
        bool audioDevice = false;
        bool unseen = false;
        bool embedded = false;
        std::optional<Budget> budget{};
        std::optional<Outer> outer{};
        platform::InputClock::Source inputClock = &platform::InputClock::now;
    };

    // Makes the plugin set of an engine of an app: the built-ins with the optional built-ins that the program links, then the plugins of the contract that the app links in or loads, through their entries, then the plugins that the application adds in `Application::configurePlugins`, which reads the package of the app through `PluginSet::findPackage`, then the additions, removals and choices of the `engine` section of `haylen.json`, which `AppConfig::readEnginePlugins` reads. The sections of `haylen.json` that the plugins read, which `AppConfig::fromPackage` keeps, come from `PluginSet::getConfigSections`. Throws `std::invalid_argument` for a removal of a plugin that the set does not hold and that is no optional built-in, which the program leaves out once the app removes it, for an addition of a plugin that is not off by default or that the program does not link, and `PluginSet::Error` for an entry that fails.
    [[nodiscard]] static PluginSet createPlugins(const Setup& setup, Application& application, std::span<const AppPlugins::BuiltIn> builtIns, const AppConfig::EnginePlugins& engine = {}, std::span<const AppPlugins::Entry> appPlugins = {}, std::shared_ptr<const io::Package> package = nullptr);

    // Returns the plugin among those of the list `engine.remove` of `haylen.json` that takes a plugin of the engine out of an app, which is the plugin itself or one that it builds on, such as `haylen.gltf` for `haylen.graphics3d`, or an empty name for a plugin that no removal takes.
    [[nodiscard]] static std::string findPluginRemoval(std::span<const std::string> removed, std::string_view plugin);

    // Whether every engine provides the service to the plugins of its set, such as `haylen.core.Types`, which no plugin of the process reaches since it starts before any engine.
    [[nodiscard]] static bool provides(std::string_view service) noexcept;

    // Checks the plugin set, which fails the engine with `PluginSet::Error`, and makes the services of its plugins, which start with `start`. The GPU device draws into the window of the setup.
    Engine(const Setup& setup, std::unique_ptr<gpu::Device> device, std::shared_ptr<io::Package> package, AppConfig config, std::unique_ptr<Application> application, PluginSet plugins);
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    void start();
    void frame(double frameSeconds);

    // Whether the frame of an embedded app drew and waits for the frame of the app around it, which renders it, until `completeFrame` ends it. No code of the embedded app runs between the two, so what the frame draws stays as it drew it.
    [[nodiscard]] bool isFrameWaiting() const noexcept;

    // Ends the frame that waits, once the app around the embedded app submitted its own: the reads that the frame answers, the stage `haylen.stage.endFrame` and the events and slots that the frame deferred.
    void completeFrame();
    void handleEvent(const platform::Event& event);

    // Lets go of the GPU device that was lost and keeps another lost one in its place, such as the one of `gpu::Devices::createLost`, until `restoreGraphics` brings the device that replaces it. The player runs no frame in between, and the app keeps its whole state.
    void loseGraphics(std::unique_ptr<gpu::Device> standIn);

    // Takes the GPU device that replaces the lost one, as `graphics::Device::restore` does, and brings back what the engine draws with. The app stands still and draws nothing until its files loaded again, and then hears `graphics::Device::GraphicsRestored`. Throws what the new device refuses, which leaves nothing for the app to go on with.
    void restoreGraphics(std::unique_ptr<gpu::Device> device);

    // Tells the app that the device that took the place of the lost one cannot bring its objects back, as `graphics::Device::GraphicsChanged` describes. The player starts the app again right after it.
    void reportGraphicsChanged(gpu::Api api);

    // The two steps for the engine of an embedded app, whose GPU device forwards to the one of the app around it: the first as that app lets go of its device, and the second once every object of both apps came back.
    void loseGraphicsObjects(gpu::Device& standIn);
    void refillGraphics();

    // Queues input of the player that the engine handles at the start of its next frame as the input of the platform, so the filters, the UI, the gestures, the listeners and the action map read it, such as the input of a test, of a tutorial that plays by itself or of a remote control over the network. Throws `std::invalid_argument` for an event that is no input of the player.
    void postInput(const platform::Event& event);
    void stop();

    // Adds an observer of the calls of the host into the engine, which hears every call that starts from then on. The engine keeps the observer until the engine itself is gone, so a plugin that made the observer and leaves while the engine ends never takes it from the call that ends the engine.
    void addEntryObserver(std::shared_ptr<EntryObserver> observer);

    [[nodiscard]] const AppConfig& getConfig() const noexcept;
    [[nodiscard]] platform::Window& getWindow() noexcept;
    [[nodiscard]] std::string_view getPlatformName() const noexcept;
    [[nodiscard]] io::Package& getPackage() noexcept;
    [[nodiscard]] storage::UserStorage& getStorage() noexcept;
    [[nodiscard]] JobSystem& getJobs() noexcept;
    [[nodiscard]] debug::Profiler& getProfiler() noexcept;
    [[nodiscard]] FrameClock& getClock() noexcept;
    [[nodiscard]] EventBus& getEvents() noexcept;

    // Returns the registry of the types of the app, which the engine, its plugins and the app register their types in before they use them.
    [[nodiscard]] TypeRegistry& getTypes() noexcept;
    [[nodiscard]] FrameQueue& getFrameQueue() noexcept;

    // Captures the next frame the app renders, everything the screen shows of it, into an image that reaches the callback in a later frame, read back as `graphics::Device::readTarget` reads. The end of the owner drops the call.
    void captureScreen(graphics::Device::ReadCallback done, core::Lifetime owner = {});

    [[nodiscard]] graphics::Device& getGraphics() noexcept;

    // The composer of the frames, which the renderers of the engine and of plugins add their entries to, such as the canvases of 2D.
    [[nodiscard]] graphics::FrameComposer& getFrameComposer() noexcept;

    // The canvas of the screen that the parts of the engine without a dimension draw on, such as the error screen and the compact statistics, which a renderer gives the frame composer. Throws `std::logic_error` while no renderer gives one.
    [[nodiscard]] graphics::ScreenCanvas& getScreenCanvas();
    [[nodiscard]] assets::Manager& getAssets() noexcept;
    [[nodiscard]] content::ContentManager& getContent() noexcept;
    [[nodiscard]] platform::Bridge& getPlatform() noexcept;
    [[nodiscard]] platform::System& getSystem() noexcept;
    [[nodiscard]] platform::Displays& getDisplays() noexcept;
    [[nodiscard]] platform::Outputs& getOutputs() noexcept;
    [[nodiscard]] platform::Accessibility& getAccessibility() noexcept;
    [[nodiscard]] platform::Screens& getScreens() noexcept;
    [[nodiscard]] const EventLoopPoll& getEventLoopPoll() const noexcept;
    [[nodiscard]] Frames& getFrames() noexcept;
    [[nodiscard]] Kernel& getKernel() noexcept;

    // The services of the engine and of the process as plugins of any language reach them, which the engine hands the language runtime of its app.
    [[nodiscard]] const HaylenKernel& getInterface() const noexcept;

    // Returns the object of a service of the engine or of the process, or an empty object when no plugin provides it.
    [[nodiscard]] HaylenObject findObject(HaylenName service) const noexcept;

    // Returns the object of the source-only service that the class `T` names in `kService`, such as a built-in plugin, or null when no plugin provides it.
    template <typename T> [[nodiscard]] T* findService() const {
        static const HaylenName name = Names::intern(T::kService);
        return static_cast<T*>(findObject(name).self);
    }

    // Returns the object of the source-only service that the class `T` names in `kService`. Throws `std::logic_error` when no plugin provides it.
    template <typename T> [[nodiscard]] T& getService() const {
        T* found = findService<T>();
        if (found == nullptr) {
            throwMissingService(T::kService);
        }

        return *found;
    }

    // Returns the client of the service of the contract that the class `Client` names in `kName`, whichever plugin provides it. Throws `std::logic_error` when no plugin provides it.
    template <typename Client> [[nodiscard]] Client getClient() const {
        static const HaylenName name = Names::intern(Client::kName);
        const HaylenObject object = findObject(name);
        if (object.table == nullptr) {
            throwMissingService(Client::kName);
        }

        return Client(object);
    }

    // Returns the client of the service of the contract that the class `Client` names in `kName`, which is not present when no plugin provides it.
    template <typename Client> [[nodiscard]] Client findClient() const {
        static const HaylenName name = Names::intern(Client::kName);
        return Client(findObject(name));
    }

    // Stops app updates and shows the error screen until the app is restarted. Script errors end up here, and a `core::AppError` keeps its stack. Only the first error of an app counts.
    void reportError(const std::exception& exception);
    void reportError(const std::string& message);

    // Runs code of the app that native code reached, such as a hook of a screen or a link that a router opens, and reports its failure to the error screen instead of letting it escape into the native code that triggered it.
    template <typename Body> void runReporting(Body&& body) {
        try {
            body();
        } catch (const std::exception& exception) {
            reportError(exception);
        }
    }

    // Stops the app for good with the error, which replaces any error that shows and which only a restart clears, so no fix resumes the app and it cannot go back from the error screen. The execution budget of development cancels an app this way once its code ran longer than the budget allows.
    void cancel(const core::AppError& error);
    [[nodiscard]] bool isCancelled() const noexcept;

    // Returns the error that stopped the app, or null while it runs.
    [[nodiscard]] const core::AppError* getError() const noexcept;

    // The record of the error that stopped the app, as the page and the event `appErrorRaised` receive it with the phase where it rose, or null while the app runs.
    [[nodiscard]] Json getErrorRecord() const;

    // Whether the error that stopped the app came from code that runs again, so fixing it in development resumes the app instead of restarting it.
    [[nodiscard]] bool isErrorResumable() const noexcept;

    // Leaves the error screen at once when its error can resume, so the next frame updates and renders the app again with its state, and returns whether it did. Hot reload calls it once a reload fixed the code.
    bool clearError() noexcept;

    [[nodiscard]] Phase getPhase() const noexcept;

    // Lets the error screen offer to go back to the app instead of only restarting it, for apps that can return to a safe screen, such as a menu.
    void setRecoverable(bool value) noexcept;
    [[nodiscard]] bool isRecoverable() const noexcept;

    // Leaves the error screen at the start of the next frame, before the app updates: the engine publishes appRecovered with the error, whose listeners put the app in order, and the app runs on from there. Nothing happens while no error stops the app.
    void recover() noexcept;

    // Stops the app and asks the platform to close it. The status, 0 for success, is the exit status of the process on macOS, Windows and Linux, and the other platforms have none and ignore it.
    void quit(std::uint8_t status = 0);
    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] std::uint8_t getExitStatus() const noexcept;

    // The holds that keep the app from starting while the engine and its plugins run frames, such as while the content the app needs to start downloads. The app starts in the first frame after the last hold ends or passes its bound, or at once when no hold was taken before `start`.
    [[nodiscard]] StartHolds& getStartHolds() noexcept;

    // The parts of the state of the simulation of the app, which a network model saves at every step, takes back to a step and compares between machines.
    [[nodiscard]] Snapshots& getSnapshots() noexcept;

    // Asks the runtime to start the app again from its package once this frame ends, which is how edited scripts reload.
    void requestRestart() noexcept;
    [[nodiscard]] bool isRestartRequested() const noexcept;

    // The app that `requestLaunch` runs: the package at a path, a folder or a zip file, the address it came from, which names an app whose `haylen.json` names no identifier, such as the address that a launcher downloaded it from, the development server that plays it in development with hot reload, or an empty text for an app that plays as it is, whether it reaches native code, and the colors and the gestures of the hold that leaves it, `platform::ReturnHoldGestures`. Without native access the app and every app it launches in turn have no `ffi`, `process` or `haylen.native` module and no `io.popen` or `os.execute`, so it reaches the system only through the engine and the plugins of the process.
    struct Launch {
        std::filesystem::path package;
        std::optional<std::string> address{};
        std::string developmentServer{};
        bool nativeAccess = true;
        platform::ReturnOverlayStyle returnOverlay{};
        platform::ReturnHoldGestures returnHold{};
    };

    // Asks the runtime to run an app in place of this app once this frame ends, and to start this app again when that app quits. Throws `std::invalid_argument` when nothing is at the path, the address holds no "://" or the development server is not a "ws://" or "wss://" address.
    void requestLaunch(Launch launch);
    [[nodiscard]] const std::optional<Launch>& getLaunchRequest() const noexcept;

    // An app that carries the shader packages of 3D, for the apps around which it plays: its name, its `graphics3d` section of `haylen.json`, whose features say what its packages hold, and the folder `haylen-shaders` of its package, which shows no other file of it.
    struct ShaderHost {
        std::string app;
        Json settings;
        std::shared_ptr<const io::Package> packages;
    };

    // The app around this one whose shader packages of 3D it draws with, since its own package holds none, or null for an app that draws with its own or with those that the SDK keeps for its players.
    [[nodiscard]] const ShaderHost* getShaderHost() const noexcept;

    // The app whose shader packages of 3D an app takes that this one launches or embeds and that brings none: the app around this one that carries them, or else this app when it does, or null.
    [[nodiscard]] std::shared_ptr<const ShaderHost> getOfferedShaders() const;

    // Whether another app launched this one, so that quitting it starts that app again.
    [[nodiscard]] bool isLaunched() const noexcept;

    // Whether the app reaches native code, which an app that another app launched without native access does not, nor any app it launches in turn.
    [[nodiscard]] bool hasNativeAccess() const noexcept;

    // The development session of the player, which outlives every app that restarts under it, or null for an app outside development.
    [[nodiscard]] platform::DevelopmentSession* getDevelopmentSession() const noexcept;

    // The arguments that the launch of the process gave the app, every argument after `--` of its command line, such as the test that a UI test opens. An app that another app launched has none.
    [[nodiscard]] std::span<const std::string> getLaunchArguments() const noexcept;

    // Pauses the game: pausable scenes, autoloads, timers and tweens stop, those that run when paused start, and fixed steps stop accumulating. It publishes the event `Paused` or `Unpaused`, which the scenes that it stops or starts hear before the app.
    void setPaused(bool value);
    [[nodiscard]] bool isPaused() const noexcept;

    [[nodiscard]] AppState getAppState() const noexcept;
    [[nodiscard]] NetworkState getNetworkState() const noexcept;

    // Whether the app has a window. An engine that a hold of the process keeps without one runs `source/main.lua`, its frames, its sound and the outputs of other displays, lays its GUIs out at the size of its design and draws nothing of a window, and its app is in the background unless a display of a plugin shows it.
    [[nodiscard]] bool isWindowAttached() const noexcept;

    // Why the engine started: `window` for the window of the app, or the reason of the hold that started it without one, such as `car`.
    [[nodiscard]] std::string_view getLaunchReason() const noexcept;

    // Which product of the app the process runs, so an App Clip, which holds part of the content of the app, shows what it holds.
    [[nodiscard]] AppVariant getAppVariant() const noexcept;

    // Whether the engine plays an app that another app runs inside it, which hears no links, holds no background task and draws into a texture of the app around it.
    [[nodiscard]] bool isEmbedded() const noexcept;

    // The budget of the Lua of an embedded app, which holds whether or not the app runs in development, or none.
    [[nodiscard]] const std::optional<Budget>& getBudget() const noexcept;

    // Whether native UI of plugins covers the app, such as a full screen ad, a sign-in form or the screen of a plugin. A covered app is inactive, halted and muted whatever the lifecycle options say, and it comes back as it was once the last cover ends. The engine takes the cover of the platform at the start of every frame. A covered app draws one frame once the cover began, which stays on screen, and draws it again only when the window changes size or the app comes back from the background, while it draws nothing at all under an opaque screen.
    [[nodiscard]] bool isAppCovered() const noexcept;

    // Returns whether the app is halted, by a cover or by the lifecycle options in the current app state. A halted app still delivers asynchronous results and queued events, and an app in the background never renders.
    [[nodiscard]] bool isHalted() const noexcept;
    [[nodiscard]] const AppConfig::Lifecycle& getLifecycle() const noexcept;
    void setLifecycle(const AppConfig::Lifecycle& value);

    // Whether the output keeps playing while the app is in the background, which is on from the start when the app declared it to the system: the mode `audio` of `UIBackgroundModes` in the `Info.plist` of its bundle on Apple platforms and a service of the type `mediaPlayback` in its merged manifest on Android, while a platform that keeps every app running in the background lets every app play there. Turning it on in an app that declared nothing throws `std::invalid_argument`.
    void setBackgroundAudio(bool value);
    [[nodiscard]] bool isBackgroundAudio() const noexcept;

    // A simulated safe area replaces the one the device reports, to test layouts for other screens. The debug.safeArea option of haylen.json sets it at start.
    void setSafeAreaSimulation(std::optional<platform::SafeAreaSimulation> value);
    [[nodiscard]] const std::optional<platform::SafeAreaSimulation>& getSafeAreaSimulation() const noexcept;

    // The fold of a foldable or dual-screen device across the window in framebuffer pixels, the simulated one while a simulation replaces the fold that the device reports, or none. The debug.fold option of haylen.json sets the simulation at start, and the windowFoldChanged event announces every change of the fold or of the posture.
    [[nodiscard]] std::optional<platform::Fold> getFold() const;
    void setFoldSimulation(std::optional<platform::FoldSimulation> value);
    [[nodiscard]] const std::optional<platform::FoldSimulation>& getFoldSimulation() const noexcept;

    // The cutouts of the screen over the window in framebuffer pixels, those of the simulated device while a safe area simulation names one, which the windowCutoutsChanged event announces as they change.
    [[nodiscard]] std::span<const math::Rect2D> getCutouts() const noexcept;

    // Whether the screen is round, as the screen of many watches is, or the screen of the simulated device while a safe area simulation names one. The safe area of a round screen keeps to the largest square inside its circle.
    [[nodiscard]] bool isScreenRound() const noexcept;

    // The ambient mode of the screen of a watch, in which the platform plays a frame only when the mode changes and when the system asks for an update, about once a minute. The event `AmbientChanged` announces every change.
    [[nodiscard]] platform::Ambient getAmbient() const noexcept;

    // The screen edges that native views of plugins reserve, such as a banner ad, as the largest reservation on each edge in framebuffer pixels. The safe area of the viewport grows on each edge to cover them, so UI anchored to the safe area moves out of their way. The engine takes them at the start of every frame.
    [[nodiscard]] const math::Insets& getReservedInsets() const noexcept;

    // The plugins that haylen.json lists, in the order of their ids, with the version and the parameter defaults of their plugin.json and whether their native part runs on this platform. Throws std::runtime_error when a plugin.json of the package cannot be read.
    [[nodiscard]] std::vector<platform::NativePlugin> getNativePlugins() const;

    // The ids of the plugins whose native part runs, which the platform loaded or whose engine part joined the plugin set, in order.
    [[nodiscard]] std::vector<std::string> getNativeParts() const;

    // Whether the back button of the platform, the Menu button of the Apple TV remote and the Back button of Android, leaves the app, which is right on the root screen. Otherwise the app keeps the press, which reaches it as uiCancel, and an open UI popup always keeps it.
    void setBackLeavesApp(bool value) noexcept;
    [[nodiscard]] bool canBackLeaveApp() const noexcept;

    // Whether the app takes the next press of the back button of the platform: an app whose back does not leave it, a recoverable error screen, or a listener that consumes `BackRequested`.
    [[nodiscard]] bool isBackCaptured();

    // Whether the frame that rendered last drew the app complete, which no frame did before the first one rendered: the error screen or the update screen, or the app with its first scene loaded and nothing that a plugin draws still loading. A frame that renders nothing, such as one of an app in the background or covered by native UI, leaves the answer of the frame before. The platform shows the app for the first time with such a frame, so a splash screen hands over to the first real frame of the app.
    [[nodiscard]] bool isFrameComplete() const noexcept;

    // Whether nobody sees the app, as on a dedicated server, so it draws no picture after its first complete frame.
    [[nodiscard]] bool isUnseen() const noexcept;

    // The moment that counts as now for the input of the app, in nanoseconds of `platform::InputClock`, which an input without a time of its own takes and which tells how long ago the system took the others.
    [[nodiscard]] std::uint64_t getInputTime() const;

    // Whether the current frame draws the app, which it does unless the app is in the background, an opaque screen of a plugin hides it, a covered app already drew the frame that stays on screen under the cover, the window has no area or an app that redraws on change skips the frame. Plugins that prepare drawing before `haylen.stage.render` skip a frame that draws nothing.
    [[nodiscard]] bool isDrawing() const noexcept;

    // When the app updates and draws, which starts as the `window.redraw` of haylen.json. An app that redraws always updates and draws in every frame. An app that redraws on change updates its plugins and scenes and draws only in the frames that need it, and in the other frames it keeps its time, its timers, its event loop and the replies of the platform going and leaves the picture it drew last on the screen. A frame needs it when an event of the platform reached the app, the event loop ran work, an event reached a listener of the event bus, a timer fires, a tween plays, the scenes change, the window or the viewport changed, input is held, the app has not drawn a complete frame yet, the error screen shows, a capture or a read of the GPU waits, the app asked for it with `requestRedraw` or a plugin asked for it through `Frames::requestFrame`, and the `kSettleFrames` frames after such a frame need it too.
    void setRedraw(platform::Window::Redraw value) noexcept;
    [[nodiscard]] platform::Window::Redraw getRedraw() const noexcept;

    // An app that redraws on change draws this many frames after each frame that a change needed, because state that follows input a frame behind, such as the hover and the focus of the UI, settles only then.
    static constexpr int kSettleFrames = 2;

    // How often the log tells what an app that stands still after a lost GPU device waits for.
    static constexpr std::chrono::seconds kRestoringReport{5};

    // Why an app without an identifier, such as the screen of an app that did not load, keeps no files.
    static constexpr std::string_view kNoIdentityRefusal = "This screen belongs to no app, so it keeps no files.";

    // Asks an app that redraws on change to update and draw the next frame, for a change that the engine cannot see, such as state that code of the app moves by itself. An app that redraws always draws every frame anyway.
    void requestRedraw() noexcept;

    // The color that the engine paints behind the status bar while it shows, over everything the app drew there, or none to leave what the app drew. Only the visible area of the viewport takes it, so the clear color shows where letterbox bars cover the top of the screen.
    void setStatusBarColor(std::optional<math::Color> value) noexcept;
    [[nodiscard]] std::optional<math::Color> getStatusBarColor() const noexcept;

  private:
    // Registers the events that the engine and the services it owns publish.
    static void addEvents(TypeRegistry& types);
    void finishRestoring();
    void reportRestoring();
    [[nodiscard]] double getSecondsSinceLoss() const noexcept;
    void reportFailures(const std::vector<std::exception_ptr>& failures);

    // Tells the observers of the calls of the host that one runs, for as long as the scope lives. An observer added during the call hears the next one, so each hears the end of exactly the calls whose beginning it heard.
    class EntryScope final {
      public:
        EntryScope(const Engine& owner, std::string_view stage) noexcept;
        ~EntryScope();

        EntryScope(const EntryScope&) = delete;
        EntryScope& operator=(const EntryScope&) = delete;

      private:
        const Engine& engine;
        std::size_t entered;
    };

    [[noreturn]] static void throwMissingService(std::string_view service);
    void startApplication();
    void leaveErrorScreen();
    void showError(const core::AppError& error, bool resumable);
    void handWaitingInput();
    void handPostedInput();
    void renderInOuter();
    void endFrame(double frameSeconds);
    void takeEvent(const platform::Event& event);
    void dispatchEvent(const platform::Event& event);

    // The frames of the engine start the app once its holds ended and leave the error screen once the app recovered.
    friend class FrameRunner;

    std::unique_ptr<EngineState> state;
};

template <> struct EnumNames<haylen::core::Engine::AppState> : EnumTable<haylen::core::Engine::AppState> {
    static constexpr std::array<Entry, 3> kNames{{{"active", Value::Active}, {"inactive", Value::Inactive}, {"background", Value::Background}}};
};

template <> struct EnumNames<haylen::core::Engine::NetworkState> : EnumTable<haylen::core::Engine::NetworkState> {
    static constexpr std::array<Entry, 3> kNames{{{"unknown", Value::Unknown}, {"online", Value::Online}, {"offline", Value::Offline}}};
};

template <> struct EnumNames<haylen::core::Engine::AppVariant> : EnumTable<haylen::core::Engine::AppVariant> {
    static constexpr std::array<Entry, 2> kNames{{{"app", Value::App}, {"appClip", Value::AppClip}}};
};

template <> struct EnumNames<haylen::core::Engine::Phase> : EnumTable<haylen::core::Engine::Phase> {
    static constexpr std::array<Entry, 3> kNames{{{"frame", Value::Frame}, {"lifecycle", Value::Lifecycle}, {"reload", Value::Reload}}};
};

} // namespace haylen::core
