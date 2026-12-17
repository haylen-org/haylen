#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/ErrorScreen.hpp"
#include "core/kernel/EventsService.hpp"
#include "core/kernel/FramesService.hpp"
#include "core/kernel/JobsService.hpp"
#include "core/kernel/PluginScope.hpp"
#include "core/kernel/PluginsService.hpp"
#include "core/kernel/ProfilerService.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "core/kernel/StartHoldsService.hpp"
#include "core/kernel/TypesService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/StartHolds.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "platform/DisplaysService.hpp"
#include "platform/Host.hpp"

namespace haylen::core {

// Everything one engine owns, kept out of the public header so apps do not compile every subsystem.
struct EngineState {
    EngineState(platform::Host& owner, std::shared_ptr<io::Package> source, AppConfig settings, std::unique_ptr<Application> app) : host(owner), kernel(owner.getKernel()), services(&kernel.getServices()), package(std::move(source)), config(std::move(settings)), application(std::move(app)), lifecycle(config.lifecycle), appTextField(owner.getTextInput()), clock(1.0 / config.fixedRate, config.maxFrameTime, config.maxFixedSteps), events(types, frameQueue) {}

    platform::Host& host;
    Kernel& kernel;

    // The services of the engine, which find the services of the process when the engine has no provider of its own.
    ServiceRegistry services;
    PluginsService pluginsService;
    // The services of the contract that belong to this engine, made once the parts they serve exist.
    std::unique_ptr<TypesService> typesService;
    std::unique_ptr<EventsService> eventsService;
    std::unique_ptr<JobsService> jobsService;
    std::unique_ptr<FramesService> framesService;
    std::unique_ptr<ProfilerService> profilerService;
    std::unique_ptr<StartHoldsService> startHoldsService;
    platform::DisplaysService displaysService;
    std::shared_ptr<io::Package> package;
    AppConfig config;
    std::unique_ptr<Application> application;
    AppConfig::Lifecycle lifecycle;
    input::AppTextField appTextField;
    std::unique_ptr<graphics::Device> graphics;
    std::unique_ptr<content::ContentManager> content;
    std::unique_ptr<audio::Mixer> audio;
    std::unique_ptr<storage::UserStorage> storage;
    graphics::Viewport viewport;
    input::Input input;
    input::GestureRecognizer gestures;
    input::ActionMaps actions;
    input::VirtualInput virtualInput;
    input::PointerEmulation pointerEmulation;
    FrameClock clock;
    TypeRegistry types;
    FrameQueue frameQueue;
    EventBus events;
    TimerScheduler timers;
    TweenManager tweens;
    debug::Profiler profiler;
    std::unique_ptr<platform::Bridge> platform;
    std::unique_ptr<platform::System> system;
    std::unique_ptr<input::GamepadMotion> gamepadMotion;
    std::unique_ptr<platform::Displays> displays;
    std::unique_ptr<platform::Outputs> outputs;
    std::unique_ptr<platform::Accessibility> accessibility;
    std::unique_ptr<platform::Screens> screens;
    std::unique_ptr<graphics::FrameComposer> composer;

    std::unique_ptr<assets::Manager> assets;
    std::unique_ptr<SceneManager> scenes;
    std::unique_ptr<PluginScope> plugins;

    std::shared_ptr<text::Font> defaultFont;
    std::unique_ptr<JobSystem> jobs;
    Engine::EntryObserver* entryObserver = nullptr;
    Engine::EventLoopPoll loopPoll;
    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepads{};
    bool gamepadsPolled = false;

    // The input of the player that arrived since the stage `haylen.stage.input` of the last frame, in its order, and the storage that the stage hands to the listeners, which the next frame reuses.
    std::vector<platform::Event> queuedInput;
    std::vector<platform::Event> deliveredInput;
    // What the displays that plugins provide reported since the last frame, which the platform stage handles like the reports of the platform, in storage that every frame reuses.
    std::vector<platform::Event> displayNews;

