#include "platform/EmbeddedAppsService.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "graphics/DeviceCalls.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "io/ContractPackage.hpp"
#include "platform/ContractEvents.hpp"
#include "platform/ContractJson.hpp"

namespace haylen::platform {

// clang-format off
EmbeddedAppsService::EmbeddedAppsService() : apps([](const std::shared_ptr<App>& app) {
    app->lifetime.end();
    app->runtime->destroy();
}) {}
// clang-format on

void EmbeddedAppsService::start(core::Engine& owner, EmbeddedRuntimesPlugin& runtimes) noexcept {
    engine = &owner;
    plugin = &runtimes;
}

void EmbeddedAppsService::stop() {
    apps.clear();
}

// The service owns the package and the listener from the start of the call, so a call that fails releases both.
HaylenHandle EmbeddedAppsService::open(const EmbeddedAppsClient::Options& options, HaylenCallback listener, HaylenOwner owner) {
    std::shared_ptr<io::Package> given;
    if (options.package.isPresent()) {
        std::optional<std::string> location = options.location.empty() ? std::nullopt : std::optional(std::string(options.location));
        given = std::make_shared<io::ContractPackage>(options.package, location.value_or("embedded app"), location);
    }

    const auto app = std::make_shared<App>();
    app->listener = core::ContractCallback(listener);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);

    EmbeddedRuntime::Options settings = readOptions(options);
    settings.package = openPackage(options, std::move(given));
    // clang-format off
    app->runtime = graphics::DeviceCalls::run([&] { return plugin->create(std::move(settings)); });
    // clang-format on
    follow(app);
    return apps.add(app, lifetime);
}

void EmbeddedAppsService::start(HaylenHandle app) {
    const std::shared_ptr<EmbeddedRuntime> runtime = find(app);
    // clang-format off
    graphics::DeviceCalls::run([&] { runtime->start(); });
    // clang-format on
}

void EmbeddedAppsService::stop(HaylenHandle app) {
    find(app)->stop();
}

void EmbeddedAppsService::restart(HaylenHandle app) {
    find(app)->restart();
}

void EmbeddedAppsService::pause(HaylenHandle app) {
    find(app)->setPaused(true);
}

void EmbeddedAppsService::resume(HaylenHandle app) {
    find(app)->setPaused(false);
}

void EmbeddedAppsService::setSurface(HaylenHandle app, const EmbeddedAppsClient::Surface& surface) {
    const std::shared_ptr<EmbeddedRuntime> runtime = find(app);
    const Shape shape = readSurface(surface);
    // clang-format off
    graphics::DeviceCalls::run([&] { runtime->resize(shape.size, shape.density, shape.safeArea); });
    // clang-format on
}

void EmbeddedAppsService::focus(HaylenHandle app) {
    find(app)->setFocused(true);
}

void EmbeddedAppsService::blur(HaylenHandle app) {
    find(app)->setFocused(false);
}

void EmbeddedAppsService::setPlacement(HaylenHandle app, math::Rect2D area) {
    find(app)->setPlacement(area);
}

void EmbeddedAppsService::postInput(HaylenHandle app, const EventQueueClient::Event& event) {
    find(app)->handleEvent(ContractEvents::toEvent(event));
}

void EmbeddedAppsService::send(HaylenHandle app, std::string_view name, std::string_view data) {
    const std::shared_ptr<EmbeddedRuntime> runtime = find(app);
    const core::Json value = ContractJson::parse(data, "The data of a message to an embedded app");
    try {
        runtime->send(name, value);
    } catch (const std::logic_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

EmbeddedAppsClient::State EmbeddedAppsService::getState(HaylenHandle app) {
    const std::shared_ptr<EmbeddedRuntime> runtime = find(app);
    const EmbeddedRuntime::WindowRequests& requests = runtime->getWindowRequests();
    const math::Insets& area = runtime->getSafeArea();
    return {
        .status = core::ContractEnums::convert<EmbeddedAppsClient::Status>(runtime->getStatus(), "status of an embedded app"),
        .id = runtime->getId(),
        .surface = {.size = runtime->getSize(), .density = runtime->getDensity(), .safeArea = {.left = area.left, .top = area.top, .right = area.right, .bottom = area.bottom}},
        .focused = runtime->isFocused(),
        .exitStatus = runtime->getExitStatus(),
        .title = requests.title,
        .fullscreen = requests.fullscreen,
        .cursor = core::ContractEnums::convert<WindowClient::Cursor>(requests.cursor, "cursor"),
        .mouseMode = core::ContractEnums::convert<WindowClient::MouseMode>(requests.mouseMode, "mouse mode"),
        .orientation = core::ContractEnums::convert<DeviceScreenClient::Orientation>(requests.orientation, "orientation"),
    };
}

HaylenHandle EmbeddedAppsService::getTexture(HaylenHandle app, HaylenOwner owner) {
    const std::shared_ptr<EmbeddedRuntime> runtime = find(app);
    const graphics::TexturesClient textures = engine->findClient<graphics::TexturesClient>();
    if (!textures.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The app runs without the graphics of the engine, so no texture shows an embedded app.");
    }

    graphics::Texture texture = runtime->getTexture();
    return textures.fromInstance({.type = engine->getTypes().get<graphics::Texture>().getId(), .pointer = &texture}, owner);
}

void EmbeddedAppsService::close(HaylenHandle app) {
    apps.remove(app, std::format("The embedded app {}", app));
}

std::shared_ptr<io::Package> EmbeddedAppsService::openPackage(const EmbeddedAppsClient::Options& options, std::shared_ptr<io::Package> given) {
    if ((given != nullptr) != options.path.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An embedded app plays either the package at a path or the package of an object. Give one of the two.");
    }

    if (given) {
        return given;
    }

    const std::filesystem::path path(options.path);
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No app package is at \"{}\". Name a folder or a zip file that holds \"haylen.json\".", options.path));
    }

    return io::Package::open(path, options.location.empty() ? std::nullopt : std::optional(std::string(options.location)));
}

