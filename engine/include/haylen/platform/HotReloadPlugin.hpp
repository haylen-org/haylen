#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "haylen/platform/DevelopmentSession.hpp"

namespace haylen::platform {

class DebugChannelService;
class ReloadHandlersService;

// Applies the changes of an app in development, even while the error screen shows. The handlers that plugins add decide how the files of their folders and extensions reload, before every other rule. Changed assets reload in place, a changed Lua module reloads in place with the state of the app, a removed module that no code of the app requires leaves the app in place, and a change that cannot apply in place restarts the app: `haylen.json`, a plugin manifest, the file that starts the app, such as `source/main.lua`, a removed module that code of the app still requires, a module that cannot merge and any module while `lua.reload` is `restart`. The report of every batch tells for each changed file whether it applied in place, waits for the next load, never counts, was rejected or restarts the app, and why. A batch that fixed an error of frame code or of a reload resumes the app from the error screen. The changes come from the development session of the host, from its scans of the package folder, the page or the development server. The runtime of the scripts reloads their code through `Scripts`, which the Lua module of hot reload gives the plugin only in development, so apps that ship load their modules exactly as before. The plugin also carries the messages of the debugger of a language runtime to its client through `haylen.platform.DebugChannel`.
class HotReloadPlugin final : public core::Plugin {
  public:
    static constexpr std::chrono::milliseconds kScanInterval{500};

    // A batch that touches more loaded modules than this, such as a switch of branches, restarts the app instead.
    static constexpr std::size_t kRestartModules = 32;

    // What a batch did with a changed file: applied it in place, left it to the next load that reads it, left it out since hot reload never reads such a file, rejected it with an error, or restarts the app for it.
    enum class Change : std::uint8_t {
        InPlace,
        NextLoad,
        Ignored,
        Rejected,
        Restart,
    };

    // What a batch did as a whole: applied every change it read, changed nothing that runs, rejected every change it read, applied some changes and rejected others, or restarts the app.
    enum class Outcome : std::uint8_t {
        Applied,
        Unchanged,
        Rejected,
        Partial,
        Restart,
    };

    // A changed file with what the batch did with it and the sentence that tells why.
    struct File {
        std::string path;
        Change change = Change::InPlace;
        std::string reason;
    };

    // A changed file that the batch could not apply, with the error that kept it out.
    struct Rejection {
        std::string path;
        core::AppError error;
    };

    // What one batch of changes did, for the log, the page and the development server, with the revision of the package that it brought the app to, its outcome and every changed file. The restored modules are those whose file holds again the code that runs, after a reload of it failed.
    struct Report {
        std::int64_t revision = 0;
        Outcome outcome = Outcome::Unchanged;
        std::vector<File> files{};
        std::vector<std::string> modules{};
        std::vector<std::string> restored{};
        std::vector<std::string> assets{};
        std::vector<Rejection> rejected{};
        bool resumed = false;
        bool restarted = false;
        std::string reason{};
        double milliseconds = 0.0;

        [[nodiscard]] core::Json toJson() const;
    };

    // What reloads the code of the scripts of an app in development, such as the modules of Lua, which the runtime of the scripts gives the plugin while the app runs.
    class Scripts {
      public:
        virtual ~Scripts() = default;

        // Whether the app loaded the file as code.
        [[nodiscard]] virtual bool isLoaded(std::string_view path) const = 0;

        // The reason why a change of a file of code restarts the app, such as of the file that starts it, or an empty text when the change applies in place or no code of the app loaded the file.
        [[nodiscard]] virtual std::string findRestartReason(core::Engine& engine, const std::string& path) const = 0;

        // Takes the code of a removed file that no code of the app requires out of the app.
        virtual void remove(core::Engine& engine, const std::string& path) = 0;

        // Reloads the code of the files in the order the code requires each other, writes what each file did into the report and returns whether all of them and their hooks applied. A file that cannot apply in place writes a restart with its reason into the report and names itself in `restartFile`.
        [[nodiscard]] virtual bool reload(core::Engine& engine, const std::vector<std::string>& paths, Report& report, std::string& restartFile) = 0;
    };

    // What decides how the changed files of a folder or an extension reload, such as the sources of the runtime of another language.
    class Handler {
      public:
        // What the reload of a file did and why, which the report of the batch shows, where a restart restarts the app.
        struct Result {
            Change change = Change::InPlace;
            std::string reason{};
        };

        virtual ~Handler() = default;

        // Reloads a file that changed or went away, whose path is relative to the package. An exception rejects the file with its message until the next save.
        [[nodiscard]] virtual Result reload(core::Engine& engine, const std::string& path) = 0;
    };

    explicit HotReloadPlugin(DevelopmentSession* developmentSession);
    ~HotReloadPlugin() override;

    static constexpr std::string_view kService = "haylen.development.HotReload";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Whether the app runs in development, where changes to its files reach it.
    [[nodiscard]] bool isActive() const noexcept {
        return session != nullptr;
    }

