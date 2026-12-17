#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "core/ErrorScreen.hpp"
#include "core/kernel/EventsService.hpp"
#include "core/kernel/FrameRunner.hpp"
#include "core/kernel/FramesService.hpp"
#include "core/kernel/JobsService.hpp"
#include "core/kernel/PluginScope.hpp"
#include "core/kernel/PluginsService.hpp"
#include "core/kernel/ProfilerService.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "core/kernel/StartHoldsService.hpp"
#include "core/kernel/TypesService.hpp"
#include "graphics/ViewportMapping.hpp"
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
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "platform/DisplaysService.hpp"
#include "platform/EnginePlatform.hpp"
#include "platform/Host.hpp"

namespace haylen::core {

// Everything one engine owns, kept out of the public header so apps do not compile every subsystem.
struct EngineState {
    EngineState(platform::Host& owner, std::shared_ptr<io::Package> source, AppConfig settings, std::unique_ptr<Application> app) : host(owner), kernel(owner.getKernel()), services(&kernel.getServices()), package(std::move(source)), config(std::move(settings)), application(std::move(app)), appTextField(owner.getTextInput()), clock(1.0 / config.fixedRate, config.maxFrameTime, config.maxFixedSteps), events(types, frameQueue) {}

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
    std::unique_ptr<graphics::FrameComposer> composer;

    std::unique_ptr<assets::Manager> assets;
    std::unique_ptr<SceneManager> scenes;
    std::unique_ptr<PluginScope> plugins;

    std::shared_ptr<text::Font> defaultFont;
    std::unique_ptr<JobSystem> jobs;
    Engine::EntryObserver* entryObserver = nullptr;

    std::unique_ptr<ErrorScreen> errorScreen;
    bool recoverable = false;
    bool recovering = false;
    bool cancelled = false;
    Engine::Phase phase = Engine::Phase::Frame;

    // Whether an error left a lifecycle scope since the frame began, which makes the error the engine reports next a lifecycle error.
    bool lifecycleFailed = false;

    // The requests of frames and the marks of incomplete frames that plugins push.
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

    // The side of the engine that faces the platform, the mapping of the viewport and the runner of the frames, which reach everything above through this state and go first.
    std::unique_ptr<platform::EnginePlatform> platform;
    std::unique_ptr<graphics::ViewportMapping> viewportMapping;
    std::unique_ptr<FrameRunner> frameRunner;
};

} // namespace haylen::core