// A time that no budget takes becomes 0, which the runtime refuses with the times that it takes.
EmbeddedRuntime::Options EmbeddedAppsService::readOptions(const EmbeddedAppsClient::Options& options) {
    const Shape shape = readSurface(options.surface);
    EmbeddedRuntime::Options settings{.size = shape.size, .density = shape.density, .safeArea = shape.safeArea, .nativeAccess = options.nativeAccess, .developmentServer = std::string(options.developmentServer)};
    for (const HaylenString& argument : options.arguments) {
        settings.arguments.emplace_back(core::ContractValues::fromC(argument));
    }

    if (options.executionBudget != 0.0) {
        const std::chrono::duration<double> time(options.executionBudget);
        const bool taken = time >= EmbeddedRuntime::kMinBudgetTime && time <= EmbeddedRuntime::kMaxBudgetTime;
        settings.budget.time = taken ? std::chrono::round<std::chrono::milliseconds>(time) : std::chrono::milliseconds{0};
    }

    if (options.memoryBudget != 0) {
        settings.budget.memory = options.memoryBudget;
    }

    if (!options.bus.empty()) {
        settings.bus = options.bus;
    }

    const auto console = core::ContractEnums::check(options.console, "setting of the console");
    if (console != EmbeddedAppsClient::Console::Automatic) {
        settings.console = console == EmbeddedAppsClient::Console::On;
    }

    return settings;
}

EmbeddedAppsService::Shape EmbeddedAppsService::readSurface(const EmbeddedAppsClient::Surface& surface) noexcept {
    const bool sized = surface.size.x != 0.0F || surface.size.y != 0.0F;
    const EdgeInsets& area = surface.safeArea;
    return {.size = sized ? surface.size : kDefaultSize, .density = surface.density != 0.0F ? surface.density : 1.0F, .safeArea = {area.left, area.top, area.right, area.bottom}};
}

void EmbeddedAppsService::follow(const std::shared_ptr<App>& app) {
    using Event = EmbeddedAppsClient::Event;
    using Kind = EmbeddedAppsClient::EventKind;
    EmbeddedRuntime& runtime = *app->runtime;
    const std::weak_ptr<App> heard = app;
    const core::Lifetime lifetime = app->lifetime.getLifetime();
    // clang-format off
    runtime.statusChanged.connect([heard](EmbeddedRuntime::Status) { tell(heard, {.kind = Kind::Status}); }, {.owner = lifetime});
    runtime.logged.connect([heard](const EmbeddedRuntime::LogLine& line) {
        tell(heard, {.kind = Kind::Log, .text = line.text, .level = core::ContractEnums::convert<core::LogClient::Level>(line.level, "level of a line")});
    }, {.owner = lifetime});
    runtime.failed.connect([heard](const core::AppError& error, std::string_view phase) {
        const std::string traceback = error.getTraceback();
        const auto line = static_cast<std::uint32_t>(std::max(error.getLine(), 0));
        tell(heard, Event{.kind = Kind::Error, .text = error.getMessage(), .level = core::LogClient::Level::Error, .code = core::EnumNames<core::AppError::Code>::name(error.getCode()), .phase = phase, .file = error.getFile(), .line = line, .traceback = traceback});
    }, {.owner = lifetime});
    runtime.messageReceived.connect([heard](std::string_view name, const core::Json& data) {
        const std::string text = data.dump();
        tell(heard, {.kind = Kind::Message, .name = name, .data = text});
    }, {.owner = lifetime});
    runtime.windowRequested.connect([heard](const EmbeddedRuntime::WindowRequests&) { tell(heard, {.kind = Kind::Window}); }, {.owner = lifetime});
    runtime.quit.connect([heard](std::uint8_t) { tell(heard, {.kind = Kind::Quit}); }, {.owner = lifetime});
    // clang-format on
}

// The listener may close the app while it runs, so the call holds the app.
void EmbeddedAppsService::tell(const std::weak_ptr<App>& app, const EmbeddedAppsClient::Event& event) {
    const std::shared_ptr<App> held = app.lock();
    if (held && held->listener.isPresent()) {
        held->listener.invoke(EmbeddedAppsClient::Event::toC(event).header);
    }
}

std::shared_ptr<EmbeddedRuntime> EmbeddedAppsService::find(HaylenHandle app) const {
    const std::shared_ptr<App>* found = apps.find(app);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The embedded app {} was closed or its owner ended.", app));
    }

    return (*found)->runtime;
}

} // namespace haylen::platform
