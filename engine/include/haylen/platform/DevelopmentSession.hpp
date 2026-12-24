#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::core {
class Application;
class Kernel;
} // namespace haylen::core

namespace haylen::io {
class OverlayPackage;
}

namespace haylen::platform {

class ConsoleRelay;
class DevelopmentConnection;

// The development state of a process that plays apps while they are being made: the queue of changed package paths, the scanner of the package folder, the connection to the development server with the overlay of the package it writes into, the listeners of what each batch of changes did, and the extension that the runtime of the scripts of the app brings, such as the debugger and the execution budget of Lua, whose client reaches it through the development server or through the page of an editor. The runtime owns it, so the changes, the snapshot of the folder, the connection and the breakpoints outlive every app that restarts under it, and only a process in development has one.
class DevelopmentSession final {
  public:
    // Hears the report of every batch of changes, such as the page or the development server.
    using Reporter = std::function<void(const core::Json& report)>;

    // Takes a message of the debugger to its client in the process, such as the editor of a page.
    using DebugClient = std::function<void(const core::Json& message)>;

    // Hears on the frame thread how the save of a source ended: without a failure once the app holds what the development server built from it, with the code `shaderFailed` and the `path` and the `line` of the mistake in the data for a source that was written while it or another one does not compile, and with the code `failed` for one that was not written.
    using SaveHandler = std::function<void(core::Result<void> saved)>;

    // The part of development that the runtime of the scripts of the app brings, such as the debugger of Lua with the execution budget of its code, which the session keeps for every app that restarts under it. The application of the scripts gives it the extension in `core::Application::prepareDevelopment`, and otherwise the first app that runs scripts in the session does.
    class Extension {
      public:
        virtual ~Extension() = default;

        // Whether the code of the app is held halted, such as at a breakpoint, while the window of the platform keeps the platform responsive.
        [[nodiscard]] virtual bool isHalted() const noexcept = 0;

        // Takes a message of the debugger client, on the frame thread.
        virtual void receive(core::Json message) = 0;

        // The connection to the development server ended, so the client of the debugger is gone.
        virtual void disconnect() = 0;

        // The files of the package that hold the code of the language, such as those of the extension `.lua`, which reload through `HotReloadPlugin::Scripts`, or none for a language whose code reloads through a handler.
        [[nodiscard]] virtual std::optional<io::PackageWatcher::Rule> getSources() const {
            return std::nullopt;
        }
    };

    // One scan of the package folder, which a job on the I/O pool runs because it blocks on the file system. Only one exists at a time, and it frees the folder for the next scan once the job ran or was dropped, so scans never overlap, even when the app restarts during one.
    class Scan final {
      public:
        explicit Scan(DevelopmentSession& owner) noexcept : session(owner) {}
        ~Scan();

        Scan(const Scan&) = delete;
        Scan& operator=(const Scan&) = delete;

        // Queues what changed in the folder since the last scan.
        void run();

      private:
        DevelopmentSession& session;
    };

    // A session reaches the window and the network through the services of the platform in the kernel, and halts the frames of the app only where the player lets the frame thread halt. A session for a package folder takes the snapshot that changes count from at once, so nothing saved while the app starts is lost, and a session with the address of a development server connects to it. A server outside the device waits for the person to grant the local network where the platform asks for it, and a refusal says why the app never connects.
    DevelopmentSession(core::Kernel& kernel, ConsoleRelay& console, bool framesHalt, std::optional<std::filesystem::path> folder = std::nullopt, std::string server = {});

    // Throws `std::invalid_argument` for the address of a development server that an app names and that starts with neither `ws://` nor `wss://`.
    static void checkServer(std::string_view server);
    ~DevelopmentSession();

    DevelopmentSession(const DevelopmentSession&) = delete;
    DevelopmentSession& operator=(const DevelopmentSession&) = delete;

    // The changed package paths that the frame thread takes as one batch, with the revision of the package that they bring the app to.
    struct Changes {
        std::vector<std::string> paths;
        std::int64_t revision = 0;
    };

    // Queues changed package paths from any thread, which bring the package to `revision`, the number that their source gives every batch it makes, such as the development server, the page of an editor or a scan of the folder. The frame thread takes them as one batch with the newest revision.
    void addChanges(std::span<const std::string> paths, std::int64_t revision);
    [[nodiscard]] Changes takeChanges();
    [[nodiscard]] bool hasChanges() const;

    // The revision of the last batch that the frame thread took, which a report without changes of its own, such as a restart that the developer asked for, names.
    [[nodiscard]] std::int64_t getRevision() const;

    // Returns the next scan of the folder, or null without a folder and while the last scan still exists.
    [[nodiscard]] std::shared_ptr<Scan> beginScan();

    void addReporter(Reporter reporter);
    void report(const core::Json& value) const;

    // Whether the session was given a development server, which needs the package to play under an overlay that takes the files the server sends, whether or not the server is in reach.
    [[nodiscard]] bool hasServer() const noexcept {
        return connection != nullptr;
    }

