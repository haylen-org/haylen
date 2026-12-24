#include "haylen/platform/HotReloadPlugin.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/platform/DebugChannelClient.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/ReloadHandlersClient.hpp"
#include "platform/DebugChannelService.hpp"
#include "platform/ReloadHandlersService.hpp"

namespace haylen::platform {

HotReloadPlugin::HotReloadPlugin(DevelopmentSession* developmentSession) : session(developmentSession), handlersService(std::make_unique<ReloadHandlersService>(*this)), debugChannel(std::make_unique<DebugChannelService>(developmentSession)) {}

HotReloadPlugin::~HotReloadPlugin() = default;

void HotReloadPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.development");
    definition.setName("Hot reload");
    definition.provide(*this);
    definition.provide(ReloadHandlersClient::kName, handlersService->getObject());
    definition.provide(DebugChannelClient::kName, debugChannel->getObject());
    definition.hook<&HotReloadPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void HotReloadPlugin::start(core::Engine& engine) {
    handlersService->start(engine);
}

// The session outlives the app, so the files that the handlers of this app took stop counting with it.
void HotReloadPlugin::stop(core::Engine&) {
    if (session != nullptr && !handlers.empty()) {
        session->setReloadRules({});
    }

    for (const std::shared_ptr<HandlerEntry>& entry : handlers) {
        entry->plugin = nullptr;
    }

    handlers.clear();
    rulesChanged = false;
}

core::Json HotReloadPlugin::Report::toJson() const {
    core::Json changes = core::Json::array();
    for (const File& file : files) {
        changes.push_back({{"path", file.path}, {"change", core::EnumNames<Change>::name(file.change)}, {"reason", file.reason}});
    }

    const std::string_view state = core::EnumNames<Outcome>::name(outcome);
    if (restarted) {
        return {{"revision", revision}, {"outcome", state}, {"restarted", true}, {"reason", reason}, {"files", std::move(changes)}};
    }

    core::Json rejections = core::Json::array();
    for (const Rejection& rejection : rejected) {
        core::Json error = rejection.error.toJson();
        error["phase"] = core::EnumNames<core::Engine::Phase>::name(core::Engine::Phase::Reload);
        rejections.push_back({{"path", rejection.path}, {"error", std::move(error)}});
    }
    return {{"revision", revision}, {"outcome", state}, {"restarted", false}, {"files", std::move(changes)}, {"modules", modules}, {"restored", restored}, {"assets", assets}, {"rejected", std::move(rejections)}, {"resumed", resumed}, {"milliseconds", milliseconds}};
}

void HotReloadPlugin::setScripts(Scripts* value) {
    if (value != nullptr && scripts != nullptr) {
        throw std::logic_error("Hot reload already reloads the code of one language of the app. Add a reload handler for the files of the other language.");
    }

    scripts = value;
}

core::Connection HotReloadPlugin::addHandler(io::PackageWatcher::Rule rule, std::shared_ptr<Handler> handler, core::Lifetime owner) {
    if (rule.folder.empty() && rule.extension.empty()) {
        throw std::invalid_argument("A handler of hot reload needs a folder, an extension or both, such as \"source/scripts\" and \".cs\".");
    }

    if (!rule.folder.empty() && !io::PackageWatcher::isPackageFolder(rule.folder)) {
        throw std::invalid_argument(std::format("The folder \"{}\" of a handler of hot reload is not part of the package. Name \"source\" or \"content\" of the app or of a plugin, or a folder inside one of them, such as \"source/scripts\".", rule.folder));
    }

    if (!rule.extension.empty() && (!rule.extension.starts_with('.') || rule.extension.size() == 1)) {
        throw std::invalid_argument(std::format("The extension \"{}\" of a handler of hot reload needs its dot, such as \".cs\".", rule.extension));
    }

    if (owner.isEnded()) {
        throw std::invalid_argument("The owner of a handler of hot reload already ended, so hot reload cannot add it.");
    }

    auto entry = std::make_shared<HandlerEntry>();
    entry->plugin = this;
    entry->rule = std::move(rule);
    entry->handler = std::move(handler);
    entry->owner = std::move(owner);
    handlers.push_back(entry);
    rulesChanged = true;
    updateRules();
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

void HotReloadPlugin::HandlerEntry::disconnect() {
    if (plugin == nullptr) {
        return;
    }

    HotReloadPlugin* owningPlugin = plugin;
    std::erase_if(owningPlugin->handlers, [this](const std::shared_ptr<HandlerEntry>& entry) { return entry.get() == this; });
    plugin = nullptr;
    owningPlugin->rulesChanged = true;
    owningPlugin->updateRules();
}

void HotReloadPlugin::updateRules() {
    // clang-format off
    const std::size_t ended = std::erase_if(handlers, [](const std::shared_ptr<HandlerEntry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        entry->plugin = nullptr;
        return true;
    });
    // clang-format on
    if (ended == 0 && !rulesChanged) {
        return;
    }

    rulesChanged = false;
    if (session == nullptr) {
        return;
    }

    std::vector<io::PackageWatcher::Rule> rules;
    rules.reserve(handlers.size());
    for (const std::shared_ptr<HandlerEntry>& entry : handlers) {
        rules.push_back(entry->rule);
    }

    session->setReloadRules(rules);
}

// A blocked handler passes the files on to the handlers added before it and to the rules of hot reload.
std::shared_ptr<HotReloadPlugin::Handler> HotReloadPlugin::findHandler(std::string_view path) const {
    for (auto entry = handlers.rbegin(); entry != handlers.rend(); ++entry) {
        if (!(*entry)->blocked && !(*entry)->owner.isEnded() && io::PackageWatcher::matches((*entry)->rule, path)) {
            return (*entry)->handler;
        }
    }

    return nullptr;
}

// Frames never wait for a scan, and the next scan starts once the interval passed and the last one finished. The interval counts real time, because no time passes for a halted app, such as one that pauses while the editor has the focus.
void HotReloadPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    if (session == nullptr) {
        return;
    }

    updateRules();
    session->pump();

    if (session->takeRestartRequest()) {
        const Report report{.revision = session->getRevision(), .outcome = Outcome::Restart, .restarted = true, .reason = "The developer restarted the app from the development server."};
        core::Log::info("{}", report.reason);
        engine.requestRestart();
        finish(report);
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (now - lastScan >= kScanInterval) {
        if (const std::shared_ptr<DevelopmentSession::Scan> scan = session->beginScan()) {
            lastScan = now;
            engine.getJobs().schedule([scan] { scan->run(); }, {.pool = core::JobSystem::Pool::Io});
        }
    }

    for (std::optional<core::AppError>& failure : session->takeBuildResults()) {
        applyBuildResult(engine, std::move(failure));
    }

    // What a reload changed shows in the next frame, also in an app that redraws on change.
    const DevelopmentSession::Changes changes = session->takeChanges();
    if (!changes.paths.empty()) {
        apply(engine, changes);
        engine.requestRedraw();
    }
}

// A shader that does not compile stops the app on the error screen at its file and line, while the package keeps the shader package that compiled last, and the app resumes once the shaders compiled again, after the server pushed their packages, unless another error shows.
void HotReloadPlugin::applyBuildResult(core::Engine& engine, std::optional<core::AppError> failure) {
    if (failure) {
        engine.reportError(*failure);
        buildFailure = std::move(failure);
        engine.requestRedraw();
        return;
    }

    const core::AppError* shown = engine.getError();
    const bool showsFailure = buildFailure && shown != nullptr && std::string_view(shown->what()) == buildFailure->what();
    buildFailure.reset();
    if (showsFailure && engine.clearError()) {
        core::Log::info("The app resumed once its shaders compiled again.");
        engine.requestRedraw();
    }
}

// A file of code that the app did not load yet changes nothing, because its next load reads it, except while an error shows, since the file may hold the code whose first load failed: the batch then resumes the app, so the code that failed loads it again. Every file of the batch gets its entry in the report, and a batch restarts the app for `haylen.json` and plugin manifests, for any file that the runtime of the scripts restarts the app for, such as the one that starts the app and a removed module that code of the app still requires, for more loaded modules than reload in place, and for any change while an error that cannot resume shows.
HotReloadPlugin::Batch HotReloadPlugin::classify(core::Engine& engine, const std::vector<std::string>& changed, Report& report) const {
    Batch batch;
    for (const std::string& path : changed) {
        if (std::shared_ptr<Handler> handler = findHandler(path)) {
            batch.handled.push_back({.path = path, .handler = std::move(handler)});
            continue;
        }

        if (!session->isWatched(path)) {
            report.files.push_back({.path = path, .change = Change::Ignored, .reason = "Hot reload never reads hidden files, backup files and files under \"source/\" that hold no code of the app."});
            continue;
        }

        if (path == io::Path::kAssetIdsFile) {
            batch.ids = true;
            continue;
        }

        std::string asset = io::Path::findAsset(path);
        if (!asset.empty()) {
            batch.assets.push_back(std::move(asset));
            batch.files.push_back(path);
            continue;
        }

        const std::string restartReason = findRestartReason(engine, path);
        if (!restartReason.empty()) {
            report.files.push_back({.path = path, .change = Change::Restart, .reason = restartReason});
            if (batch.restart.empty()) {
                batch.restart = restartReason;
                batch.restartFile = path;
            }

            continue;
        }

        const bool loaded = scripts != nullptr && scripts->isLoaded(path);
        if (loaded && !engine.getPackage().exists(path)) {
            batch.removed.push_back(path);
        } else if (loaded) {
            batch.modules.push_back(path);
        } else if (engine.getError() != nullptr) {
            batch.retry = true;
            report.files.push_back({.path = path, .change = Change::NextLoad, .reason = "No code of the app loaded the file, and the app resumes, so the code that failed loads it again."});
        } else {
            core::Log::info("The file \"{}\" changed, and no code of the app loaded it yet, so the code that loads it next reads the change.", path);
            report.files.push_back({.path = path, .change = Change::NextLoad, .reason = "No code of the app loaded the file yet, so the code that loads it next reads the change."});
        }
    }

    if (!batch.restart.empty()) {
        return batch;
    }

    const bool relevant = batch.ids || !batch.assets.empty() || !batch.modules.empty() || !batch.removed.empty() || !batch.handled.empty() || batch.retry;
    if (relevant && engine.getError() != nullptr && !engine.isErrorResumable()) {
        batch.restart = "The app stopped in a step of its lifecycle, so the change restarts it.";
    } else if (batch.modules.size() > kRestartModules) {
        batch.restart = "The change touches " + std::to_string(batch.modules.size()) + " loaded modules, more than the " + std::to_string(kRestartModules) + " that reload in place, so the app restarts.";
    }

    return batch;
}

// The configuration of the app restarts it, and the scripts tell why a change of their code does, such as one of the file that starts the app.
std::string HotReloadPlugin::findRestartReason(core::Engine& engine, const std::string& path) const {
    if (path == io::Path::kAppConfigFile) {
        return "The file \"haylen.json\" configures the app before any of its code runs, so the app restarts.";
    }

    if (path.ends_with(std::string("/") + std::string(io::Path::kPluginManifestFile))) {
        return "The plugin manifest \"" + path + "\" configures the app before any of its code runs, so the app restarts.";
    }

    return scripts != nullptr ? scripts->findRestartReason(engine, path) : std::string();
}

void HotReloadPlugin::listRestart(Report& report, const std::string& path, const std::string& reason) {
    const bool listed = std::ranges::any_of(report.files, [&path](const File& entry) { return entry.path == path; });
    if (!listed) {
        report.files.push_back({.path = path, .change = Change::Restart, .reason = reason});
    }
}

void HotReloadPlugin::restart(core::Engine& engine, const Batch& batch, Report& report, const std::string& reason, const std::string& file) {
    const std::string applied = file.empty() ? reason : "The app restarts for \"" + file + "\", which applies this file too.";
    for (File& entry : report.files) {
        if (entry.change != Change::Ignored && entry.change != Change::Restart) {
            entry.change = Change::Restart;
            entry.reason = applied;
        }
    }

    for (const std::vector<std::string>* paths : {&batch.files, &batch.modules, &batch.removed}) {
        for (const std::string& path : *paths) {
            listRestart(report, path, applied);
        }
    }

    for (const Handled& handled : batch.handled) {
        listRestart(report, handled.path, applied);
    }

    core::Log::info("{}", reason);
    report.outcome = Outcome::Restart;
    report.restarted = true;
    report.reason = reason;
    engine.requestRestart();
    finish(report);
}

void HotReloadPlugin::apply(core::Engine& engine, const DevelopmentSession::Changes& changes) {
    const auto started = std::chrono::steady_clock::now();
    Report report{.revision = changes.revision};
    const Batch batch = classify(engine, changes.paths, report);
    if (!batch.restart.empty()) {
        restart(engine, batch, report, batch.restart, batch.restartFile);
        return;
    }

    if (batch.ids) {
        readIds(engine, report);
    }

    reloadAssets(engine, batch, report);

    std::string handledRestart;
    const bool handledInPlace = reloadHandled(engine, batch, report, handledRestart);
    if (!handledRestart.empty()) {
        const std::string reason = std::ranges::find(report.files, handledRestart, &File::path)->reason;
        restart(engine, batch, report, reason, handledRestart);
        return;
    }

    engine.getEvents().emit(core::Engine::PackageChanged{.paths = batch.files});

    removeModules(engine, batch, report);
    std::string restartFile;
    const bool applied = batch.modules.empty() || scripts->reload(engine, batch.modules, report, restartFile);

    if (report.restarted) {
        restart(engine, batch, report, report.reason, restartFile);
        return;
    }

    report.outcome = decide(report, applied);
    report.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    if (!report.modules.empty()) {
        std::string list;
        for (const std::string& path : report.modules) {
            list += (list.empty() ? "\"" : ", \"") + path + "\"";
        }

        core::Log::info("Reloaded {} in {:.0f} ms.", list, report.milliseconds);
    }

    for (const std::string& path : report.restored) {
        core::Log::info("The file \"{}\" holds the code that runs again.", path);
    }

    const bool changedCode = !report.modules.empty() || !report.restored.empty() || !report.assets.empty() || !batch.removed.empty() || handledInPlace || batch.retry;
    if (applied && changedCode && engine.clearError()) {
        report.resumed = true;
        core::Log::info("The app resumed after the reload.");
    }

    finish(report);
}

// An editor may still be writing a file when it is seen, so a failed reload waits for the next save instead of stopping the app, and the report rejects the file with its reason. Assets of a type that cannot change in place leave the cache and announce `assetChanged`, so the next load reads the file. The manager takes the files of a save together, so a model whose file, buffer and images changed at once reloads once, for the first of them.
void HotReloadPlugin::reloadAssets(core::Engine& engine, const Batch& batch, Report& report) const {
    const std::vector<assets::Manager::FileReload> files = engine.getAssets().reload(batch.assets);
    for (std::size_t index = 0; index < files.size(); ++index) {
        const std::string& asset = batch.assets[index];
        const std::string& path = batch.files[index];
        const assets::Manager::Reload& result = files[index].reload;
        if (files[index].error) {
            const std::string reason = files[index].error->what();
            core::Log::warning("The asset \"{}\" could not be reloaded yet: {}", asset, reason);
            core::AppError rejection("The asset \"" + asset + "\" could not be reloaded: " + reason);
            rejection.setCode(core::AppError::Code::Asset);
            report.files.push_back({.path = path, .change = Change::Rejected, .reason = rejection.getMessage()});
            report.rejected.push_back({.path = path, .error = std::move(rejection)});
            continue;
        }

        if (result.stale > 0) {
            report.files.push_back({.path = path, .change = Change::NextLoad, .reason = "Assets of a type that cannot change in place use the file, so they announced \"assetChanged\", and the next load reads the file."});
        } else if (result.inPlace > 0) {
            core::Log::info("Reloaded \"{}\".", asset);
            report.assets.push_back(asset);
            report.files.push_back({.path = path, .change = Change::InPlace, .reason = "The assets that use the file changed in place."});
        } else {
            report.files.push_back({.path = path, .change = Change::NextLoad, .reason = "No live asset uses the file, or another file of the same save already changed the ones that do, so the next load reads it, and what the app built from it, such as its texts and themes, builds again."});
        }
    }
}

// The ids take effect for the loads that follow, while the assets that loaded by an id keep the file they read.
void HotReloadPlugin::readIds(core::Engine& engine, Report& report) {
    const std::string path(io::Path::kAssetIdsFile);
    try {
        engine.getAssets().readIds();
        report.files.push_back({.path = path, .change = Change::NextLoad, .reason = "The ids of the assets changed, so the next load by an id reads the asset that has it now."});
    } catch (const std::exception& error) {
        core::AppError rejection(std::string("The ids of the assets could not be read: ") + core::ExceptionText::describe(error));
        rejection.setCode(core::AppError::Code::Asset);
        report.files.push_back({.path = path, .change = Change::Rejected, .reason = rejection.getMessage()});
        report.rejected.push_back({.path = path, .error = std::move(rejection)});
    }
}

// A handler that fails rejects its file until the next save, as an asset that fails to reload does, and the first file whose handler restarts the app restarts it for the whole batch.
bool HotReloadPlugin::reloadHandled(core::Engine& engine, const Batch& batch, Report& report, std::string& restartFile) {
    bool inPlace = false;
    for (const Handled& handled : batch.handled) {
        try {
            Handler::Result result = handled.handler->reload(engine, handled.path);
            if (result.change == Change::Rejected) {
                report.rejected.push_back({.path = handled.path, .error = core::AppError(result.reason)});
            }

            report.files.push_back({.path = handled.path, .change = result.change, .reason = std::move(result.reason)});
            if (result.change == Change::Restart) {
                restartFile = handled.path;
                return inPlace;
            }

            inPlace = inPlace || result.change == Change::InPlace;
        } catch (const std::exception& error) {
            core::Log::warning("The file \"{}\" could not be reloaded yet: {}", handled.path, core::ExceptionText::describe(error));
            core::AppError rejection(std::string("The file \"") + handled.path + "\" could not be reloaded: " + core::ExceptionText::describe(error));
            report.files.push_back({.path = handled.path, .change = Change::Rejected, .reason = rejection.getMessage()});
            report.rejected.push_back({.path = handled.path, .error = std::move(rejection)});
        }
    }

    return inPlace;
}

// A removed module that no code of the app requires leaves the app, so the next load of it fails as for a module that never existed.
void HotReloadPlugin::removeModules(core::Engine& engine, const Batch& batch, Report& report) {
    for (const std::string& path : batch.removed) {
        scripts->remove(engine, path);
        core::Log::info("The module file \"{}\" was removed, and no code of the app requires it, so it left the app.", path);
        report.files.push_back({.path = path, .change = Change::InPlace, .reason = "The module file was removed, and no code of the app requires it, so the module left the app."});
    }
}

// Files that the next load reads and files that hot reload never reads change nothing that runs, so a batch of them alone is unchanged. A batch whose changes all applied but whose `reloaded` hooks raised an error applied only in part.
HotReloadPlugin::Outcome HotReloadPlugin::decide(const Report& report, bool applied) {
    const bool inPlace = std::ranges::any_of(report.files, [](const File& file) { return file.change == Change::InPlace; });
    const bool rejected = std::ranges::any_of(report.files, [](const File& file) { return file.change == Change::Rejected; });
    if (inPlace && (rejected || !applied)) {
        return Outcome::Partial;
    }

    if (rejected) {
        return Outcome::Rejected;
    }

    return inPlace ? Outcome::Applied : Outcome::Unchanged;
}

void HotReloadPlugin::finish(const Report& report) {
    reloaded.emit(report);
    session->report(report.toJson());
}

} // namespace haylen::platform