    // The window, the keyboard, the network and the gamepads as the app last heard of them, so every change is published once. A connected gamepad keeps its name here so its disconnection can report it.
    bool fullscreen = false;
    math::Vec2 windowPosition;
    platform::Orientation orientation = platform::Orientation::Landscape;
    bool turnScreenShown = false;
    math::Rect safeRect;
    math::Insets reservedInsets;
    std::optional<platform::SafeAreaSimulation> safeAreaSimulation;
    std::optional<platform::FoldSimulation> foldSimulation;
    std::optional<platform::Fold> fold;

    // The cutouts of the screen over the window in framebuffer pixels, and the storage that each frame reads them into.
    std::vector<math::Rect> cutouts;
    std::vector<math::Rect> readCutouts;

    bool backLeavesApp = true;
    std::optional<math::Color> statusBarColor;
    math::Rect keyboardFrame;
    Engine::NetworkState network = Engine::NetworkState::Unknown;
    std::array<std::optional<std::string>, input::Input::kMaxGamepads> gamepadNames;

    std::unique_ptr<ErrorScreen> errorScreen;
    bool recoverable = false;
    bool recovering = false;
    bool cancelled = false;
    Engine::Phase phase = Engine::Phase::Frame;

    // Whether an error left a lifecycle scope since the frame began, which makes the error the engine reports next a lifecycle error.
    bool lifecycleFailed = false;

    Engine::AppState appState = Engine::AppState::Active;

    // An app in the foreground is active only while its window has the focus, no interruption of the system, such as a phone call, holds it and no native UI of a plugin covers it.
    bool focused = true;
    // Whether the platform put the window of the app in the background, while a display that a plugin provides may still show the app, such as a car display while the phone is locked.
    bool windowSuspended = false;
    // Whether the app has a window, which an engine that a hold started without one lacks.
    bool windowAttached = host.getLaunchReason() == platform::Host::kWindowLaunchReason;
    bool interrupted = false;
    bool covered = false;

    // Whether the screen of a plugin that covers the app is opaque, so the app draws nothing under it.
    bool hiddenByScreen = false;

    // Whether the app declared to the system that it plays audio in the background, which the output then does from the start, whether the output keeps playing there now, and whether it stands still there because no voice plays, so the system may suspend the app.
    const bool backgroundAudioDeclared = host.isBackgroundAudioDeclared();
    bool backgroundAudio = backgroundAudioDeclared;
    bool backgroundSilent = false;

    // Whether the covered app drew the frame that stays on screen under the cover, which a halted app would only draw again the same, until the window changes size or the app comes back from the background.
    bool coveredFrameDrawn = false;

    // Whether the current frame draws the app, which it decides before the plugins begin it, and whether a frame updated while the window system took no frame, which the first frame that it takes again draws.
    bool drawing = false;
    bool drawMissed = false;

    // When the app updates and draws, whether something asked for the next frame of an app that redraws on change, how many frames it still draws to settle after the last frame that a change needed, and how many events had reached a listener of the event bus when the frame before decided.
    platform::Window::Redraw redraw = config.window.redraw;
    bool redrawRequested = true;
    int settleFrames = 0;
    std::uint64_t heardEvents = 0;

    // Whether the frame that rendered last drew the app complete, which no frame did before the first one rendered, and the requests of frames and marks of incomplete frames that plugins push.
    bool frameComplete = false;
    Frames frames;

    bool started = false;

    // The holds that keep the app from starting, and whether the app waits for them to end.
    StartHolds startHolds{clock};
    bool applicationPending = false;

    // Whether the app starts, from the start of the engine until the start of the application and the steps it began finished, which the reports of its errors tell.
    bool starting = false;

    // The phase of the error that shows, as its record names it.
    std::string_view errorPhase;

    bool running = true;
    std::uint8_t exitStatus = 0;
    bool restartRequested = false;
    std::optional<Engine::Launch> launchRequest;
};

} // namespace haylen::core
