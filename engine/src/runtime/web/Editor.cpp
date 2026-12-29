#include "runtime/web/Editor.hpp"

#include <emscripten/emscripten.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/StartHolds.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/ConsoleRelay.hpp"
#include "platform/native/LibraryLoader.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/web/Bridge.hpp"
#include "runtime/web/Call.hpp"

// clang-format off
EM_JS(void, haylen_js_started, (const char* json), {
    Module.haylenRuntime.reportStarted(JSON.parse(UTF8ToString(json)));
});

EM_JS(double, haylen_js_project_budget, (int bytes), {
    const budget = Module.haylenRuntime.projectBudget;
    return bytes !== 0 ? budget.bytes : budget.files;
});

EM_JS(void, haylen_js_complete_request, (double request, int ok, const char* json), {
    Module.haylenRuntime.editor.completeRequest(request, ok !== 0, JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_stopped, (int status), {
    Module.haylenRuntime.page.reportStopped(status);
});

EM_JS(void, haylen_js_stats, (const char* json), {
    Module.haylenRuntime.page.reportStats(JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_reloaded, (const char* json), {
    Module.haylenRuntime.page.reportReloaded(JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_answer_debug, (const char* json), {
    Module.haylenRuntime.editor.debugger.receive(JSON.parse(UTF8ToString(json)));
});

EM_JS(char*, haylen_js_editor_location, (), {
    const storageNamespace = Module.haylenRuntime.userData.storageNamespace;
    return stringToNewUTF8(self.location.origin + (storageNamespace === undefined ? "" : "/" + storageNamespace));
});
// clang-format on

namespace haylen::platform::web {

void Editor::hearPlayer(const core::EmbeddingClient::Report& report) {
    Process::getCurrent().getCapabilities().get<Editor>().hear(report);
}

void Editor::hearReload(const core::Json& report) {
    Process::getCurrent().getCapabilities().get<Editor>().reportReloaded(report);
}

void Editor::hearError(std::string_view report) {
    Process::getCurrent().getCapabilities().get<Editor>().reportError(report);
}

// A frame without an engine, such as the empty screen of a stopped player, still answers the changes that the editor applied.
void Editor::hear(const core::EmbeddingClient::Report& report) {
    core::Engine* engine = Player::getEngine();
    switch (report.kind) {
    case core::EmbeddingClient::ReportKind::Started:
        reportStarted(*engine);
        return;
    case core::EmbeddingClient::ReportKind::StartFailed:
        reportStartFailed(core::Json::parse(report.failure));
        return;
    case core::EmbeddingClient::ReportKind::Stopped:
        startHeld = false;
        reportStopped();
        return;
    case core::EmbeddingClient::ReportKind::FrameFinished:
        if (engine != nullptr) {
            reportFrame(*engine);
            refuseConsole(*engine);
        }

        // A run that ended on the empty screen plays no app, since its package holds no files.
        if (!Player::isPlaying()) {
            cancelRuns("The package holds no files, so there is no app to run. Write its files first, such as \"source/main.lua\".");
        }

        finishFrame();
        return;
    case core::EmbeddingClient::ReportKind::DeviceChanged:
        return;
    }
}

core::Json Editor::describeApp(const core::Engine& engine) {
    const core::AppConfig& config = engine.getConfig();
    return {{"name", config.name}, {"identifier", config.identifier}, {"version", config.version}, {"build", config.build}};
}

void Editor::reportStarted(core::Engine& engine) {
    lastStats = emscripten_get_now();
    const core::Json app = describeApp(engine);
    haylen_js_started(app.dump().c_str());

    // The engine of an app whose start waits runs frames before the main script does, so the runs hear of the app only once it starts or an error stops its start.
    const core::Json error = engine.getErrorRecord();
    startHeld = error.is_null() && engine.getStartHolds().isHeld();
    if (!startHeld) {
        answerRuns(app, error);
        return;
    }

    engine.getEvents().on<core::Engine::AppStarted>([this, app](const auto&, core::EventBus::Event&) { answerRuns(app, nullptr); }, {.priority = core::EventBus::kBeforeApp, .once = true, .owner = lifetime.getLifetime()});
}

void Editor::answerRuns(const core::Json& app, const core::Json& error) {
    startHeld = false;
    for (const PendingRequest& pending : std::exchange(pendingRuns, {})) {
        completeRequest(pending.request, true, {{"revision", pending.revision}, {"app", app}, {"error", error}});
    }
}

void Editor::reportStartFailed(const core::Json& error) {
    for (const PendingRequest& pending : std::exchange(pendingRuns, {})) {
        completeRequest(pending.request, true, {{"revision", pending.revision}, {"app", core::Json()}, {"error", error}});
    }

    cancelApplies("The app could not start, so nothing took the changes.");
}

void Editor::reportError(std::string_view report) {
    const core::Json error = core::Json::parse(report);
    if (startHeld && !pendingRuns.empty()) {
        answerRuns(describeApp(*Player::getEngine()), error);
        return;
    }

    const bool answered = !pendingRuns.empty() && error.value("phase", "") == "startup";
    if (!answered) {
        Bridge::reportError(report);
    }
}

void Editor::reportStopped() noexcept {
    haylen_js_stopped(Process::getCurrent().getExitStatus());
}

// The debug plugin answers the lines of the console and the inspections, so an app that removed it refuses them.
void Editor::refuseConsole(const core::Engine& engine) {
    if (engine.findService<debug::DebugPlugin>() != nullptr) {
        return;
    }

    const std::string reason = "The app removed the plugin \"haylen.debug\", which brings the developer console and the inspector.";
    ConsoleRelay& relay = Process::getCurrent().getConsoleRelay();
    for (const ConsoleRelay::Request& request : relay.take()) {
        request.reply({.ok = false, .output = reason});
    }

    for (const ConsoleRelay::Inspection& inspection : relay.takeInspections()) {
        inspection.reply(false, {{"code", "unsupported"}, {"message", reason}});
    }
}

void Editor::reportFrame(core::Engine& engine) {
    const double now = emscripten_get_now();
    if (now - lastStats < kStatsInterval) {
        return;
    }

    lastStats = now;
    haylen_js_stats(getFrameStatistics(engine).dump().c_str());
}

// A frame that took the changes of the requests answers them, with the report of hot reload when the changes did anything. Changes that touched no file the app loaded answer with no report.
void Editor::finishFrame() {
    const DevelopmentSession* session = Player::getDevelopmentSession();
    if (pendingApplies.empty() || (session != nullptr && session->hasChanges())) {
        frameReports.clear();
        return;
    }

    for (const PendingRequest& pending : std::exchange(pendingApplies, {})) {
        completeRequest(pending.request, true, {{"revision", pending.revision}, {"report", findReport(pending.revision)}});
    }

    frameReports.clear();
}

// A request answers with the last report of the frame that brought the package to its revision or past it, so a report of an earlier revision never answers it.
core::Json Editor::findReport(int applied) const {
    const auto found = std::ranges::find_if(frameReports.rbegin(), frameReports.rend(), [applied](const core::Json& report) { return report.value("revision", std::int64_t{0}) >= applied; });
    return found == frameReports.rend() ? core::Json() : *found;
}

// A result may hold text of the app that is not UTF-8, such as the output of a console line or a value of the inspector, whose wrong bytes the page receives replaced.
void Editor::completeRequest(double request, bool ok, const core::Json& result) {
    haylen_js_complete_request(request, ok ? 1 : 0, result.dump(-1, ' ', false, core::Json::error_handler_t::replace).c_str());
}

const char* Editor::getLastError() const noexcept {
    return lastError.c_str();
}

void Editor::requireEditable() {
    if (content::Bootstrap::find() != nullptr) {
        throw Call::Error("notEditable", "The release runtime of the app plays only its protected release, so the page cannot change its files.");
    }
}

void Editor::requirePlaying() {
    if (!Player::isPlaying()) {
        throw Call::Error("notRunning", "No app plays, so there is nothing to apply the changes to. Run the app first.");
    }
}

std::string Editor::readPath(const core::Json& operation, const char* key) {
    const auto found = operation.find(key);
    if (found == operation.end() || !found->is_string()) {
        throw Call::Error("invalidRequest", std::string("An edit needs the path \"") + key + "\" as a string.");
    }

    std::string path;
    try {
        path = io::Path::normalize(found->get<std::string>());
    } catch (const std::invalid_argument& error) {
        throw Call::Error("invalidPath", error.what());
    }

    if (path.empty()) {
        throw Call::Error("invalidPath", "An edit names a file by its path in the package, such as \"source/main.lua\", not an empty path.");
    }

    return path;
}

// An edit is `{op: "write", path, bytes}` with the index of its buffer, `{op: "remove", path}` or `{op: "rename", from, to}`.
std::vector<Editor::Edit> Editor::readEdits(const char* operations, std::span<const std::vector<std::byte>> contents) {
    const core::Json list = core::Json::parse(operations, nullptr, false);
    if (!list.is_array()) {
        throw Call::Error("invalidRequest", "The request \"edit\" needs its \"operations\" as a list, each a \"write\", a \"remove\" or a \"rename\".");
    }

    std::vector<Edit> edits;
    edits.reserve(list.size());
    for (const core::Json& operation : list) {
        const auto op = operation.is_object() ? operation.find("op") : operation.end();
        const std::string name = op != operation.end() && op->is_string() ? op->get<std::string>() : std::string();
        const std::optional<Edit::Kind> kind = EditOperations::fromName(name);
        if (!kind) {
            throw Call::Error("invalidRequest", "An edit is a \"write\", a \"remove\" or a \"rename\", not \"" + name + "\".");
        }

        Edit edit{.kind = *kind};
        if (edit.kind == Edit::Kind::Rename) {
            edit.path = readPath(operation, "from");
            edit.target = readPath(operation, "to");
        } else {
            edit.path = readPath(operation, "path");
        }

        if (edit.kind == Edit::Kind::Write) {
            const auto buffer = operation.find("bytes");
            if (buffer == operation.end() || !buffer->is_number_unsigned() || buffer->get<std::size_t>() >= contents.size()) {
                throw Call::Error("invalidRequest", "The write of \"" + edit.path + "\" names no buffer of the batch.");
            }

            const std::vector<std::byte>& content = contents[buffer->get<std::size_t>()];
            const auto* first = reinterpret_cast<const std::uint8_t*>(content.data());
            edit.bytes.assign(first, first + content.size());
        }

        edits.push_back(std::move(edit));
    }

    return edits;
}

// The batch plays its edits in order against what the package holds, so a remove or a rename that finds no file fails the whole batch before it changed anything.
void Editor::checkEdits(const std::vector<Edit>& edits) {
    FileSizes files = measure(Player::getOverlay());
    for (const Edit& edit : edits) {
        if (edit.kind == Edit::Kind::Write) {
            files[edit.path] = edit.bytes.size();
            continue;
        }

        const auto found = files.find(edit.path);
        if (found == files.end()) {
            throw Call::Error("missingFile", "The package holds no file \"" + edit.path + "\" to " + (edit.kind == Edit::Kind::Remove ? "remove." : "rename."));
        }

        const std::uint64_t size = found->second;
        files.erase(found);
        if (edit.kind == Edit::Kind::Rename) {
            files[edit.target] = size;
        }
    }

    checkBudget(files);
}

Editor::FileSizes Editor::measure(const io::Package& package) {
    FileSizes files;
    for (const std::string& path : package.list("")) {
        files[path] = package.getFileSize(path);
    }

    return files;
}

void Editor::checkBudget(const FileSizes& files) {
    std::uint64_t bytes = 0;
    for (const auto& [path, size] : files) {
        bytes += size;
    }

    const auto allowedFiles = static_cast<std::uint64_t>(haylen_js_project_budget(0));
    const auto allowedBytes = static_cast<std::uint64_t>(haylen_js_project_budget(1));
    if (files.size() > allowedFiles || bytes > allowedBytes) {
        throw Call::Error("projectBudget", "The project may hold " + std::to_string(allowedFiles) + " files and " + std::to_string(allowedBytes) + " bytes, and the package would hold " + std::to_string(files.size()) + " files and " + std::to_string(bytes) + " bytes.");
    }
}

int Editor::edit(const char* operations, const std::uint32_t* buffers, int count) {
    // clang-format off
    return Call::answer(lastError, [&] {
        requireEditable();
        const std::vector<std::vector<std::byte>> contents = Bridge::readBuffers(buffers, count);
        std::vector<Edit> edits = readEdits(operations, contents);
        checkEdits(edits);

        io::OverlayPackage& overlay = Player::getOverlay();
        for (Edit& change : edits) {
            if (change.kind == Edit::Kind::Rename && change.target == change.path) {
                continue;
            }

            if (change.kind == Edit::Kind::Write) {
                overlay.setFile(change.path, std::move(change.bytes));
            } else if (change.kind == Edit::Kind::Remove) {
                overlay.removeFile(change.path);
            } else {
                overlay.setFile(change.target, overlay.read(change.path));
                overlay.removeFile(change.path);
                touched.push_back(change.target);
            }
            touched.push_back(std::move(change.path));
        }
        return ++revision;
    });
    // clang-format on
}

// The project of an editor comes from the page and its storage namespace, which names a project whose `haylen.json` names no identifier, so the identifier and the database of its user data belong to the same project.
std::shared_ptr<io::Package> Editor::createEditorPackage() {
    return std::make_shared<io::MemoryPackage>("editor", std::map<std::string, std::vector<std::uint8_t>>{}, editorLocation());
}

std::string Editor::editorLocation() {
    char* location = haylen_js_editor_location();
    std::string text(location);
    std::free(location);
    return text;
}

// The app stops, and the empty package waits for the files of the page until `run` starts it.
int Editor::clearFiles() {
    // clang-format off
    return Call::answer(lastError, [this] {
        requireEditable();
        dropChanges();
        Player::stage(std::make_shared<io::OverlayPackage>(createEditorPackage()));
        cancelRuns(kStopped);
        cancelApplies(kStopped);
        return ++revision;
    });
    // clang-format on
}

// Without development there is no module graph to reload modules in place, so the app restarts with the edited files, and the request answers at once.
int Editor::applyChanges(double request) {
    // clang-format off
    return Call::answer(lastError, [this, request] {
        requireEditable();
        requirePlaying();
        const std::vector<std::string> changed = std::exchange(touched, {});
        if (DevelopmentSession* session = Player::getDevelopmentSession()) {
            session->addChanges(changed, revision);
            pendingApplies.push_back({.request = request, .revision = revision});
            return 1;
        }

        const std::string reason = "The page outside development restarts the app with its changes.";
        core::Json files = core::Json::array();
        for (const std::string& path : changed) {
            files.push_back({{"path", path}, {"change", "restart"}, {"reason", reason}});
        }

        Player::restart();
        completeRequest(request, true, {{"revision", revision}, {"report", {{"revision", revision}, {"outcome", "restart"}, {"restarted", true}, {"reason", reason}, {"files", std::move(files)}}}});
        return 1;
    });
    // clang-format on
}

int Editor::runFiles(double request) {
    // clang-format off
    return Call::answer(lastError, [this, request] {
        requireEditable();
        dropChanges();
        addRun(request);
        Player::restart();
        return 1;
    });
    // clang-format on
}

int Editor::loadZip(double request, const std::uint8_t* bytes, int size) {
    // clang-format off
    return Call::answer(lastError, [&] {
        requireEditable();
        std::shared_ptr<io::Package> package;
        try {
            package = io::Package::openZip(std::vector<std::uint8_t>(bytes, bytes + size), "app.zip", editorLocation());
        } catch (const std::exception& error) {
            throw Call::Error("package", core::ExceptionText::describe(error));
        }
        checkBudget(measure(*package));

        dropChanges();
        ++revision;
        addRun(request);
        Player::restart(std::move(package));
        return 1;
    });
    // clang-format on
}

// The app that plays ends before the run starts, so an error of its end is no answer to the run.
void Editor::addRun(double request) {
    startHeld = false;
    pendingRuns.push_back({.request = request, .revision = revision});
}

int Editor::stopApp() {
    // clang-format off
    return Call::answer(lastError, [this] {
        dropChanges();
        Player::stop();
        cancelRuns(kStopped);
        cancelApplies(kStopped);
        return revision;
    });
    // clang-format on
}

// An app that waits for its GPU device when the page stops it never starts, so the runs that wait for its start end with the stop.
void Editor::cancelRuns(std::string_view reason) {
    fail(std::exchange(pendingRuns, {}), reason);
}

// A paused app applies its changes once it resumes, which an app that ends never does.
void Editor::cancelApplies(std::string_view reason) {
    fail(std::exchange(pendingApplies, {}), reason);
}

void Editor::fail(const std::vector<PendingRequest>& requests, std::string_view reason) {
    for (const PendingRequest& pending : requests) {
        completeRequest(pending.request, false, {{"code", "notRunning"}, {"message", reason}});
    }
}

// The next app reads every file as the package holds it now, so the changes that wait for the app before it have nothing left to do.
void Editor::dropChanges() {
    touched.clear();
    if (DevelopmentSession* session = Player::getDevelopmentSession()) {
        static_cast<void>(session->takeChanges());
    }
}

bool Editor::loadsPlugins() noexcept {
    return LibraryLoader::isSupported();
}

int Editor::usePlugins(const char* list) {
    // clang-format off
    return Call::answer(lastError, [list] {
        requireEditable();
        Process::getCurrent().stagePluginLibraries(list);
        return 1;
    });
    // clang-format on
}

void Editor::inspect(double request, const char* path) {
    // clang-format off
    Process::getCurrent().getConsoleRelay().requestInspection(debug::Inspector::splitPath(path), [request](bool ok, const core::Json& result) {
        completeRequest(request, ok, result);
    });
    // clang-format on
}

// The editor of a development server is the one client of its debugger, so a page that such a server feeds sends no requests of its own.
int Editor::debug(const char* message) {
    // clang-format off
    return Call::answer(lastError, [message] {
        DevelopmentSession* session = Player::getDevelopmentSession();
        if (session == nullptr) {
            throw Call::Error("unsupported", "The page runs outside development, so its app has no debugger. Set \"Module.haylen.development\" to \"true\" before the runtime starts.");
        }

        if (session->hasServer()) {
            throw Call::Error("unsupported", "The debugger of this app takes its requests from the editor that attaches to \"haylen app run\", so the page cannot send any.");
        }

        DevelopmentSession::Extension* debugger = session->getDebugger();
        if (debugger == nullptr) {
            throw Call::Error("unsupported", "The app runs no scripts, so it has no debugger.");
        }

        session->setDebugClient(&Editor::answerDebug);
        debugger->receive(core::Json::parse(message));
        return 1;
    });
    // clang-format on
}

// Lua strings may hold any bytes, which the page receives replaced where they are no UTF-8.
void Editor::answerDebug(const core::Json& message) {
    haylen_js_answer_debug(message.dump(-1, ' ', false, core::Json::error_handler_t::replace).c_str());
}

void Editor::reportReloaded(const core::Json& report) {
    frameReports.push_back(report);
    haylen_js_reloaded(report.dump(-1, ' ', false, core::Json::error_handler_t::replace).c_str());
}

void Editor::runConsoleLine(double id, const char* line) {
    Process::getCurrent().getConsoleRelay().submit(line, [id](const debug::Console::Result& result) { completeRequest(id, true, {{"ok", result.ok}, {"output", result.output}}); });
}

core::Json Editor::getFrameStatistics(core::Engine& engine) {
    const debug::Profiler& profiler = engine.getProfiler();
    debug::Counters counters;
    engine.getFrameComposer().reportStats(counters);
    core::Json rendering = core::Json::object();
    for (const debug::Counters::Counter& counter : counters.getCounters()) {
        rendering[std::string(counter.name)] = counter.value;
    }

    const double average = profiler.getAverageFrameTime() * 1000.0;
    core::Json scopes = core::Json::array();
    for (const debug::ProfileSample& sample : profiler.getLastFrame()) {
        scopes.push_back({{"name", sample.name}, {"milliseconds", sample.seconds * 1000.0}, {"calls", sample.calls}, {"depth", sample.depth}});
    }

    return {
        {"fps", profiler.getFramesPerSecond()}, {"frameMilliseconds", profiler.getLastFrameTime() * 1000.0}, {"averageMilliseconds", average}, {"rendering", std::move(rendering)}, {"assets", engine.getAssets().getCachedCount()}, {"voices", engine.getClient<haylen::audio::MixerClient>().getVoiceCount()}, {"scopes", std::move(scopes)},
    };
}

} // namespace haylen::platform::web