    // Whether the connection to the development server is open, so the server hears what the app sends.
    [[nodiscard]] bool isConnected() const noexcept;

    // The overlay of the package that plays, which the runtime sets whenever it starts an app.
    void setOverlay(std::shared_ptr<io::OverlayPackage> value);
    [[nodiscard]] io::OverlayPackage* getOverlay() const noexcept {
        return overlay.get();
    }

    // Delivers what the development server sent since the last call, on the frame thread.
    void pump();

    // Lets the application bring the extension of its language, unless the session has one, before the app plays, so the files of its language count from the first scan and the first message to the development server, whether or not the app starts.
    void prepare(core::Application& application);

    // Gives the session the extension of the runtime of the scripts of the app, which it keeps from then on. Throws `std::logic_error` for a second one, since the debugger of another runtime takes the messages of the client through `setAdapter` while its app plays.
    void setExtension(std::unique_ptr<Extension> value);
    [[nodiscard]] Extension* getExtension() const noexcept {
        return extension.get();
    }

    // Lets the debugger of the language runtime of the app that plays take the messages of the client in the place of the extension, from the start of the app until it stops, which hands null.
    void setAdapter(Extension* value) noexcept {
        adapter = value;
    }

    // The part that takes the messages of the debugger client: the adapter of the app that plays, or else the extension.
    [[nodiscard]] Extension* getDebugger() const noexcept {
        return adapter != nullptr ? adapter : extension.get();
    }

    // Whether the debugger holds the code of the app halted.
    [[nodiscard]] bool isHalted() const noexcept {
        const Extension* debugger = getDebugger();
        return debugger != nullptr && debugger->isHalted();
    }

    // Names the client of the debugger in the process, which a session with a development server never asks, since the editor of that server is its client.
    void setDebugClient(DebugClient value) {
        debugClient = std::move(value);
    }

    // Hands a message of the debugger to its client, through the development server where the session has one.
    void sendDebug(const core::Json& message) const;

    // Saves the text of a source of the app, such as a material graph that an editor inside the app made, into the folder of the app on the machine of the developer through the development server, which builds it like a source that the developer saves. The path is a package path, and the server writes only the kinds of sources that it knows. The handler hears a failure while the server is out of reach and nothing once its owner ended, and a session without a server throws `std::logic_error`.
    void saveSource(std::string path, std::string text, SaveHandler done, core::Lifetime owner = {});

    // Watches the files that the rules of the reload handlers of plugins name besides those of the package and the code of the extension, in the scans of the package folder and on the development server.
    void setReloadRules(std::vector<io::PackageWatcher::Rule> rules);

    // Whether a package path is one that hot reload reads without a handler: a file that every package holds, such as `haylen.json` and the content, or one that holds the code of the extension.
    [[nodiscard]] bool isWatched(std::string_view path) const;

    // Whether the frames of the app may halt, which a page, whose one thread delivers every message, never does.
    [[nodiscard]] bool canHaltFrames() const noexcept {
        return haltable;
    }

    // Keeps the platform responsive while the code of the app halts, and returns whether the app must let the halt go, such as when the window closes.
    [[nodiscard]] bool pumpHaltedEvents();

    // Records that the developer asked the development server to restart the app, which the frame thread takes once.
    void requestRestart() noexcept {
        restartRequested = true;
    }
    [[nodiscard]] bool takeRestartRequest() noexcept {
        return std::exchange(restartRequested, false);
    }

    // Records how a source that the development server builds for the app turned out, such as a shader: the failure of one that does not compile, or no failure once every source built again after one, which the frame thread takes in order.
    void addBuildResult(std::optional<core::AppError> failure) {
        buildResults.push_back(std::move(failure));
    }
    [[nodiscard]] std::vector<std::optional<core::AppError>> takeBuildResults() noexcept {
        return std::exchange(buildResults, {});
    }

  private:
    // The files that hold the code of the extension, or none without an extension or without files of its own.
    [[nodiscard]] std::optional<io::PackageWatcher::Rule> getSources() const;

    // Hands the watcher and the connection the rules of the extension and of the reload handlers.
    void updateRules();

    WindowClient window;
    bool haltable;
    std::unique_ptr<io::PackageWatcher> watcher;
    std::unique_ptr<DevelopmentConnection> connection;
    std::vector<io::PackageWatcher::Rule> handlerRules;
    std::shared_ptr<io::OverlayPackage> overlay;
    std::atomic<bool> scanning = false;
    mutable std::mutex mutex;
    std::vector<std::string> pending;
    std::int64_t pendingRevision = 0;
    std::int64_t revision = 0;
    std::int64_t scans = 0;
    std::vector<Reporter> reporters;
    DebugClient debugClient;
    bool restartRequested = false;
    std::vector<std::optional<core::AppError>> buildResults;

    // The extension talks to its client through the connection, so it goes first.
    std::unique_ptr<Extension> extension;
    Extension* adapter = nullptr;
};

} // namespace haylen::platform
