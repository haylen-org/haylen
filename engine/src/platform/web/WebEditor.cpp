#include "platform/web/WebEditor.hpp"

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
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/ConsoleRelay.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/web/WebBridge.hpp"
#include "platform/web/WebCall.hpp"

// clang-format off
EM_JS(void, haylen_js_started, (const char* json), {
    Module.haylenRuntime.page.reportStarted(JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_declare_orientation, (int value), {
    Module.haylenRuntime.page.declareOrientation(value);
});

EM_JS(double, haylen_js_project_budget, (int bytes), {
    const budget = Module.haylenRuntime.projectBudget;
    return bytes !== 0 ? budget.bytes : budget.files;
});

EM_JS(void, haylen_js_complete_request, (double request, int ok, const char* json), {
    Module.haylenRuntime.editor.completeRequest(request, ok !== 0, JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_stopped, (), {
    Module.haylenRuntime.page.reportStopped();
});

EM_JS(void, haylen_js_stats, (const char* json), {
    Module.haylenRuntime.page.reportStats(JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_reloaded, (const char* json), {
    Module.haylenRuntime.page.reportReloaded(JSON.parse(UTF8ToString(json)));
});

EM_JS(char*, haylen_js_editor_location, (), {
    const storageNamespace = Module.haylenRuntime.userData.storageNamespace;
    return stringToNewUTF8(self.location.origin + (storageNamespace === undefined ? "" : "/" + storageNamespace));
});
// clang-format on

namespace haylen::platform {

void WebEditor::hearPlayer(const core::EmbeddingClient::Report& report) {
    Process::getCurrent().getCapabilities().get<WebEditor>().hear(report);
}

void WebEditor::hearReload(const core::Json& report) {
    Process::getCurrent().getCapabilities().get<WebEditor>().reportReloaded(report);
}

// The page learns the orientation of `haylen.json` with the start of the app, so a handheld page held the other way asks the person to turn the device.
// A frame without an engine, such as the empty screen of a stopped player, still answers the changes that the editor applied.
void WebEditor::hear(const core::EmbeddingClient::Report& report) {
    core::Engine* engine = Player::getEngine();
    switch (report.kind) {
    case core::EmbeddingClient::ReportKind::Started:
        reportStarted(*engine);
        return;
    case core::EmbeddingClient::ReportKind::StartFailed:
        reportStartFailed(core::Json::parse(report.failure));
        return;
    case core::EmbeddingClient::ReportKind::Stopped:
        reportStopped();
        return;
    case core::EmbeddingClient::ReportKind::FrameFinished:
        if (engine != nullptr) {
            reportFrame(*engine);
        }

        finishFrame();
        return;
    }
}

void WebEditor::reportStarted(core::Engine& engine) {
    lastStats = emscripten_get_now();
    const core::AppConfig& config = engine.getConfig();
    const core::Json app{{"name", config.name}, {"identifier", config.identifier}, {"version", config.version}, {"build", config.build}};
    haylen_js_declare_orientation(static_cast<int>(config.orientation));
    haylen_js_started(app.dump().c_str());
    const core::Json error = engine.getErrorRecord();
    for (const PendingRequest& pending : std::exchange(pendingRuns, {})) {
        completeRequest(pending.request, true, {{"revision", pending.revision}, {"app", app}, {"error", error}});
    }
}

void WebEditor::reportStartFailed(const core::Json& error) {
    for (const PendingRequest& pending : std::exchange(pendingRuns, {})) {
        completeRequest(pending.request, true, {{"revision", pending.revision}, {"app", core::Json()}, {"error", error}});
    }
}

void WebEditor::reportStopped() noexcept {
    haylen_js_stopped();
}

void WebEditor::reportFrame(core::Engine& engine) {
    const double now = emscripten_get_now();
    if (now - lastStats < kStatsInterval) {
        return;
    }

    lastStats = now;
    haylen_js_stats(getFrameStatistics(engine).dump().c_str());
}

// A frame that took the changes of the requests answers them, with the report of hot reload when the changes did anything. Changes that touched no file the app loaded answer with no report.
void WebEditor::finishFrame() {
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
core::Json WebEditor::findReport(int applied) const {
    const auto found = std::ranges::find_if(frameReports.rbegin(), frameReports.rend(), [applied](const core::Json& report) { return report.value("revision", std::int64_t{0}) >= applied; });
    return found == frameReports.rend() ? core::Json() : *found;
}

// A result may hold text of the app that is not UTF-8, such as the output of a console line or a value of the inspector, whose wrong bytes the page receives replaced.
void WebEditor::completeRequest(double request, bool ok, const core::Json& result) {
    haylen_js_complete_request(request, ok ? 1 : 0, result.dump(-1, ' ', false, core::Json::error_handler_t::replace).c_str());
}

const char* WebEditor::getLastError() const noexcept {
    return lastError.c_str();
}

void WebEditor::requireEditable() {
    if (content::Bootstrap::find() != nullptr) {
        throw WebCall::Error("notEditable", "The release runtime of the app plays only its protected release, so the page cannot change its files.");
    }
}

void WebEditor::requirePlaying() {
    if (!Player::isPlaying()) {
        throw WebCall::Error("notRunning", "No app plays, so there is nothing to apply the changes to. Run the app first.");
    }
}

std::string WebEditor::readPath(const core::Json& operation, const char* key) {
    const auto found = operation.find(key);
    if (found == operation.end() || !found->is_string()) {
        throw WebCall::Error("invalidRequest", std::string("An edit needs the path \"") + key + "\" as a string.");
    }

    try {
        return io::Path::normalize(found->get<std::string>());
    } catch (const std::invalid_argument& error) {
        throw WebCall::Error("invalidPath", error.what());
    }
}

// An edit is `{op: "write", path, bytes}` with the index of its buffer, `{op: "remove", path}` or `{op: "rename", from, to}`.
std::vector<WebEditor::Edit> WebEditor::readEdits(const char* operations, std::span<const std::vector<std::byte>> contents) {
    const core::Json list = core::Json::parse(operations, nullptr, false);
    if (!list.is_array()) {
        throw WebCall::Error("invalidRequest", "The edits of a batch are a list of operations.");
    }

    std::vector<Edit> edits;
    edits.reserve(list.size());
    for (const core::Json& operation : list) {
        const auto op = operation.is_object() ? operation.find("op") : operation.end();
        const std::string name = op != operation.end() && op->is_string() ? op->get<std::string>() : std::string();
        const std::optional<Edit::Kind> kind = EditOperations::fromName(name);
        if (!kind) {
            throw WebCall::Error("invalidRequest", "An edit is a \"write\", a \"remove\" or a \"rename\", not \"" + name + "\".");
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
                throw WebCall::Error("invalidRequest", "The write of \"" + edit.path + "\" names no buffer of the batch.");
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
void WebEditor::checkEdits(const std::vector<Edit>& edits) {
    FileSizes files = measure(Player::getOverlay());
    for (const Edit& edit : edits) {
        if (edit.kind == Edit::Kind::Write) {
            files[edit.path] = edit.bytes.size();
            continue;
        }

        const auto found = files.find(edit.path);
        if (found == files.end()) {
            throw WebCall::Error("missingFile", "The package holds no file \"" + edit.path + "\" to " + (edit.kind == Edit::Kind::Remove ? "remove." : "rename."));
        }

        const std::uint64_t size = found->second;
        files.erase(found);
        if (edit.kind == Edit::Kind::Rename) {
            files[edit.target] = size;
        }
    }

    checkBudget(files);
}

WebEditor::FileSizes WebEditor::measure(const io::Package& package) {
    FileSizes files;
    for (const std::string& path : package.list("")) {
        files[path] = package.getFileSize(path);
    }

    return files;
}

void WebEditor::checkBudget(const FileSizes& files) {
    std::uint64_t bytes = 0;
    for (const auto& [path, size] : files) {
        bytes += size;
    }

    const auto allowedFiles = static_cast<std::uint64_t>(haylen_js_project_budget(0));
    const auto allowedBytes = static_cast<std::uint64_t>(haylen_js_project_budget(1));
    if (files.size() > allowedFiles || bytes > allowedBytes) {
        throw WebCall::Error("projectBudget", "The project may hold " + std::to_string(allowedFiles) + " files and " + std::to_string(allowedBytes) + " bytes, and the package would hold " + std::to_string(files.size()) + " files and " + std::to_string(bytes) + " bytes.");
    }
}

int WebEditor::edit(const char* operations, const std::uint32_t* buffers, int count) {
    // clang-format off
    return WebCall::answer(lastError, [&] {
        requireEditable();
        const std::vector<std::vector<std::byte>> contents = WebBridge::readBuffers(buffers, count);
        std::vector<Edit> edits = readEdits(operations, contents);
        checkEdits(edits);

        io::OverlayPackage& overlay = Player::getOverlay();
        for (Edit& change : edits) {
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
std::shared_ptr<io::Package> WebEditor::createEditorPackage() {
    return std::make_shared<io::MemoryPackage>("editor", std::map<std::string, std::vector<std::uint8_t>>{}, editorLocation());
}

std::string WebEditor::editorLocation() {
    char* location = haylen_js_editor_location();
    std::string text(location);
    std::free(location);
    return text;
}

// The app stops, and the empty package waits for the files of the page until `run` starts it.
int WebEditor::clearFiles() {
    // clang-format off
    return WebCall::answer(lastError, [this] {
        requireEditable();
        touched.clear();
        Player::stage(std::make_shared<io::OverlayPackage>(createEditorPackage()));
        return ++revision;
    });
    // clang-format on
}

// Without development there is no module graph to reload modules in place, so the app restarts with the edited files, and the request answers at once.
int WebEditor::applyChanges(double request) {
    // clang-format off
    return WebCall::answer(lastError, [this, request] {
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

int WebEditor::runFiles(double request) {
    // clang-format off
    return WebCall::answer(lastError, [this, request] {
        requireEditable();
        touched.clear();
        pendingRuns.push_back({.request = request, .revision = revision});
        Player::restart();
        return 1;
    });
    // clang-format on
}

int WebEditor::loadZip(double request, const std::uint8_t* bytes, int size) {
    // clang-format off
    return WebCall::answer(lastError, [&] {
        requireEditable();
        std::shared_ptr<io::Package> package;
        try {
            package = io::Package::openZip(std::vector<std::uint8_t>(bytes, bytes + size), "app.zip", editorLocation());
        } catch (const std::exception& error) {
            throw WebCall::Error("package", error.what());
        }
        checkBudget(measure(*package));

        touched.clear();
        pendingRuns.push_back({.request = request, .revision = ++revision});
        Player::restart(std::move(package));
        return 1;
    });
    // clang-format on
}

int WebEditor::stopApp() {
    // clang-format off
    return WebCall::answer(lastError, [this] {
        Player::stop();
        return revision;
    });
    // clang-format on
}

void WebEditor::inspect(double request, const char* path) {
    // clang-format off
    Process::getCurrent().getConsoleRelay().requestInspection(debug::Inspector::splitPath(path), [request](bool ok, const core::Json& result) {
        completeRequest(request, ok, result);
    });
    // clang-format on
}

void WebEditor::reportReloaded(const core::Json& report) {
    frameReports.push_back(report);
    haylen_js_reloaded(report.dump().c_str());
}

void WebEditor::runConsoleLine(double id, const char* line) {
    Process::getCurrent().getConsoleRelay().submit(line, [id](const debug::Console::Result& result) { completeRequest(id, true, {{"ok", result.ok}, {"output", result.output}}); });
}

core::Json WebEditor::getFrameStatistics(core::Engine& engine) {
    const debug::Profiler& profiler = engine.getProfiler();
    debug::Counters counters;
    engine.getFrameComposer().reportStats(counters);
    core::Json rendering = core::Json::object();
    for (const debug::Counters::Counter& counter : counters.getCounters()) {
        rendering[std::string(counter.name)] = counter.value;
    }

    const double average = profiler.getAverageFrameMilliseconds();
    core::Json scopes = core::Json::array();
    for (const debug::ProfileSample& sample : profiler.getLastFrame()) {
        scopes.push_back({{"name", sample.name}, {"milliseconds", sample.milliseconds}, {"calls", sample.calls}, {"depth", sample.depth}});
    }

    return {
        {"fps", profiler.getFramesPerSecond()}, {"frameMilliseconds", profiler.getLastFrameMilliseconds()}, {"averageMilliseconds", average}, {"rendering", std::move(rendering)}, {"assets", engine.getAssets().getCachedCount()}, {"voices", engine.getService<haylen::audio::Audio>().getMixer().getVoiceCount()}, {"scopes", std::move(scopes)},
    };
}

} // namespace haylen::platform