    // Gives the plugin what reloads the code of the scripts of the app while the app runs in development, or none. Throws `std::logic_error` while another runtime holds the place, since the sources of a second language reload through `addHandler`.
    void setScripts(Scripts* value);

    // Hands the changed files that the rule names to the handler, before the rules of hot reload and the handlers added before it, until the connection disconnects or the owner ends, while blocking the connection passes the files on. The session watches those files and the development server pushes them. Throws `std::invalid_argument` for a rule without a folder and an extension, a folder outside the source and the content of the app and its plugins, an extension without its dot and an owner that already ended.
    core::Connection addHandler(io::PackageWatcher::Rule rule, std::shared_ptr<Handler> handler, core::Lifetime owner = {});

    // Fires after every batch that did something, with its report.
    core::Signal<const Report&> reloaded;

  private:
    // An added handler and the link of its connection, which ends once the handler is removed.
    struct HandlerEntry final : core::Connection::Link {
        HotReloadPlugin* plugin = nullptr;
        io::PackageWatcher::Rule rule;
        std::shared_ptr<Handler> handler;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return plugin != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // A changed file that a handler takes.
    struct Handled {
        std::string path;
        std::shared_ptr<Handler> handler;
    };

    // The paths of a batch by what they do: the assets by their asset paths and the package paths of the same files, which plugins hear, the modules, and the removed modules that no code of the app requires. A batch that restarts the app keeps the reason, and the file that asked for it, if one did.
    struct Batch {
        std::vector<std::string> assets;
        std::vector<std::string> files;
        std::vector<std::string> modules;
        std::vector<std::string> removed;
        std::vector<Handled> handled;
        std::string restart;
        std::string restartFile;
        bool retry = false;

        // Whether the index of the ids of the assets changed.
        bool ids = false;
    };

    [[nodiscard]] Batch classify(core::Engine& engine, const std::vector<std::string>& changed, Report& report) const;

    // The reason why a changed file of `source/` or a plugin restarts the app, or an empty text when it does not.
    [[nodiscard]] std::string findRestartReason(core::Engine& engine, const std::string& path) const;
    void apply(core::Engine& engine, const DevelopmentSession::Changes& changes);
    void reloadAssets(core::Engine& engine, const Batch& batch, Report& report) const;
    static void readIds(core::Engine& engine, Report& report);
    void removeModules(core::Engine& engine, const Batch& batch, Report& report);

    // Hands the files that handlers take to them and returns whether one applied in place. A file whose handler restarts the app names itself in `restartFile`, with its reason in the report.
    [[nodiscard]] static bool reloadHandled(core::Engine& engine, const Batch& batch, Report& report, std::string& restartFile);

    // The newest handler that takes the path and is not blocked, or none.
    [[nodiscard]] std::shared_ptr<Handler> findHandler(std::string_view path) const;

    // Drops the handlers whose owners ended and tells the session the rules of those that stay whenever they changed.
    void updateRules();

    // Restarts the app for the reason, and marks every changed file that the batch would apply as applied by the restart.
    void restart(core::Engine& engine, const Batch& batch, Report& report, const std::string& reason, const std::string& file);
    static void listRestart(Report& report, const std::string& path, const std::string& reason);

    // The outcome of a batch that applied in place, which `applied` tells failed when a module or a hook raised an error.
    [[nodiscard]] static Outcome decide(const Report& report, bool applied);

    void finish(const Report& report);

    // Shows the failure of a source that the development server builds, or resumes the app once every source built again when that failure is the error that shows.
    void applyBuildResult(core::Engine& engine, std::optional<core::AppError> failure);

    DevelopmentSession* session;
    Scripts* scripts = nullptr;
    std::chrono::steady_clock::time_point lastScan;
    std::vector<std::shared_ptr<HandlerEntry>> handlers;
    bool rulesChanged = false;
    std::optional<core::AppError> buildFailure;
    std::unique_ptr<ReloadHandlersService> handlersService;
    std::unique_ptr<DebugChannelService> debugChannel;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::HotReloadPlugin::Outcome> : EnumTable<haylen::platform::HotReloadPlugin::Outcome> {
    static constexpr std::array<Entry, 5> kNames{{{"applied", Value::Applied}, {"unchanged", Value::Unchanged}, {"rejected", Value::Rejected}, {"partial", Value::Partial}, {"restart", Value::Restart}}};
};

template <> struct EnumNames<haylen::platform::HotReloadPlugin::Change> : EnumTable<haylen::platform::HotReloadPlugin::Change> {
    static constexpr std::array<Entry, 5> kNames{{{"inPlace", Value::InPlace}, {"nextLoad", Value::NextLoad}, {"ignored", Value::Ignored}, {"rejected", Value::Rejected}, {"restart", Value::Restart}}};
};

} // namespace haylen::core
