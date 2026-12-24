#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/WebSocketsClient.hpp"

namespace haylen::platform {

class ConsoleRelay;

// The connection of an app in development to the development server of `haylen app run` or `haylen app serve`, which pushes the files saved on the machine of the developer, such as to a browser tab. Every batch arrives as a JSON text message with the paths, followed by one binary message with the bytes of each file. The connection writes them into the overlay of the package that plays, queues their paths in the session and answers with the report of what the batch did. It also runs the lines of the developer console that the server sends and answers with their results, and carries the messages of the Lua debugger and its client, which keep arriving while the debugger halts the app, when everything else waits for the halt to end. Losing the server lets the debugger forget its client. It reconnects on its own, so it outlives restarts of the app and of the server, and it only ever accepts files of the package. It connects at its first pump, once the plugins of the process started.
// The socket runs on an event loop of its own, which only the pumps of the connection poll: the frames of every app and the gaps between them, and the debugger while it halts the app. The debugger halts inside code that the event loop of the engine runs, such as a timer or a promise continuation, and an event loop is never polled from inside one of its own callbacks, so only a loop of its own keeps the connection going while nothing of the app runs. A platform that provides `haylen.platform.WebSockets`, such as the browser, carries the socket instead.
class DevelopmentConnection final {
  public:
    DevelopmentConnection(std::string url, DevelopmentSession& owner, ConsoleRelay& console, WebSocketsClient platformWebSockets);
    ~DevelopmentConnection();

    // Polls the event loop of the connection and delivers what arrived since the last call. It runs on the frame thread.
    void pump();

    // Whether the socket is open, which greets the server before anything else goes out.
    [[nodiscard]] bool isOpen() const noexcept;

    // Sends the report of a batch to the server.
    void report(const core::Json& value);

    // Sends a message of the debugger to its client.
    void sendDebug(const core::Json& value);

    // Asks the server to write a source of the app and to build it, and hands the handler how that ended, or the failure of a server that is out of reach or goes away before it answers.
    void saveSource(std::string path, std::string text, DevelopmentSession::SaveHandler done);

    // Tells the server the rules of the files it pushes besides those of every package, now and with the hello of every connection.
    void setReloadRules(std::vector<io::PackageWatcher::Rule> rules);

  private:
    static constexpr float kMaxReconnectDelay = 5.0F;

    // A poll serves the socket of one connection, which never needs more of a frame.
    static constexpr std::chrono::milliseconds kPollBudget{2};

    void open();

    static void reportFailure(const std::string& message);

    [[nodiscard]] static bool isBatch(const core::Json& message);

    // Runs what reads the values of a message and returns them, or warns with the reason and returns nothing for a message with a wrong one.
    template <typename Read> [[nodiscard]] static std::optional<std::invoke_result_t<Read&>> readMessage(Read&& read);

    // The failure of a shader that the server could not compile, as a syntax error of the source file of the package at the line of its first error.
    [[nodiscard]] static core::AppError readShaderError(const core::JsonReader& reader);

    // The number of a save that the server answered, with how it ended.
    struct SaveAnswer {
        std::int64_t id = 0;
        core::Result<void> saved{};
    };

    [[nodiscard]] static SaveAnswer readSaveAnswer(const core::JsonReader& reader);

    void tellOutage(const net::Failure& failure);
    void sendHello();
    [[nodiscard]] core::Json listReloadRules() const;
    void receive(std::string_view data, bool binary);
    void submitLine(std::string line, core::Json id);
    void listCommands();
    void failSaves();
    void apply();

    DevelopmentSession& session;
    ConsoleRelay& consoleRelay;
    std::string address;
    WebSocketsClient webSockets;

    // Declared before the socket, so the socket lets go of its connection before the job system ends.
    std::unique_ptr<core::JobSystem> jobs;
    std::unique_ptr<net::WebSocket> socket;

    // The messages that arrived while the debugger halted the app, which the first pump after the halt delivers in order, each with whether it is binary.
    std::vector<std::pair<std::string, bool>> held;
    core::Json batch;
    std::vector<std::vector<std::uint8_t>> contents;
    std::string serverSession;
    std::int64_t revision = 0;

    // Whether the log already tells that the server is out of reach, until the app connects again.
    bool outageTold = false;
    std::vector<io::PackageWatcher::Rule> reloadRules;

    // The saves that the server has not answered yet, by the number that its answer names.
    std::map<std::int64_t, DevelopmentSession::SaveHandler> saves;
    std::int64_t lastSave = 0;
};

} // namespace haylen::platform
