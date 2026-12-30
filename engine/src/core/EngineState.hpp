#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/AssetsService.hpp"
#include "assets/TypesService.hpp"
#include "content/PackSourcesService.hpp"
#include "core/ErrorScreen.hpp"
#include "core/ErrorScreensService.hpp"
#include "core/kernel/AppConfigService.hpp"
#include "core/kernel/AppService.hpp"
#include "core/kernel/EventsService.hpp"
#include "core/kernel/FrameRunner.hpp"
#include "core/kernel/FramesService.hpp"
#include "core/kernel/JobsService.hpp"
#include "core/kernel/PluginScope.hpp"
#include "core/kernel/PluginsService.hpp"
#include "core/kernel/ProfilerService.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "core/kernel/SnapshotStoresService.hpp"
#include "core/kernel/SnapshotsService.hpp"
#include "core/kernel/StageHooksService.hpp"
#include "core/kernel/StartHoldsService.hpp"
#include "core/kernel/TypesService.hpp"
#include "haylen/assets/Manager.hpp"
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
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/StartHolds.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "io/FileSystemsService.hpp"
#include "io/FilesService.hpp"
#include "io/MountedPackage.hpp"
#include "io/MountsService.hpp"
#include "platform/DisplaysService.hpp"
#include "platform/EnginePlatform.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/NativeOverlays.hpp"

namespace haylen::core {

// Everything one engine owns, kept out of the public header so apps do not compile every subsystem.
struct EngineState {
    EngineState(const Engine::Setup& setup, std::shared_ptr<io::Package> source, AppConfig settings, std::unique_ptr<Application> app, PluginSet set) : kernel(setup.kernel), window(setup.window), launches(setup.launches), nativeOverlays(setup.nativeOverlays), systemState(setup.systemState), nativeReplies(setup.nativeReplies), pluginStreams(setup.pluginStreams), providedDisplays(setup.providedDisplays), launchReason(setup.launchReason), appVariant(setup.appVariant), unseen(setup.unseen), embedded(setup.embedded), budget(setup.budget), outer(setup.outer), inputClock(setup.inputClock), pluginSet(std::move(set)), services(&kernel.getServices()), package(std::move(source)), config(std::move(settings)), application(std::move(app)), clock(1.0 / config.fixedRate, config.maxFrameTime, config.maxFixedSteps), events(types, frameQueue) {}

    Kernel& kernel;
    platform::Window& window;
    const platform::LaunchStack& launches;
    const platform::NativeOverlays& nativeOverlays;
    platform::SystemStateService& systemState;
    platform::NativeRepliesService& nativeReplies;
    platform::PluginStreams& pluginStreams;
    platform::ProvidedDisplays& providedDisplays;
    const std::string launchReason;
    const Engine::AppVariant appVariant;
    const bool unseen;
    const bool embedded;
    const std::optional<Engine::Budget> budget;
    const std::optional<Engine::Outer> outer;
    const platform::InputClock::Source inputClock;

    // The plugins of the engine, which are released after everything below went, since the assets, the jobs and the types of a plugin call it until they end.
    PluginSet pluginSet;

    // The services of the engine, which find the services of the process when the engine has no provider of its own.
    ServiceRegistry services;
    PluginsService pluginsService;
    // The services of the contract that belong to this engine, made once the parts they serve exist.
    std::unique_ptr<AppService> appService;
    std::unique_ptr<AppConfigService> appConfigService;
    std::unique_ptr<TypesService> typesService;
    std::unique_ptr<EventsService> eventsService;
    std::unique_ptr<JobsService> jobsService;
    std::unique_ptr<FramesService> framesService;
    std::unique_ptr<ProfilerService> profilerService;
    std::unique_ptr<StartHoldsService> startHoldsService;
    std::unique_ptr<SnapshotsService> snapshotsService;
    std::unique_ptr<SnapshotStoresService> snapshotStoresService;
    platform::DisplaysService displaysService{providedDisplays, Owners(kernel)};
    // The package of the app with the packages that plugins mount over it and the file systems they mount by scheme, which the engine plays.
    io::MountedPackage package;
    std::unique_ptr<io::FilesService> filesService;
    std::unique_ptr<io::MountsService> mountsService;
    std::unique_ptr<io::FileSystemsService> fileSystemsService;
    AppConfig config;
    std::unique_ptr<Application> application;
    std::unique_ptr<graphics::Device> graphics;
    std::unique_ptr<content::ContentManager> content;
    // The sources of packs of plugins, which the content manager asks before the content server.
    std::unique_ptr<content::PackSourcesService> packSourcesService;
    std::unique_ptr<storage::UserStorage> storage;
    FrameClock clock;
    TypeRegistry types;
    FrameQueue frameQueue;
    EventBus events;
    debug::Profiler profiler;
    std::unique_ptr<graphics::FrameComposer> composer;

    std::unique_ptr<assets::Manager> assets;
    // The asset types of plugins and the assets that plugins hold, which the asset manager serves.
    std::unique_ptr<assets::TypesService> assetTypesService;
    std::unique_ptr<assets::AssetsService> assetsService;
    std::unique_ptr<PluginScope> plugins;
    std::unique_ptr<StageHooksService> stageHooksService;

    std::unique_ptr<JobSystem> jobs;
    std::vector<std::shared_ptr<Engine::EntryObserver>> entryObservers;

    // The error that stopped the app with the screen of the engine, which draws while no screen that a plugin adds to `errorScreensService` shows the error.
    std::unique_ptr<ErrorScreen> errorScreen;
    std::unique_ptr<ErrorScreensService> errorScreensService;
    bool recoverable = false;
    bool recovering = false;
    bool cancelled = false;
    Engine::Phase phase = Engine::Phase::Frame;

    // Whether an error left a lifecycle scope since the frame began, which makes the error the engine reports next a lifecycle error.
    bool lifecycleFailed = false;

    // The input that the app and plugins posted for the next frame, and the input that the frame hands the player, which reuse their storage.
    std::vector<platform::Event> postedInput;
    std::vector<platform::Event> handedInput;

    // The requests of frames and the marks of incomplete frames that plugins push.
    Frames frames;

    bool started = false;

    // Whether the files of the app load again after another GPU device replaced a lost one, while the app stands still.
    bool restoringGraphics = false;

    // When the last GPU device was lost, and when the log told last what the app waits for since.
    std::chrono::steady_clock::time_point graphicsLost;
    std::chrono::steady_clock::time_point restoringTold;

    // The seconds of the frame of an embedded app that drew and waits for the frame of the app around it, or none.
    std::optional<double> waitingFrame;

    // The holds that keep the app from starting, and whether the app waits for them to end.
    StartHolds startHolds{clock};

    // The parts of the state of the simulation of the app, which plugins and the app add.
    Snapshots snapshots{events};
    bool applicationPending = false;

    // Whether the app starts, from the start of the engine until the start of the application and the steps it began finished, which the reports of its errors tell.
    bool starting = false;

    // The phase of the error that shows, as its record names it.
    std::string_view errorPhase;
    // The last error that came while the error screen showed another one, which the log takes once however many frames raise it.
    std::string laterError;

    bool running = true;
    std::uint8_t exitStatus = 0;
    bool restartRequested = false;
    std::optional<Engine::Launch> launchRequest;

    // The side of the engine that faces the platform and the runner of the frames, which reach everything above through this state and go first.
    std::unique_ptr<platform::EnginePlatform> platform;
    std::unique_ptr<FrameRunner> frameRunner;
};

} // namespace haylen::core
