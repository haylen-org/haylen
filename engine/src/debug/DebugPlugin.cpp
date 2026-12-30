#include "haylen/debug/DebugPlugin.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>

#include "debug/AudioDrawing.hpp"
#include "debug/ConsoleCommandsService.hpp"
#include "debug/ConsoleService.hpp"
#include "debug/DrawingsService.hpp"
#include "debug/FrameInspector.hpp"
#include "debug/GuiCommands.hpp"
#include "debug/InspectorRootsService.hpp"
#include "debug/InspectorService.hpp"
#include "debug/InspectorWindow.hpp"
#include "debug/MonitorsService.hpp"
#include "debug/RuntimeCommands.hpp"
#include "debug/SelectionOverlay.hpp"
#include "debug/StatisticsService.hpp"
#include "debug/StatsWindow.hpp"
#include "debug/TexturesWindow.hpp"
#include "debug/WindowFrame.hpp"
#include "debug/WindowsService.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/DebugView2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "platform/ConsoleRelay.hpp"

namespace haylen::debug {

void DebugPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.debug");
    definition.setName("Debug");
    definition.provide(*this);
    definition.provide(DrawingsClient::kName, drawingsService->getObject());
    definition.provide(MonitorsClient::kName, monitorsService->getObject());
    definition.provide(ConsoleCommandsClient::kName, consoleCommandsService->getObject());
    definition.provide(ConsoleClient::kName, consoleService->getObject());
    definition.provide(StatisticsClient::kName, statisticsService->getObject());
    definition.provide(InspectorClient::kName, inspectorService->getObject());
    definition.provide(InspectorRootsClient::kName, inspectorRootsService->getObject());
    definition.provide(WindowsClient::kName, windowsService->getObject());
    definition.require(input::Input::kService, inputObject);
    definition.require(graphics2d::Renderer2D::kService, rendererObject);
    definition.require(graphics::Viewport::kService, viewportObject);
    definition.require(text::FontLibrary::kService, fontsObject);
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::CrashReportsClient::kName, crashReportsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&DebugPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&DebugPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&DebugPlugin::renderUi>(core::Stages::kUi, {.before = {"haylen.ui"}, .after = {}});
    definition.hook<&DebugPlugin::renderOverlay>(core::Stages::kOverlay);
    definition.hook<&DebugPlugin::endFrame>(core::Stages::kEndFrame);
}

DebugPlugin::DebugPlugin(platform::DevelopmentSession* developmentSession, platform::ConsoleRelay& consoleRelay) : session(developmentSession), relay(consoleRelay), drawingsService(std::make_unique<DrawingsService>(*this)), monitorsService(std::make_unique<MonitorsService>(*this)), consoleCommandsService(std::make_unique<ConsoleCommandsService>(*this)), consoleService(std::make_unique<ConsoleService>(*this)), statisticsService(std::make_unique<StatisticsService>(*this)), inspectorService(std::make_unique<InspectorService>(*this)), inspectorRootsService(std::make_unique<InspectorRootsService>(*this)), windowsService(std::make_unique<WindowsService>(*this)), selectionOverlay(std::make_unique<debug::SelectionOverlay>()), audioDrawing(std::make_unique<AudioDrawing>()), development(developmentSession != nullptr) {}

DebugPlugin::~DebugPlugin() = default;

void DebugPlugin::start(core::Engine& engine) {
    core::TypeRegistry& types = engine.getTypes();
    types.add<BreadcrumbAdded>();
    types.add<ObjectCreated>();
    types.add<ObjectDestroyed>();
    owner = &engine;
    drawingsService->start(engine);
    monitorsService->start(engine);
    inspectorRootsService->start(engine);
    windowsService->start(engine);
    consoleCommandsService->start(engine);
    statisticsService->start(engine);
    consoleEnabled = development || engine.getConfig().debug.console || relay.isOpen();
    addBuiltInCommands(engine);

    // A crash report lives in the user data, so an app whose platform keeps the user data from it neither reads nor writes one, and only a platform that catches native crashes writes one.
    crashReports = platform::CrashReportsClient(crashReportsObject);
    if (engine.getStorage().isAvailable()) {
        readLastCrash(engine);
        if (crashReports.isPresent()) {
            const std::u8string report = (engine.getStorage().getRoot() / kCrashReportFile).u8string();
            crashReports.setReport(std::string(report.begin(), report.end()));
        }
    }

    // Statistics read before the composer finished a frame hold the counters of the composer, at zero.
    engine.getFrameComposer().reportStats(lastRendering);

    breadcrumbsChanged = true;
    engine.getService<input::Input>().on([this](const platform::Event& event) { handleKey(event); }, getLifetime());
    listener = core::Log::addListener([this](core::Log::Level level, std::string_view line) { record(level, line); });
    statsMode = engine.getConfig().debug.stats;
    statsDisplay.setItems(engine.getConfig().debug.statsItems);
    setObjectEvents(engine.getConfig().debug.objectEvents);
    drawings.insert(engine.getConfig().debug.drawings.begin(), engine.getConfig().debug.drawings.end());
    static_cast<void>(addDrawer(std::string(kAudioDrawing), [this, &engine](const DebugDrawClient& target) { audioDrawing->draw(engine, target); }, getLifetime()));
    overlay = engine.getService<haylen::graphics2d::Renderer2D>().addCanvasOverlay([this, &engine](graphics2d::Renderer2D& renderer) { drawOverlay(engine, renderer); }, getLifetime());

    statsWindow = std::make_shared<debug::StatsWindow>(engine, *this);
    inspectorWindow = std::make_shared<debug::InspectorWindow>(*this, inspector, development);
    texturesWindow = std::make_shared<debug::TexturesWindow>(engine, *this);
    inspector.addRoot(std::string(FrameInspector::kName), std::make_shared<FrameInspector>(engine.getFrameComposer()), getLifetime());
    builtInWindows.push_back(addWindow(statsWindow, getLifetime()));
    builtInWindows.push_back(addWindow(inspectorWindow, getLifetime()));
    builtInWindows.push_back(addWindow(texturesWindow, getLifetime()));

    // Only development gives the renderers something to offer their draws to, so outside it no draw ever offers itself. Other renderers, such as the one of 3D, take the picking from the plugin as they start.
    if (development) {
        engine.getService<haylen::graphics2d::Renderer2D>().setPicking(&picker);
    }
}

