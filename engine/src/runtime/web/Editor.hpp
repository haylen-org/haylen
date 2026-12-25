#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform::web {

// The editor contract of the page, which the `HaylenEditorHost` of `platform/web/haylen-runtime.js` makes its requests through, each with the id of its request where it answers later. The editor learns when apps start and stop and how their frames perform, and it edits the files of the package that plays, under its overlay, as atomic batches that each make a new revision of the package. The requests that answer a number answer -1 when they fail, with the error kept for `getLastError`. The runtime of a release, which carries the bootstrap of its app, plays only its protected release and refuses every request that edits or runs a package.
class Editor final {
  public:
    // The empty package that a page fills file by file, which a page of the editor plays from its start until its first project, under the identifier of the location of the editor.
    [[nodiscard]] static std::shared_ptr<io::Package> createEditorPackage();

    // Where the project of the page comes from, its origin and its storage namespace, which names a project whose `haylen.json` names no identifier.
    [[nodiscard]] static std::string editorLocation();

    // The player reports without a data pointer, so these reach the editor of the process through the process.
    static void hearPlayer(const core::EmbeddingClient::Report& report);
    static void hearReload(const core::Json& report);
    static void hearError(std::string_view report);

    // Hears the reports of the player, which tell the page when an app starts, with the error that stopped its start, or failed to start, and when it stops, pass it frame statistics about once per second and answer the requests of the editor to apply changes once a frame applied them. A start answers the request of the editor that ran the app, and one that something holds, such as the download of the content that the app needs, answers it once the main script ran.
    void hear(const core::EmbeddingClient::Report& report);

    // Passes the report of every batch of changes that hot reload applied to the page.
    void reportReloaded(const core::Json& report);

    // Passes the record of an error that stopped the app to the page. The error of a start that a request of the editor waits for reaches the page in the answer of that request alone.
    void reportError(std::string_view report);

    // The last error of a request, as the JSON `{code, message}`, which the page rejects the request with.
    [[nodiscard]] const char* getLastError() const noexcept;

    // The edits are a JSON list of operations whose bytes are buffers of the table. The `applyChanges` request hands the paths that the batches touched to hot reload in development, or restarts the app otherwise.
    int edit(const char* operations, const std::uint32_t* buffers, int count);
    int clearFiles();
    int applyChanges(double request);
    int runFiles(double request);
    int loadZip(double request, const std::uint8_t* bytes, int size);
    int stopApp();

    // Whether this runtime loads the engine parts of plugins, which the dynamic runtime of the web SDK does.
    [[nodiscard]] static bool loadsPlugins() noexcept;

    // Loads the side modules of the engine parts that the list names, a file in the form of the file of `--plugins`, for the next app that runs, in place of those of the list before it.
    int usePlugins(const char* list);
    void inspect(double request, const char* path);

    // Hands a request of the Debug Adapter Protocol to the debugger of the development session, whose answers and log points reach the page before the call returns. The page calls it between two frames, while no code of the app runs.
    int debug(const char* message);

    // Queues a line of the developer console from the page, whose result reaches the page in the next frame.
    void runConsoleLine(double id, const char* line);

  private:
    static constexpr double kStatsInterval = 1000.0;
    static constexpr std::string_view kStopped = "The app was stopped before it answered the request.";

    // A request whose answer waits for a frame or a start, with the revision of the package it applies.
    struct PendingRequest {
        double request = 0.0;
        int revision = 0;
    };

    // One step of a batch of edits, checked before any of them applies.
    struct Edit {
        enum class Kind : std::uint8_t {
            Write,
            Remove,
            Rename,
        };

        Kind kind = Kind::Write;
        std::string path{};
        std::string target{};
        std::vector<std::uint8_t> bytes{};
    };

    // The edits by the `op` that the requests of the editor contract name them with.
    class EditOperations final : public core::EnumTable<Edit::Kind, EditOperations> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"write", Value::Write}, {"remove", Value::Remove}, {"rename", Value::Rename}}};
    };

    // The sizes of the files of a package by their paths.
    using FileSizes = std::map<std::string, std::uint64_t, std::less<>>;

    void reportStarted(core::Engine& engine);
    void reportStartFailed(const core::Json& error);
    [[nodiscard]] static core::Json describeApp(const core::Engine& engine);

    // Answers the requests that wait for an app to start with the app and the error that stopped its start, or null.
    void answerRuns(const core::Json& app, const core::Json& error);
    void addRun(double request);

    // Fail the requests that wait for an app to start, or for a frame to apply their changes, which no app will do any more.
    void cancelRuns(std::string_view reason);
    void cancelApplies(std::string_view reason);
    static void fail(const std::vector<PendingRequest>& requests, std::string_view reason);
    void dropChanges();
    static void reportStopped() noexcept;
    void reportFrame(core::Engine& engine);
    static void refuseConsole(const core::Engine& engine);

    // Answers the requests of the editor to apply changes once a frame applied them, with what hot reload did in that frame. A frame that runs while changes still wait answers nothing.
    void finishFrame();
    [[nodiscard]] core::Json findReport(int applied) const;

    [[nodiscard]] static std::vector<Edit> readEdits(const char* operations, std::span<const std::vector<std::byte>> contents);
    [[nodiscard]] static std::string readPath(const core::Json& operation, const char* key);
    static void checkEdits(const std::vector<Edit>& edits);
    [[nodiscard]] static FileSizes measure(const io::Package& package);

    // Refuses a package that would hold more files or bytes than the project budget of the page, `Module.haylen.projectBudget`.
    static void checkBudget(const FileSizes& files);
    static void answerDebug(const core::Json& message);
    static void completeRequest(double request, bool ok, const core::Json& result);
    static void requireEditable();
    static void requirePlaying();
    [[nodiscard]] static core::Json getFrameStatistics(core::Engine& engine);

    // The paths the page changed since its last `applyChanges`, the revision of the package, the requests that wait for their answer and the reports of hot reload of the frame that runs.
    std::vector<std::string> touched;
    int revision = 0;
    std::vector<PendingRequest> pendingApplies;
    std::vector<PendingRequest> pendingRuns;

    // Whether the app that plays waits for what holds its start, so the requests that ran it wait too.
    bool startHeld = false;
    std::vector<core::Json> frameReports;
    std::string lastError;
    double lastStats = 0.0;
    core::LifetimeSource lifetime;
};

} // namespace haylen::platform::web
