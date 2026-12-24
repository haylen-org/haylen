#include "platform/DevelopmentConnection.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "haylen/core/Failure.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Version.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/ConsoleRelay.hpp"

namespace haylen::platform {

// The job system keeps one worker in each pool, which starts only for work that needs it, such as the lookup of the host of the server that a connect runs on the I/O pool.
DevelopmentConnection::DevelopmentConnection(std::string url, DevelopmentSession& owner, ConsoleRelay& console, WebSocketsClient platformWebSockets) : session(owner), consoleRelay(console), address(std::move(url)), webSockets(platformWebSockets), jobs(std::make_unique<core::JobSystem>(&DevelopmentConnection::reportFailure, core::JobSystem::Workers::One)) {}

void DevelopmentConnection::reportFailure(const std::string& message) {
    core::Log::error("The connection to the development server failed: {}", message);
}

// The lines that the server sent and no frame ran yet would answer into the socket that goes away here.
DevelopmentConnection::~DevelopmentConnection() {
    consoleRelay.withdraw(this);
}

void DevelopmentConnection::pump() {
    if (!socket) {
        open();
        return;
    }

    if (!held.empty() && !session.isHalted()) {
        for (const auto& [data, binary] : std::exchange(held, {})) {
            receive(data, binary);
        }
    }

    std::ignore = jobs->poll(kPollBudget);
    socket->pump();
}

bool DevelopmentConnection::isOpen() const noexcept {
    return socket && socket->getState() == net::WebSocket::State::Open;
}

void DevelopmentConnection::open() {
    socket = std::make_unique<net::WebSocket>(*jobs, address, net::WebSocket::Options{.reconnect = {.enabled = true, .maxDelay = kMaxReconnectDelay}, .platformWebSockets = webSockets});
    socket->opened.connect([this] { sendHello(); });
    socket->received.connect([this](std::string_view data, bool binary) { receive(data, binary); });
    socket->failed.connect([this](const net::Failure& failure) { tellOutage(failure); });
    // clang-format off
    socket->disconnected.connect([this](int, std::string_view) {
        if (DevelopmentSession::Extension* debugger = session.getDebugger()) {
            debugger->disconnect();
        }

        failSaves();
    });
    // clang-format on
}

// Every attempt to reconnect fails until the server answers again, so an outage writes its warning once and never fills the log of an app whose run ended.
void DevelopmentConnection::tellOutage(const net::Failure& failure) {
    if (!std::exchange(outageTold, true)) {
        core::Log::warning("The development server is out of reach, so saved files do not reach the app, which keeps trying to connect. Start the app again when the command \"haylen app run\" or \"haylen app serve\" that serves it ended. {}", failure.message);
    }
}

// The session and revision of the last batch tell the server which files the app already has, so after a restart of the server or the app it sends only what changed since, and the rules tell it which files of the source folders count.
void DevelopmentConnection::sendHello() {
    batch = nullptr;
    contents.clear();
    outageTold = false;
    core::Log::info("Connected to the development server at \"{}\".", socket->getUrl());
    socket->send(core::Json{{"type", "hello"}, {"session", serverSession}, {"revision", revision}, {"engine", core::Version::kString}, {"rules", listReloadRules()}}.dump());
}

void DevelopmentConnection::setReloadRules(std::vector<io::PackageWatcher::Rule> rules) {
    reloadRules = std::move(rules);
    if (isOpen()) {
        socket->send(core::Json{{"type", "reloadRules"}, {"rules", listReloadRules()}}.dump());
    }
}

core::Json DevelopmentConnection::listReloadRules() const {
    core::Json rules = core::Json::array();
    for (const io::PackageWatcher::Rule& rule : reloadRules) {
        rules.push_back({{"folder", rule.folder}, {"extension", rule.extension}});
    }

    return rules;
}

void DevelopmentConnection::report(const core::Json& value) {
    if (!isOpen()) {
        return;
    }

    core::Json message = value;
    message["type"] = "report";
    message["session"] = serverSession;
    socket->send(message.dump(-1, ' ', false, core::Json::error_handler_t::replace));
}

// Lua strings may hold any bytes, which the text of the message replaces where they are no UTF-8.
void DevelopmentConnection::sendDebug(const core::Json& value) {
    if (isOpen()) {
        socket->send(core::Json{{"type", "debug"}, {"message", value}}.dump(-1, ' ', false, core::Json::error_handler_t::replace));
    }
}

void DevelopmentConnection::saveSource(std::string path, std::string text, DevelopmentSession::SaveHandler done) {
    saves.emplace(++lastSave, std::move(done));
    if (!isOpen()) {
        failSaves();
        return;
    }

    socket->send(core::Json{{"type", "saveSource"}, {"id", lastSave}, {"path", std::move(path)}, {"text", std::move(text)}}.dump());
}

// A handler may save again, which starts a save of its own.
void DevelopmentConnection::failSaves() {
    for (const auto& [id, done] : std::exchange(saves, {})) {
        done(core::Failure{.message = "The development server is out of reach, so the source was not saved. Check that \"haylen app run\" still runs."});
    }
}

// The answer names the save, and holds why the server did not write the source, or the first shader that does not compile once it did.
DevelopmentConnection::SaveAnswer DevelopmentConnection::readSaveAnswer(const core::JsonReader& reader) {
    SaveAnswer answer{.id = reader.at("id").readInteger()};
    if (const std::optional<core::JsonReader> refused = reader.find("refused")) {
        answer.saved = core::Failure{.message = refused->readText()};
    } else if (const std::optional<core::JsonReader> broken = reader.find("failure")) {
        const core::AppError error = readShaderError(*broken);
        answer.saved = core::Failure{.code = "shaderFailed", .message = error.getMessage(), .data = {{"path", error.getFile()}, {"line", error.getLine()}}};
    }

    return answer;
}

void DevelopmentConnection::receive(std::string_view data, bool binary) {
    const bool halted = session.isHalted();
    if (binary && halted) {
        held.emplace_back(data, true);
        return;
    }

    if (binary) {
        if (batch.is_object()) {
            contents.emplace_back(reinterpret_cast<const std::uint8_t*>(data.data()), reinterpret_cast<const std::uint8_t*>(data.data()) + data.size());
            if (contents.size() == batch.at("files").size()) {
                apply();
            }
        }

        return;
    }

    const core::Json message = core::Json::parse(data, nullptr, false);
    if (!message.is_object()) {
        core::Log::warning("The development server sent a message that is not a JSON object.");
        return;
    }

    const core::JsonReader reader = core::JsonReader::fromSubject(message, "message of the development server");
    const std::optional<std::string> named = readMessage([&] { return reader.readText("type", ""); });
    if (!named) {
        return;
    }

    const std::string& type = *named;
    if (type == "debug" && message.contains("message")) {
        if (DevelopmentSession::Extension* debugger = session.getDebugger()) {
            debugger->receive(message.at("message"));
        }

        return;
    }

    if (halted) {
        held.emplace_back(data, false);
        return;
    }

    if (type == "shaderError") {
        if (std::optional<core::AppError> error = readMessage([&] { return readShaderError(reader); })) {
            session.addBuildResult(std::move(error));
        }

        return;
    }

    if (type == "shadersCompiled") {
        session.addBuildResult(std::nullopt);
        return;
    }

    if (type == "sourceSaved") {
        const std::optional<SaveAnswer> answer = readMessage([&] { return readSaveAnswer(reader); });
        if (auto save = answer ? saves.extract(answer->id) : decltype(saves)::node_type{}) {
            save.mapped()(answer->saved);
        }

        return;
    }

    if (type == "console") {
        if (std::optional<std::string> line = readMessage([&] { return reader.readText("line", ""); })) {
            submitLine(std::move(*line), message.contains("id") ? message.at("id") : core::Json());
        }

        return;
    }

    if (type == "consoleCommands") {
        listCommands();
        return;
    }

    if (type == "restart") {
        session.requestRestart();
        return;
    }

    if (type != "files" || !isBatch(message)) {
        core::Log::warning("The development server sent a message that this engine does not know.");
        return;
    }

    batch = message;
    contents.clear();

    if (batch.at("files").empty()) {
        apply();
    }
}

// A value of another kind than the message takes leaves out that message alone, so a mistake of the server never stops the app.
template <typename Read> std::optional<std::invoke_result_t<Read&>> DevelopmentConnection::readMessage(Read&& read) {
    try {
        return read();
    } catch (const std::invalid_argument& error) {
        core::Log::warning("The development server sent a message that this engine does not know. {}", error.what());
        return std::nullopt;
    }
}

// The developer types a line of the console on the machine that runs the development server, and the result goes back with the identifier of the line. The output of a command of the app may hold bytes that are not UTF-8, which the server receives replaced.
void DevelopmentConnection::submitLine(std::string line, core::Json id) {
    // clang-format off
    consoleRelay.submit(std::move(line), [this, id = std::move(id)](const debug::Console::Result& result) {
        if (isOpen()) {
            socket->send(core::Json{{"type", "consoleResult"}, {"id", id}, {"ok", result.ok}, {"output", result.output}}.dump(-1, ' ', false, core::Json::error_handler_t::replace));
        }
    }, this);
    // clang-format on
}

// The terminal completes the lines the developer types from the commands of the app, which it asks for as its console opens and after every line.
void DevelopmentConnection::listCommands() {
    // clang-format off
    consoleRelay.requestCommands([this](const core::Json& commands) {
        if (isOpen()) {
            socket->send(core::Json{{"type", "consoleCommands"}, {"commands", commands}}.dump(-1, ' ', false, core::Json::error_handler_t::replace));
        }
    }, this);
    // clang-format on
}

// A failure names the package path of the source and the problem that the compiler found, with the line of the problem when the compiler gives one, or line 0 when the failure belongs to no line, such as a shader that declares no program.
core::AppError DevelopmentConnection::readShaderError(const core::JsonReader& reader) {
    const std::string path = reader.readText("path", "");
    const std::string message = reader.readText("message", "");
    const int line = static_cast<int>(std::clamp<std::int64_t>(reader.readInteger("line", 0), 0, std::numeric_limits<int>::max()));
    const std::string text = line > 0 ? std::format("{}:{}: {}", path, line, message) : std::format("{}: {}", path, message);
    core::AppError error(text, {.message = message, .file = path, .line = line});
    error.setCode(core::AppError::Code::Syntax);
    return error;
}

// A batch lists files with their paths, and may list removed paths, the session of the server and its revision.
bool DevelopmentConnection::isBatch(const core::Json& message) {
    const auto files = message.find("files");
    if (files == message.end() || !files->is_array() || !std::ranges::all_of(*files, [](const core::Json& file) { return file.is_object() && file.contains("path") && file.at("path").is_string(); })) {
        return false;
    }

    const auto removed = message.find("removed");
    if (removed != message.end() && (!removed->is_array() || !std::ranges::all_of(*removed, &core::Json::is_string))) {
        return false;
    }

    const auto server = message.find("session");
    const auto number = message.find("revision");
    return (server == message.end() || server->is_string()) && (number == message.end() || number->is_number_integer());
}

// Only files of the package reach the overlay, so a path that is absolute, leaves the package or names neither a file of every package nor one that a rule names is refused.
void DevelopmentConnection::apply() {
    io::OverlayPackage* overlay = session.getOverlay();
    std::vector<std::string> paths;
    // clang-format off
    const auto accept = [this, &paths](const std::string& path) -> std::string {
        try {
            std::string normalized = io::Path::normalize(path);
            if (io::PackageWatcher::watches(reloadRules, normalized)) {
                paths.push_back(normalized);
                return normalized;
            }
        } catch (const std::exception&) {
        }

        core::Log::warning("The development server sent the path \"{}\", which is not a file of the package, so it was refused.", path);
        return {};
    };
    // clang-format on

    const core::Json& files = batch.at("files");
    for (std::size_t index = 0; index < files.size(); ++index) {
        const std::string path = accept(files.at(index).at("path").get<std::string>());
        if (!path.empty() && overlay != nullptr) {
            overlay->setFile(path, std::move(contents[index]));
        }
    }

    for (const core::Json& removed : batch.value("removed", core::Json::array())) {
        const std::string path = accept(removed.get<std::string>());
        if (!path.empty() && overlay != nullptr) {
            overlay->removeFile(path);
        }
    }

    serverSession = batch.value("session", "");
    revision = batch.value("revision", std::int64_t{0});
    batch = nullptr;
    contents.clear();
    session.addChanges(paths, revision);
}

} // namespace haylen::platform