// The commands that scripts add hold functions of their runtime, which closes after the plugins stop.
void DebugPlugin::stop(core::Engine& engine) {
    for (core::Connection& command : std::exchange(builtInCommands, {})) {
        command.disconnect();
    }

    console.removeCommands();

    for (core::Connection& window : std::exchange(builtInWindows, {})) {
        window.disconnect();
    }

    // A window that failed as it showed ends the frame before the snapshot of the windows lets go of them.
    removeWindows([](const WindowEntry&) { return true; });
    windowSnapshot.clear();
    statsWindow.reset();
    inspectorWindow.reset();
    texturesWindow.reset();
    inspectorVisible = false;
    texturesVisible = false;
    picking = false;
    picker.clear();
    engine.getService<haylen::graphics2d::Renderer2D>().setPicking(nullptr);

    detachTrace();
    trace.reset();
    setPassTiming(false);
    overlay.disconnect();
    setObjectEvents(false);
    core::Log::removeListener(listener);
    removeMonitors([](const MonitorEntry&) { return true; });

    for (const std::shared_ptr<DrawerEntry>& entry : std::exchange(drawers, {})) {
        entry->plugin = nullptr;
    }

    drawings.clear();
    owner = nullptr;
}

void DebugPlugin::setDrawing(std::string_view name, bool enabled) {
    if (enabled) {
        drawings.emplace(name);
        return;
    }

    if (const auto found = drawings.find(name); found != drawings.end()) {
        drawings.erase(found);
    }
}

bool DebugPlugin::isDrawing(std::string_view name) const {
    return drawings.contains(name);
}

std::vector<std::string> DebugPlugin::getDrawings() const {
    return {drawings.begin(), drawings.end()};
}

// Every name keeps the place it had before, so the storage of a vector that the reader keeps holds the same names every frame.
void DebugPlugin::readDrawingNames(std::vector<std::string>& names) const {
    std::size_t count = 0;
    // clang-format off
    const auto add = [&names, &count](std::string_view name) {
        const auto end = names.begin() + static_cast<std::ptrdiff_t>(count);
        if (std::find(names.begin(), end, name) != end) {
            return;
        }

        if (count == names.size()) {
            names.emplace_back();
        }

        names[count++] = name;
    };
    // clang-format on
    add(kBoundsDrawing);
    for (const std::shared_ptr<DrawerEntry>& entry : drawers) {
        if (entry->isConnected()) {
            add(entry->name);
        }
    }

    names.resize(count);
    std::ranges::sort(names);
}

void DebugPlugin::DrawerEntry::disconnect() {
    if (plugin != nullptr) {
        std::erase_if(plugin->drawers, [this](const std::shared_ptr<DrawerEntry>& entry) { return entry.get() == this; });
        plugin = nullptr;
    }
}

