#include "haylen/platform/DevelopmentSession.hpp"

#include <algorithm>
#include <exception>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Application.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/DevelopmentConnection.hpp"
#include "platform/RuntimeServices.hpp"

namespace haylen::platform {

DevelopmentSession::DevelopmentSession(core::Kernel& kernel, ConsoleRelay& console, bool framesHalt, std::optional<std::filesystem::path> folder, std::string server) : window(RuntimeServices::require<WindowClient>(kernel)), haltable(framesHalt) {
    if (folder) {
        watcher = std::make_unique<io::PackageWatcher>(*folder);
        core::Log::info("Watching \"{}\" for changes.", folder->generic_string());
    }

    if (!server.empty()) {
        connection = std::make_unique<DevelopmentConnection>(std::move(server), *this, console, RuntimeServices::find<WebSocketsClient>(kernel));
        addReporter([target = connection.get()](const core::Json& value) { target->report(value); });
    }
}

void DevelopmentSession::checkServer(std::string_view server) {
    if (!server.starts_with("ws://") && !server.starts_with("wss://")) {
        throw std::invalid_argument("The development server \"" + std::string(server) + "\" is not an address that starts with \"ws://\" or \"wss://\".");
    }
}

DevelopmentSession::~DevelopmentSession() = default;

bool DevelopmentSession::isConnected() const noexcept {
    return connection != nullptr && connection->isOpen();
}

void DevelopmentSession::setOverlay(std::shared_ptr<io::OverlayPackage> value) {
    overlay = std::move(value);
}

void DevelopmentSession::prepare(core::Application& application) {
    if (extension == nullptr) {
        application.prepareDevelopment(*this);
    }
}

void DevelopmentSession::setExtension(std::unique_ptr<Extension> value) {
    if (extension != nullptr) {
        throw std::logic_error("The development session already holds the development tools of a language. The debugger of another language takes the messages of the editor only while its app plays.");
    }

    extension = std::move(value);
    updateRules();
}

void DevelopmentSession::sendDebug(const core::Json& message) const {
    if (connection) {
        connection->sendDebug(message);
    } else if (debugClient) {
        debugClient(message);
    }
}

void DevelopmentSession::setReloadRules(std::vector<io::PackageWatcher::Rule> rules) {
    handlerRules = std::move(rules);
    updateRules();
}

bool DevelopmentSession::isWatched(std::string_view path) const {
    if (io::PackageWatcher::isWatched(path)) {
        return true;
    }

    const std::optional<io::PackageWatcher::Rule> sources = getSources();
    return sources && io::PackageWatcher::watches(std::span(&*sources, 1), path);
}

std::optional<io::PackageWatcher::Rule> DevelopmentSession::getSources() const {
    return extension != nullptr ? extension->getSources() : std::nullopt;
}

void DevelopmentSession::updateRules() {
    std::vector<io::PackageWatcher::Rule> rules = handlerRules;
    if (const std::optional<io::PackageWatcher::Rule> sources = getSources()) {
        rules.push_back(*sources);
    }

    if (watcher) {
        watcher->setRules(rules);
    }

    if (connection) {
        connection->setReloadRules(std::move(rules));
    }
}

bool DevelopmentSession::pumpHaltedEvents() {
    return window.pumpHaltedEvents();
}

void DevelopmentSession::saveSource(std::string path, std::string text, SaveHandler done, core::Lifetime owner) {
    if (!connection) {
        throw std::logic_error(R"(A source of the app saves only through the development server. Run the app with "haylen app run".)");
    }

    connection->saveSource(std::move(path), std::move(text), owner.guard(std::move(done)));
}

void DevelopmentSession::pump() {
    if (connection) {
        connection->pump();
    }
}

// A path queued twice before the frame takes the batch counts once, and the batch brings the package to the newest revision queued.
void DevelopmentSession::addChanges(std::span<const std::string> paths, std::int64_t value) {
    const std::scoped_lock lock(mutex);
    for (const std::string& path : paths) {
        if (std::ranges::find(pending, path) == pending.end()) {
            pending.push_back(path);
        }
    }

    pendingRevision = std::max(pendingRevision, value);
}

DevelopmentSession::Changes DevelopmentSession::takeChanges() {
    const std::scoped_lock lock(mutex);
    if (pending.empty()) {
        return {.paths = {}, .revision = revision};
    }

    revision = std::max(revision, pendingRevision);
    return {.paths = std::exchange(pending, {}), .revision = revision};
}

std::int64_t DevelopmentSession::getRevision() const {
    const std::scoped_lock lock(mutex);
    return revision;
}

bool DevelopmentSession::hasChanges() const {
    const std::scoped_lock lock(mutex);
    return !pending.empty();
}

std::shared_ptr<DevelopmentSession::Scan> DevelopmentSession::beginScan() {
    if (watcher == nullptr || scanning.exchange(true, std::memory_order_acq_rel)) {
        return nullptr;
    }

    return std::make_shared<Scan>(*this);
}

DevelopmentSession::Scan::~Scan() {
    session.scanning.store(false, std::memory_order_release);
}

// A folder that cannot be read right now, such as one that a checkout replaces, waits for the next scan.
void DevelopmentSession::Scan::run() {
    try {
        const std::vector<std::string> changed = session.watcher->scan();
        if (!changed.empty()) {
            session.addChanges(changed, ++session.scans);
        }
    } catch (const std::exception& error) {
        core::Log::warning("The package folder could not be scanned for changes: {}", core::ExceptionText::describe(error));
    }
}

void DevelopmentSession::addReporter(Reporter reporter) {
    const std::scoped_lock lock(mutex);
    reporters.push_back(std::move(reporter));
}

void DevelopmentSession::report(const core::Json& value) const {
    std::vector<Reporter> listeners;
    {
        const std::scoped_lock lock(mutex);
        listeners = reporters;
    }

    for (const Reporter& listener : listeners) {
        listener(value);
    }
}

} // namespace haylen::platform
