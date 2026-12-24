#include "core/kernel/ContractApplication.hpp"

#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::core {

ContractApplication::~ContractApplication() {
    detach();
}

// The debugger and the reloads join before the entry runs, so a breakpoint of the client stops the entry, and a save fixes an entry that failed.
void ContractApplication::start(Engine& engine) {
    session = engine.getDevelopmentSession();
    if (session != nullptr) {
        debugger.attach(session);
        session->setAdapter(&debugger);
        const io::PackageWatcher::Rule folder{.folder = std::string(io::Path::directory(entry)), .extension = {}};
        if (auto* hotReload = engine.findService<platform::HotReloadPlugin>()) {
            reloads = hotReload->addHandler(folder, std::make_shared<Sources>(runtime));
        }
    }

    // The tooling writes the code of the compiler in place of the sources, while a folder that the player plays directly holds the sources alone.
    const io::Package& package = engine.getPackage();
    const std::string compiled = getCompiledEntry();
    if (!code.empty() && package.exists(compiled)) {
        const std::vector<std::uint8_t> bytes = package.read(compiled);
        runtime.start(std::as_bytes(std::span(bytes)), ApplicationClient::Form::Compiled, &engine.getInterface());
        return;
    }

    if (!package.exists(entry)) {
        const std::string named = code.empty() ? "\"" + entry + "\"" : "\"" + entry + "\" or \"" + compiled + "\"";
        throw std::runtime_error("The app has no " + named + ", the entry of the apps of its kind. Add the file to the app.");
    }

    const std::vector<std::uint8_t> source = package.read(entry);
    runtime.start(std::as_bytes(std::span(source)), ApplicationClient::Form::Source, &engine.getInterface());
}

std::string ContractApplication::getCompiledEntry() const {
    const std::string_view suffix = io::Path::extension(entry);
    return entry.substr(0, entry.size() - suffix.size()) + code;
}

void ContractApplication::stop(Engine&) {
    detach();
    runtime.stop();
}

void ContractApplication::detach() noexcept {
    reloads.disconnect();
    if (session != nullptr) {
        session->setAdapter(nullptr);
        debugger.attach(nullptr);
        session = nullptr;
    }
}

bool ContractApplication::Debugger::isHalted() const noexcept {
    return runtime.isHalted();
}

// A request that the runtime refuses, such as every request to a runtime without a debugger, is answered with its sentence, since the editor waits for the answer.
void ContractApplication::Debugger::receive(Json message) {
    try {
        runtime.receiveDebugMessage(message.dump());
    } catch (const ContractError& refusal) {
        if (session == nullptr || message.value("type", "") != "request") {
            throw;
        }

        session->sendDebug({{"seq", ++sequence}, {"type", "response"}, {"request_seq", message.value("seq", 0)}, {"success", false}, {"command", message.value("command", "")}, {"message", refusal.what()}});
    }
}

void ContractApplication::Debugger::disconnect() {
    runtime.disconnectDebugger();
}

// A removed source restarts the app, since the runtime cannot tell what the code of the app still needs from it.
ContractApplication::Sources::Result ContractApplication::Sources::reload(Engine& engine, const std::string& path) {
    const io::Package& package = engine.getPackage();
    if (!package.exists(path)) {
        return {.change = platform::HotReloadPlugin::Change::Restart, .reason = "The source was removed, so the app starts again."};
    }

    const std::vector<std::uint8_t> source = package.read(path);
    switch (runtime.reload(path, std::as_bytes(std::span(source)))) {
    case ApplicationClient::Change::InPlace:
        return {.change = platform::HotReloadPlugin::Change::InPlace, .reason = "The runtime of the language of the app took the source in place."};
    case ApplicationClient::Change::NextLoad:
        return {.change = platform::HotReloadPlugin::Change::NextLoad, .reason = "The app reads the source the next time it loads it."};
    case ApplicationClient::Change::Restart:
        return {.change = platform::HotReloadPlugin::Change::Restart, .reason = "The runtime of the language of the app starts the app again for the source."};
    }

    throw std::runtime_error(std::format("The runtime of the language of the app answered a change that hot reload does not know for \"{}\". Answer \"inPlace\", \"nextLoad\" or \"restart\".", path));
}

} // namespace haylen::core