core::Connection DebugPlugin::addDrawer(std::string name, Drawer drawer, core::Lifetime lifetime) {
    removeEndedDrawers();
    auto entry = std::make_shared<DrawerEntry>();
    entry->plugin = this;
    entry->name = std::move(name);
    entry->drawer = std::move(drawer);
    entry->owner = std::move(lifetime);
    drawers.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

// The bounds come last, around everything the canvas holds. A canvas that turns its debug drawings off, such as the one of the UI, gets none.
void DebugPlugin::drawOverlay(core::Engine& engine, graphics2d::Renderer2D& renderer) {
    if (drawings.empty() || !renderer.getCanvasOptions().debugDrawings) {
        return;
    }

    // The debug drawings draw over everything else the canvas holds and take no light.
    graphics2d::DebugDraw2D target(renderer, *engine.getService<text::FontLibrary>().getEngineFamily(), {.layer = std::numeric_limits<int>::max() / 2, .unshaded = true});
    draw(target.getClient());
    if (drawings.contains(kBoundsDrawing)) {
        renderer.drawBounds(*engine.getService<text::FontLibrary>().getEngineFamily(), kBoundsColor, kBoundsLabelSize);
    }
}

// A drawer may add or remove drawers while it draws, so the loop walks a copy and skips the ones removed meanwhile. The copy goes back into a member, which keeps its capacity for the next drawing. Each drawer starts with the depth test of a view of 3D on.
void DebugPlugin::draw(const debug::DebugDrawClient& target) {
    if (drawings.empty()) {
        return;
    }

    std::vector<std::shared_ptr<DrawerEntry>> snapshot = std::exchange(drawerSnapshot, {});
    snapshot.assign(drawers.begin(), drawers.end());
    for (const std::shared_ptr<DrawerEntry>& entry : snapshot) {
        if (entry->isConnected() && !entry->blocked && drawings.contains(entry->name)) {
            target.setDepthTest(true);
            entry->drawer(target);
        }
    }

    snapshot.clear();
    drawerSnapshot = std::move(snapshot);
    removeEndedDrawers();
}

// A drawer that comes takes the ones that ended out too, since no drawing pass runs while every drawing is off.
void DebugPlugin::removeEndedDrawers() {
    // clang-format off
    std::erase_if(drawers, [](const std::shared_ptr<DrawerEntry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        entry->plugin = nullptr;
        return true;
    });
    // clang-format on
}

void DebugPlugin::toggleDrawings() {
    if (!drawings.empty()) {
        drawings.clear();
        return;
    }

    std::vector<std::string> names;
    readDrawingNames(names);
    for (std::string& name : names) {
        drawings.insert(std::move(name));
    }
}

void DebugPlugin::record(core::Log::Level level, std::string_view line) {
    const std::scoped_lock lock(linesMutex);
    lines.push_back({.level = level, .message = std::string(line)});
    while (lines.size() > kLogLines) {
        lines.pop_front();
    }

    logChanged = true;
}

void DebugPlugin::addBreadcrumb(std::string message, core::Json data) {
    const double time = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    breadcrumbs.push({.time = time, .message = std::move(message), .data = std::move(data)});
    breadcrumbsChanged = true;
    owner->getEvents().emit(BreadcrumbAdded{.breadcrumb = &breadcrumbs.back()});
}

// A report that a crash left reads once, so the next start without a crash finds none.
void DebugPlugin::readLastCrash(core::Engine& engine) {
    lastCrash = nullptr;
    storage::UserStorage& files = engine.getStorage();
    if (!files.exists(kCrashReportFile)) {
        return;
    }

    core::Json report = core::Json::parse(files.readText(kCrashReportFile), nullptr, false);
    files.remove(kCrashReportFile);

    if (report.is_object() && report.contains("reason") && report.at("reason").is_string()) {
        lastCrash = std::move(report);
    }
}

// The context only changes with a breadcrumb or a log line, so a frame without them builds nothing.
void DebugPlugin::publishCrashContext(core::Engine& engine) {
    core::Json recent = core::Json::array();
    const std::size_t first = breadcrumbs.size() > kReportBreadcrumbs ? breadcrumbs.size() - kReportBreadcrumbs : 0;
    for (std::size_t index = first; index < breadcrumbs.size(); ++index) {
        recent.push_back({{"time", breadcrumbs[index].time}, {"message", cut(breadcrumbs[index].message)}, {"data", breadcrumbs[index].data}});
    }

    core::Json log = core::Json::array();
    {
        const std::scoped_lock lock(linesMutex);
        const std::size_t start = lines.size() > kReportLogLines ? lines.size() - kReportLogLines : 0;
        for (std::size_t index = start; index < lines.size(); ++index) {
            log.push_back({{"level", std::string(core::EnumNames<core::Log::Level>::name(lines[index].level))}, {"message", cut(lines[index].message)}});
        }
    }

    const core::AppConfig& config = engine.getConfig();
    core::Json context = {{"app", {{"name", config.name}, {"identifier", config.identifier}, {"version", config.version}, {"build", config.build}}}, {"breadcrumbs", std::move(recent)}, {"log", std::move(log)}};
    std::string text = context.dump(-1, ' ', false, core::Json::error_handler_t::replace);
    if (text.size() > crashReports.getContextRoom()) {
        context.erase("log");
        for (core::Json& breadcrumb : context.at("breadcrumbs")) {
            breadcrumb.erase("data");
        }

        text = context.dump(-1, ' ', false, core::Json::error_handler_t::replace);
    }

    crashReports.setContext(text);
}

std::string DebugPlugin::cut(std::string_view text) {
    return std::string(text.substr(0, kReportTextSize));
}

void DebugPlugin::readRecentLog(std::vector<debug::LogLine>& recent) const {
    const std::scoped_lock lock(linesMutex);
    recent.resize(lines.size());
    for (std::size_t index = 0; index < lines.size(); ++index) {
        recent[index].level = lines[index].level;
        recent[index].message = lines[index].message;
    }
}

// Events go through the queue because objects come and go on any thread. Every app that runs in the process, such as an embedded one, observes the objects by itself.
void DebugPlugin::setObjectEvents(bool value) {
    if (hasObjectEvents() == value || owner == nullptr) {
        return;
    }

    if (!value) {
        objectEvents.disconnect();
        return;
    }

    core::EventBus* events = &owner->getEvents();
    // clang-format off
    objectEvents = debug::ObjectCounter::addObserver([events](std::string_view type, bool created, std::size_t count) {
        if (created) {
            events->post(ObjectCreated{.type = std::string(type), .count = count});
            return;
        }

        events->post(ObjectDestroyed{.type = std::string(type), .count = count});
    });
    // clang-format on
}

debug::Stats DebugPlugin::captureStats(core::Engine& engine) const {
    return debug::Stats::capture(engine, lastRendering);
}

void DebugPlugin::updateStats(core::Engine& engine, debug::Stats& stats) const {
    stats.update(engine, lastRendering);
}

void DebugPlugin::MonitorEntry::disconnect() {
    if (plugin != nullptr) {
        plugin->removeMonitors([this](const MonitorEntry& entry) { return &entry == this; });
    }
}

core::Connection DebugPlugin::addMonitor(std::string name, debug::Monitor::Sampler sampler, core::Lifetime lifetime) {
    auto entry = std::make_shared<MonitorEntry>();
    entry->monitor = std::make_shared<debug::Monitor>(std::move(name), std::move(sampler));
    entry->owner = std::move(lifetime);
    removeMonitor(entry->monitor->getName());
    entry->plugin = this;
    monitors.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

bool DebugPlugin::removeMonitor(std::string_view name) {
    return removeMonitors([name](const MonitorEntry& entry) { return entry.monitor->getName() == name; });
}

bool DebugPlugin::removeMonitors(const std::function<bool(const MonitorEntry&)>& matches) {
    // clang-format off
    return std::erase_if(monitors, [&matches](const std::shared_ptr<MonitorEntry>& entry) {
        if (!matches(*entry)) {
            return false;
        }

        entry->plugin = nullptr;
        return true;
    }) > 0;
    // clang-format on
}

void DebugPlugin::readMonitors(std::vector<std::shared_ptr<debug::Monitor>>& registered) const {
    registered.resize(monitors.size());
    for (std::size_t index = 0; index < monitors.size(); ++index) {
        registered[index] = monitors[index]->monitor;
    }
}

void DebugPlugin::handleKey(const platform::Event& event) {
    if (event.type != platform::Event::Type::KeyDown || event.repeat) {
        return;
    }

    // The key of the statistics wins when the app gives two tools the same key, and the key of the inspector comes next.
    if (toggleKey && event.key == *toggleKey) {
        cycleStatsMode();
        return;
    }

    if (consoleEnabled && inspectorKey && event.key == *inspectorKey) {
        setInspectorVisible(!inspectorVisible);
        return;
    }

    if (drawKey && event.key == *drawKey) {
        toggleDrawings();
    }
}

void DebugPlugin::cycleStatsMode() noexcept {
    switch (statsMode) {
    case debug::StatsDisplay::Mode::Off:
        statsMode = debug::StatsDisplay::Mode::Compact;
        break;
    case debug::StatsDisplay::Mode::Compact:
        statsMode = debug::StatsDisplay::Mode::Full;
        break;
    case debug::StatsDisplay::Mode::Full:
        statsMode = debug::StatsDisplay::Mode::Off;
        break;
    }
}

// The pick of the last frame found its hit among the draws of the scenes of this one, which come before the interface. The GUI of the pick shows in the debug layer of the UI, under the windows of the debug tools, which the UI draws after the GUIs of the app, and an app without the UI shows none of them.
void DebugPlugin::renderUi(core::Engine& engine, const core::Plugin::StageContext& context) {
    if (!context.view->current) {
        return;
    }

    ui::Ui* ui = engine.findService<ui::Ui>();
    if (ui == nullptr) {
        return;
    }

    resolvePick();
    const bool surface = picking && inspectorVisible;
    if (!surface && picker.getSelected()) {
        picker.clear();
    }

    if (surface) {
        selectionOverlay->show(picker, *inspectorWindow, *ui, engine.getService<input::Input>(), static_cast<float>(engine.getClock().getUnscaledDelta()));
    }

    // The windows follow the real time of the frames, which the time scale and the pause leave alone.
    showWindows(*ui, static_cast<float>(engine.getClock().getUnscaledDelta()));
}

void DebugPlugin::showWindows(ui::Ui& ui, double seconds) {
    removeWindows([](const WindowEntry& entry) { return entry.owner.isEnded(); });
    windowSnapshot.assign(windows.begin(), windows.end());
    for (const std::shared_ptr<WindowEntry>& entry : windowSnapshot) {
        if (entry->isConnected() && !entry->blocked) {
            entry->frame->show(ui, seconds);
        }
    }

    windowSnapshot.clear();
}

void DebugPlugin::WindowEntry::disconnect() {
    if (plugin != nullptr) {
        plugin->removeWindows([this](const WindowEntry& entry) { return &entry == this; });
    }
}

core::Connection DebugPlugin::addWindow(std::shared_ptr<debug::Window> window, core::Lifetime lifetime) {
    if (!window) {
        throw std::invalid_argument("A window of the debug tools needs the object that describes it.");
    }

    auto entry = std::make_shared<WindowEntry>();
    entry->frame = std::make_shared<debug::WindowFrame>(std::move(window));
    entry->owner = std::move(lifetime);
    entry->plugin = this;
    windows.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

void DebugPlugin::removeWindows(const std::function<bool(const WindowEntry&)>& matches) {
    // clang-format off
    std::erase_if(windows, [&matches](const std::shared_ptr<WindowEntry>& entry) {
        if (!matches(*entry)) {
            return false;
        }

        entry->plugin = nullptr;
        return true;
    });
    // clang-format on
}

std::shared_ptr<ui::Gui> DebugPlugin::findWindow(std::string_view title) const {
    for (const std::shared_ptr<WindowEntry>& entry : windows) {
        if (entry->frame->getWindow().getTitle() == title) {
            return entry->frame->getGui();
        }
    }

    return nullptr;
}

void DebugPlugin::resolvePick() {
    std::optional<debug::Picking::Tag> hit;
    if (!picker.takeResult(hit)) {
        return;
    }

    if (hit && inspector.select(*hit)) {
        picker.select(*hit);
        return;
    }

    inspector.clearSelection();
    picker.clear();
}

void DebugPlugin::setPicking(bool value) {
    if (value && !development) {
        throw std::logic_error("The pick on the screen works only in development runs, such as the runs of \"haylen app run\".");
    }

    picking = value;
}

void DebugPlugin::setInspectorVisible(bool value) {
    if (value && !consoleEnabled) {
        throw std::logic_error("The inspector is off outside development runs. Set \"debug.console\" to true in \"haylen.json\" to turn it on.");
    }

    inspectorVisible = value;
    if (!inspectorVisible) {
        inspector.highlight({});
    }
}

void DebugPlugin::setTexturesVisible(bool value) {
    if (value) {
        requireTexturesWindow();
    }

    texturesVisible = value;
}

void DebugPlugin::showTexture(const graphics::Texture& texture, const graphics::TextureDisplay& display) {
    requireTexturesWindow();
    texturesWindow->choose(texture, display);
    texturesVisible = true;
}

void DebugPlugin::requireTexturesWindow() const {
    if (!consoleEnabled) {
        throw std::logic_error("The texture window is off outside development runs. Set \"debug.console\" to true in \"haylen.json\" to turn it on.");
    }
}

void DebugPlugin::readTextures(std::vector<graphics::Texture>& textures) const {
    texturesWindow->readTextures(textures);
}

// A trace of a number of frames stops at the start of the next frame, since the profiler records the end of the last one after the plugins end their frame.
void DebugPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    picker.beginFrame();
    if (tracing && traceFramesLeft && *traceFramesLeft <= 0) {
        detachTrace();
    }

    runRelayedLines(engine);
}

void DebugPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool DebugPlugin::isMoving() const {
    const bool windowShown = std::ranges::any_of(windows, [](const std::shared_ptr<WindowEntry>& entry) { return !entry->blocked && entry->frame->isOpen(); });
    return statsMode != debug::StatsDisplay::Mode::Off || inspectorVisible || tracing || windowShown;
}

// The lines of the console and the inspections may change what the app shows, which an app that redraws on change draws in the next frame.
void DebugPlugin::runRelayedLines(core::Engine& engine) {
    std::vector<platform::ConsoleRelay::Request> requests = relay.take();
    if (!requests.empty()) {
        engine.requestRedraw();
    }

    for (const platform::ConsoleRelay::Request& request : requests) {
        if (!consoleEnabled) {
            request.reply({.ok = false, .output = "The console is off outside development runs. Set \"debug.console\" to true in \"haylen.json\" to turn it on."});
            continue;
        }

        request.reply(console.run(request.line));
    }

    for (const platform::ConsoleRelay::ListReply& reply : relay.takeCommandRequests()) {
        reply(consoleEnabled ? describeCommands() : core::Json::array());
    }

    for (const platform::ConsoleRelay::Inspection& inspection : relay.takeInspections()) {
        answerInspection(inspection.path, inspection.reply);
    }
}

// Inspecting reads the values of the app and never changes them, so a tool may look at the app while it runs.
void DebugPlugin::answerInspection(const std::vector<std::string>& path, const std::function<void(bool ok, const core::Json& result)>& reply) {
    if (!consoleEnabled) {
        reply(false, {{"code", "unsupported"}, {"message", "The inspector is off outside development runs. Set \"debug.console\" to true in \"haylen.json\" to turn it on."}});
        return;
    }

    core::Json entries = core::Json::array();
    try {
        debug::Inspector::Listing listing;
        inspector.list(path, listing);
        for (const debug::Inspector::Entry& entry : listing.entries) {
            entries.push_back(debug::Inspector::describeEntry(entry));
        }
    } catch (const std::exception& error) {
        reply(false, {{"code", "invalidPath"}, {"message", core::ExceptionText::describe(error)}});
        return;
    }
    reply(true, {{"path", debug::Inspector::joinPath(path)}, {"entries", std::move(entries)}});
}

core::Json DebugPlugin::describeCommands() const {
    core::Json commands = core::Json::array();
    for (const debug::Console::Command* command : console.getCommands()) {
        core::Json arguments = core::Json::array();
        for (const debug::Console::Parameter& parameter : command->parameters) {
            arguments.push_back(std::string(debug::Console::kindName(parameter.kind)) + (parameter.optional ? "?" : ""));
        }

        commands.push_back({{"name", command->name}, {"usage", debug::Console::describeUsage(*command)}, {"help", command->help}, {"arguments", std::move(arguments)}});
    }

    return commands;
}

void DebugPlugin::captureGpu(int frames, graphics::Device::CaptureCallback done, core::Lifetime lifetime) {
    graphics::Device& graphics = owner->getGraphics();
    const std::filesystem::path folder = owner->getStorage().getRoot() / kGpuCaptureFolder;
    if (graphics.getCaptureSupport().tool != gpu::CaptureTool::None) {
        std::filesystem::create_directories(folder);
    }

    // clang-format off
    graphics.captureFrames(frames, folder / makeCaptureName(), [this, frames, done = lifetime.guard(std::move(done))](core::Result<std::filesystem::path> path) {
        reportCapture(frames, path);
        done(std::move(path));
    }, getLifetime());
    // clang-format on
}

std::string DebugPlugin::makeCaptureName() {
    const auto now = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
    const auto day = std::chrono::floor<std::chrono::days>(now);
    const std::chrono::year_month_day date{day};
    const std::int64_t milliseconds = (now - day).count();
    return std::format("{:04}-{:02}-{:02}-{:02}-{:02}-{:02}-{:03}", static_cast<int>(date.year()), static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()), milliseconds / 3600000, milliseconds / 60000 % 60, milliseconds / 1000 % 60, milliseconds % 1000);
}

void DebugPlugin::reportCapture(int frames, const core::Result<std::filesystem::path>& path) {
    if (!path.isOk()) {
        const std::string& error = path.getFailure().message;
        const std::string line = std::format("The GPU capture failed: {}", error);
        core::Log::warning("{}", line);

        if (session != nullptr) {
            session->report({{"gpuCapture", {{"ok", false}, {"error", error}}}});
        }

        return;
    }

    const std::u8string text = path.getValue().u8string();
    const std::string shown(text.begin(), text.end());
    const std::string_view tool = core::EnumNames<gpu::CaptureTool>::kNames[static_cast<std::size_t>(owner->getGraphics().getCaptureSupport().tool)].first;
    const std::string line = std::format("The GPU capture of {} {} is in \"{}\".", frames, frames == 1 ? "frame" : "frames", shown);
    core::Log::info("{}", line);

    if (session != nullptr) {
        session->report({{"gpuCapture", {{"ok", true}, {"path", shown}, {"tool", tool}, {"frames", frames}}}});
    }
}

void DebugPlugin::startTrace(std::optional<int> frames, std::size_t capacity) {
    if (tracing) {
        throw std::logic_error("A trace is already recording. Stop it with \"debug.stopTraceAsync\" before starting another.");
    }

    if (frames && *frames < 1) {
        throw std::invalid_argument("A trace records at least 1 frame.");
    }

    trace = std::make_shared<debug::TraceRecorder>(capacity);
    trace->nameThread("frame");
    owner->getProfiler().setTraceRecorder(trace);
    owner->getJobs().setTraceRecorder(trace);
    debug::TraceRecorder::setThreadRecorder(trace.get());
    traceFramesLeft = frames;
    lastGpuFrame = 0;
    lastPassFrame = 0;
    tracing = true;
    owner->getGraphics().setPassTiming(true);
}

std::shared_ptr<debug::TraceRecorder> DebugPlugin::stopTrace() {
    detachTrace();
    return std::exchange(trace, nullptr);
}

void DebugPlugin::detachTrace() {
    if (!tracing) {
        return;
    }

    owner->getProfiler().setTraceRecorder(nullptr);
    owner->getJobs().setTraceRecorder(nullptr);
    debug::TraceRecorder::setThreadRecorder(nullptr);
    tracing = false;
    owner->getGraphics().setPassTiming(passTiming);
}

// A trace keeps the passes measured until it stops.
void DebugPlugin::setPassTiming(bool value) {
    passTiming = value;
    owner->getGraphics().setPassTiming(passTiming || tracing);
}

// The times of a frame stay until the GPU finished another, so the trace takes each frame once by its number. The passes run one after another, so the last one ends where their frame ends.
void DebugPlugin::recordGpuTimes(core::Engine& engine) {
    const graphics::Device& device = engine.getGraphics();
    const double now = debug::TraceRecorder::now();
    if (const std::optional<gpu::Device::GpuFrameTime> time = device.getGpuFrameTime(); time && time->frame != lastGpuFrame) {
        trace->recordGpu("gpuFrame", now, time->seconds);
        lastGpuFrame = time->frame;
    }

    const std::span<const gpu::Device::PassTime> passes = device.getPassTimes();
    if (passes.empty() || passes.front().frame == lastPassFrame) {
        return;
    }

    lastPassFrame = passes.front().frame;
    double total = 0.0;
    for (const gpu::Device::PassTime& pass : passes) {
        total += pass.seconds;
    }

    double reached = now - total;
    for (const gpu::Device::PassTime& pass : passes) {
        reached += pass.seconds;
        trace->recordGpuPass(pass.label, reached, pass.seconds);
    }
}

// The commands that read the GUIs, which an app without the UI does not have.
void DebugPlugin::addGuiCommands(ui::Ui& ui) {
    using Kind = debug::Console::Kind;
    // clang-format off
    builtInCommands.push_back(console.addCommand({.name = "guiTree", .help = "Lists the nodes of every mounted GUI with their place, their states, how many times they painted and what their kind adds, such as the view of a native view.", .parameters = {}, .handler = [&ui](const core::Json&) {
        return debug::GuiCommands::describeTree(ui);
    }}));
    builtInCommands.push_back(console.addCommand({.name = "guiStyle", .help = "Lists the style of the node with the id, every value with the layer that gave it, such as \"guiStyle play\".", .parameters = {{.kind = Kind::String}}, .handler = [&ui](const core::Json& arguments) {
        return debug::GuiCommands::describeStyle(ui, arguments[0].get_ref<const std::string&>());
    }}));
    builtInCommands.push_back(console.addCommand({.name = "guiFocus", .help = "Shows the path of the focus and the targets that the search of the focus saw in the last frame.", .parameters = {}, .handler = [&ui](const core::Json&) {
        return debug::GuiCommands::describeFocus(ui);
    }}));
    builtInCommands.push_back(console.addCommand({.name = "guiEvents", .help = "Lists the events that the nodes reported in the last frames, or turns the log of the events on or off.", .parameters = {{.kind = Kind::Boolean, .optional = true}}, .handler = [&ui](const core::Json& arguments) {
        if (arguments.empty()) {
            return debug::GuiCommands::describeEvents(ui);
        }

        ui.getContext().getInspector().setInspecting(arguments[0].get<bool>());
        return std::string(arguments[0].get<bool>() ? "The log of the events is on." : "The log of the events is off.");
    }}));
    builtInCommands.push_back(console.addCommand({.name = "guiCounters", .help = "Shows how many nodes measured, arranged, resolved their style and painted again in the last frame.", .parameters = {}, .handler = [&ui](const core::Json&) {
        return debug::GuiCommands::describeCounters(ui);
    }}));
    builtInCommands.push_back(console.addCommand({.name = "layoutBounds", .help = "Draws the bounds, the margins, the paddings and the clips of the nodes of every GUI, or switches them when the line leaves the state out.", .parameters = {{.kind = Kind::Boolean, .optional = true}}, .handler = [&ui](const core::Json& arguments) {
        ui::GuiInspector& guis = ui.getContext().getInspector();
        guis.setLayoutBoundsVisible(arguments.empty() ? !guis.isLayoutBoundsVisible() : arguments[0].get<bool>());
        return std::string(guis.isLayoutBoundsVisible() ? "The layout bounds show." : "The layout bounds are hidden.");
    }}));
    // clang-format on
}

void DebugPlugin::addBuiltInCommands(core::Engine& engine) {
    using Kind = debug::Console::Kind;
    // clang-format off
    builtInCommands.push_back(console.addCommand({.name = "stats", .help = "Shows the statistics in the mode \"off\", \"compact\" or \"full\", or in the next mode when the line names none.", .parameters = {{.kind = Kind::String, .optional = true}}, .handler = [this](const core::Json& arguments) {
        if (arguments.empty()) {
            cycleStatsMode();
            return std::format("The statistics are \"{}\".", core::EnumNames<debug::StatsDisplay::Mode>::name(statsMode));
        }

        const std::string& name = arguments[0].get_ref<const std::string&>();
        const std::optional<debug::StatsDisplay::Mode> mode = core::EnumNames<debug::StatsDisplay::Mode>::fromName(name);
        if (!mode) {
            throw std::invalid_argument(std::format("The statistics mode \"{}\" is unknown. It is \"off\", \"compact\" or \"full\".", name));
        }

        statsMode = *mode;
        return std::format("The statistics are \"{}\".", name);
    }}));
    builtInCommands.push_back(console.addCommand({.name = "draw", .help = "Turns the debug drawing it names on or off, such as \"physics2d\" or \"bounds2d\", or switches it when the line leaves the state out. Without a name it switches every drawing.", .parameters = {{.kind = Kind::String, .optional = true}, {.kind = Kind::Boolean, .optional = true}}, .handler = [this](const core::Json& arguments) {
        if (arguments.empty()) {
            toggleDrawings();
            return std::string(drawings.empty() ? "The drawings are off." : "The drawings are on.");
        }

        const std::string& name = arguments[0].get_ref<const std::string&>();
        std::vector<std::string> names;
        readDrawingNames(names);
        if (std::ranges::find(names, name) == names.end()) {
            throw std::invalid_argument(std::format("There is no drawing \"{}\". The drawings are {}.", name, describeNames(names)));
        }

        const bool enabled = arguments.size() > 1 ? arguments[1].get<bool>() : !isDrawing(name);
        setDrawing(name, enabled);
        return std::format("The drawing \"{}\" is {}.", name, enabled ? "on" : "off");
    }}));
    builtInCommands.push_back(console.addCommand({.name = "timeScale", .help = "Sets the time scale of the app, such as 0.5 for half speed, or shows it when the line leaves it out.", .parameters = {{.kind = Kind::Number, .optional = true}}, .handler = [&engine](const core::Json& arguments) {
        if (!arguments.empty()) {
            engine.getClock().setTimeScale(arguments[0].get<double>());
        }

        return std::format("The time scale is {:g}.", engine.getClock().getTimeScale());
    }}));
    builtInCommands.push_back(console.addCommand({.name = "pause", .help = "Pauses or resumes the app, or switches between the two when the line leaves the state out.", .parameters = {{.kind = Kind::Boolean, .optional = true}}, .handler = [&engine](const core::Json& arguments) {
        engine.setPaused(arguments.empty() ? !engine.isPaused() : arguments[0].get<bool>());
        return std::string(engine.isPaused() ? "The app is paused." : "The app runs.");
    }}));
    builtInCommands.push_back(console.addCommand({.name = "restart", .help = "Restarts the app.", .parameters = {}, .handler = [&engine](const core::Json&) {
        engine.requestRestart();
        return std::string("The app restarts.");
    }}));
    builtInCommands.push_back(console.addCommand({.name = "inspect", .help = "Lists the values at a path of the inspector, such as \"scenes.1\", or its roots when the line names none.", .parameters = {{.kind = Kind::String, .optional = true}}, .handler = [this](const core::Json& arguments) {
        const std::vector<std::string> path = debug::Inspector::splitPath(arguments.empty() ? std::string_view() : arguments[0].get_ref<const std::string&>());
        std::string text;
        debug::Inspector::Listing listing;
        inspector.list(path, listing);
        for (const debug::Inspector::Entry& entry : listing.entries) {
            text += std::format("{}{}  {}{}{}", text.empty() ? "" : "\n", entry.key, entry.type, entry.value.empty() ? "" : "  ", entry.value);
        }

        return text;
    }}));
    builtInCommands.push_back(console.addCommand({.name = "set", .help = "Sets a value at a path of the inspector, such as \"set watched.player.speed 300\" or \"set watched.player.position 10, 20\".", .parameters = {{.kind = Kind::String}, {.kind = Kind::Text}}, .handler = [this](const core::Json& arguments) {
        const std::string& path = arguments[0].get_ref<const std::string&>();
        inspector.set(debug::Inspector::splitPath(path), arguments[1].get_ref<const std::string&>());
        return std::format("Set \"{}\".", path);
    }}));
    builtInCommands.push_back(console.addCommand({.name = "inspector", .help = "Shows or hides the inspector window, or switches it when the line leaves the state out.", .parameters = {{.kind = Kind::Boolean, .optional = true}}, .handler = [this](const core::Json& arguments) {
        setInspectorVisible(arguments.empty() ? !inspectorVisible : arguments[0].get<bool>());
        return std::string(inspectorVisible ? "The inspector shows." : "The inspector is hidden.");
    }}));
    builtInCommands.push_back(console.addCommand({.name = "textures", .help = "Shows or hides the window of the textures on the GPU, or switches it when the line leaves the state out.", .parameters = {{.kind = Kind::Boolean, .optional = true}}, .handler = [this](const core::Json& arguments) {
        setTexturesVisible(arguments.empty() ? !texturesVisible : arguments[0].get<bool>());
        return std::string(texturesVisible ? "The texture window shows." : "The texture window is hidden.");
    }}));
    if (ui::Ui* ui = engine.findService<ui::Ui>()) {
        addGuiCommands(*ui);
    }

    builtInCommands.push_back(console.addCommand({.name = "runtimes", .help = "Lists the apps that the app runs inside it with their number, their status, their size, their title and what their last run left behind.", .parameters = {}, .handler = [&engine](const core::Json&) {
        return debug::RuntimeCommands::describe(engine);
    }}));
    builtInCommands.push_back(console.addCommand({.name = "runtime", .help = "Runs a line on the console of the embedded app with the number, such as \"runtime 1 guiTree\", and logs its answer.", .parameters = {{.kind = Kind::Integer}, {.kind = Kind::Text}}, .handler = [this, &engine](const core::Json& arguments) {
        debug::RuntimeCommands::run(engine, arguments[0].get<std::int64_t>(), arguments[1].get<std::string>(), getLifetime());
        return std::string("The embedded app runs the line in its next frame, and its answer goes to the log.");
    }}));
    builtInCommands.push_back(console.addCommand({.name = "debugView2d", .help = "Shows a view of the canvases of the screen in place of their picture, such as \"overdraw\", how many draws cover each pixel, or their picture again with \"none\". Without a name it lists the views.", .parameters = {{.kind = Kind::String, .optional = true}}, .handler = [&engine](const core::Json& arguments) {
        using Names = core::EnumNames<graphics2d::DebugView2D>;
        graphics2d::Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
        if (arguments.empty()) {
            return std::format("The debug view of 2D is \"{}\". Name \"none\" or \"overdraw\" to show another one.", Names::name(renderer.getDebugView()));
        }

        const std::string& asked = arguments[0].get_ref<const std::string&>();
        const std::optional<graphics2d::DebugView2D> view = Names::fromName(asked);
        if (!view) {
            throw std::invalid_argument(std::format("The debug view \"{}\" is unknown. Name \"none\" or \"overdraw\".", asked));
        }

        renderer.setDebugView(*view);
        return std::string(*view == graphics2d::DebugView2D::None ? "The canvases show their picture." : "The canvases show how many draws cover each pixel, from yellow through red to black.");
    }}));
    builtInCommands.push_back(console.addCommand({.name = "gpuCapture", .help = "Captures the next frames of the GPU, 1 unless the line names more, with the capture tool of the graphics API, and prints the path of the file once it ends.", .parameters = {{.kind = Kind::Integer, .optional = true}}, .handler = [this, &engine](const core::Json& arguments) {
        const int frames = arguments.empty() ? 1 : arguments[0].get<int>();
        captureGpu(frames, [](core::Result<std::filesystem::path>) {});
        const std::string_view tool = core::EnumNames<gpu::CaptureTool>::kNames[static_cast<std::size_t>(engine.getGraphics().getCaptureSupport().tool)].first;
        return std::format("Capturing the next {} {} with \"{}\".", frames, frames == 1 ? "frame" : "frames", tool);
    }}));
    // clang-format on
}

// Names a list of names as a sentence does, such as `"bounds2d" and "physics2d"`.
std::string DebugPlugin::describeNames(const std::vector<std::string>& names) {
    std::string text;
    for (std::size_t index = 0; index < names.size(); ++index) {
        const std::string_view separator = index == 0 ? "" : (index + 1 == names.size() ? " and " : ", ");
        text += std::format("{}\"{}\"", separator, names[index]);
    }

    return text;
}

void DebugPlugin::setScriptMemory(std::function<std::size_t()> reader) {
    if (reader && scriptMemory) {
        throw std::logic_error("The statistics already show the memory of one language of the app. Count the memory of the other language through the service \"haylen.core.Memory\".");
    }

    scriptMemory = std::move(reader);
}

std::size_t DebugPlugin::getScriptMemory() const {
    return scriptMemory ? scriptMemory() : 0;
}

void DebugPlugin::setScriptSignals(std::function<void(std::vector<core::EventBus::Topic>&)> reader) {
    if (reader && scriptSignals) {
        throw std::logic_error("The statistics already show the signals of one language of the app. Show the counts of the other language through the service \"haylen.debug.Monitors\".");
    }

    scriptSignals = std::move(reader);
}

// The reader fills the storage of the list again, so the signals that the overlay shows every frame allocate nothing.
void DebugPlugin::readScriptSignals(std::vector<core::EventBus::Topic>& signals) const {
    if (scriptSignals) {
        scriptSignals(signals);
        return;
    }

    signals.clear();
}

void DebugPlugin::setScriptValues(debug::Inspector::Provider* value) {
    if (value != nullptr && inspector.hasScripts()) {
        throw std::logic_error("The inspector already shows the values of one language of the app. Add a root for the other language through the service \"haylen.debug.InspectorRoots\".");
    }

    inspector.setScripts(value);
}

void DebugPlugin::unwatch(std::string_view name) noexcept {
    inspector.unwatch(name);
}

const core::TypeRegistry& DebugPlugin::getTypes() const {
    if (owner == nullptr) {
        throw std::logic_error("The debug plugin watches objects only once it started.");
    }

    return owner->getTypes();
}

void DebugPlugin::renderOverlay(core::Engine& engine, const core::Plugin::StageContext&) {
    drawLabels(engine);
    if (statsMode != debug::StatsDisplay::Mode::Compact) {
        return;
    }

    statsDisplay.drawCompact(engine, lastRendering);
}

void DebugPlugin::addLabel(math::Vec2 position, std::string_view text, float size, math::Color color) {
    labels.push_back({.position = position, .size = size, .color = color, .first = labelText.size(), .length = text.size()});
    labelText.append(text);
}

// Each label sits centered above its point in a dark panel, and the highest canvas order keeps the labels above every canvas of the app.
void DebugPlugin::drawLabels(core::Engine& engine) {
    if (labels.empty()) {
        return;
    }

    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    text::FontFamily& family = *engine.getService<text::FontLibrary>().getEngineFamily();
    const float unit = engine.getWindow().getPixelDensity() / engine.getService<graphics::Viewport>().getPixelsPerUnit().y;
    const float padding = kLabelPadding * unit;
    canvas.begin({.order = std::numeric_limits<int>::max()});
    for (const Label& label : labels) {
        const std::string_view content(labelText.data() + label.first, label.length);
        const text::Style style{.size = label.size * unit, .color = label.color};
        const float width = family.measure(content, style).x;
        const float height = family.getFaces().regular->getLineHeight(style.size);
        const math::Rect2D panel{label.position.x - width * 0.5F - padding, label.position.y - kLabelLift * unit - height - padding * 2.0F, width + padding * 2.0F, height + padding * 2.0F};
        canvas.drawRect(panel, kLabelBackground);
        canvas.drawText(family, content, {panel.x + padding, panel.y + padding}, style);
    }

    labels.clear();
    labelText.clear();
}

// The composer has just submitted the frame, so the counters of the composer and of every renderer are complete, and monitors sample what the frame left behind. A monitor may add or remove monitors while it samples, so the loop walks a copy, kept in a member like the copy of the drawers, and skips the ones removed meanwhile.
void DebugPlugin::endFrame(core::Engine& engine, const core::Plugin::StageContext& stage) {
    lastRendering.clear();
    if (stage.drawing) {
        engine.getFrameComposer().reportStats(lastRendering);
    }

    if ((logChanged.exchange(false) || std::exchange(breadcrumbsChanged, false)) && crashReports.isPresent()) {
        publishCrashContext(engine);
    }

    if (!texturesVisible) {
        texturesWindow->release();
    }

    if (tracing) {
        if (stage.drawing) {
            recordGpuTimes(engine);
        }

        if (traceFramesLeft) {
            --*traceFramesLeft;
        }
    }

    std::vector<std::shared_ptr<MonitorEntry>> snapshot = std::exchange(monitorSnapshot, {});
    snapshot.assign(monitors.begin(), monitors.end());
    for (const std::shared_ptr<MonitorEntry>& entry : snapshot) {
        if (entry->isConnected() && !entry->blocked) {
            entry->monitor->sample();
        }
    }

    snapshot.clear();
    monitorSnapshot = std::move(snapshot);
    removeMonitors([](const MonitorEntry& entry) { return entry.owner.isEnded(); });
}

} // namespace haylen::debug
