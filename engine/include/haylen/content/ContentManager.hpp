#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/content/Error.hpp"
#include "haylen/content/PackSource.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::io {
class MountedPackage;
}

namespace haylen::content {

class ContentRestorer;
class Downloader;
class ReleasePackage;
class ShardReference;
class Updater;
struct UpdateOffer;

// The content of the running app: which content plays, which of its files are on the device, and its updates. In a protected release it brings the required files that the device lacks before the app starts, downloads the prefetched files in the background once the app runs, brings the files that load on demand when the app asks for them, and checks the update channel of the app and installs newer content that plays from the next start. In development it plays the folder of the app, where the files that `haylen.json` delivers later are on the device only once something brought them, as they would be in a release, so an app learns early that it loads them the way a release needs. Its callbacks run on the frame thread, and it never shows cryptographic details.
class ContentManager final {
  public:
    // Idle when nothing runs, Checking while it asks the channel, Downloading while it brings files or an update, Ready once an update is installed and plays from the next start, and Failed after an error, which `getError` holds.
    enum class Status : std::uint8_t {
        Idle,
        Checking,
        Downloading,
        Ready,
        Failed,
    };

    struct Progress {
        std::uint64_t receivedBytes = 0;
        std::uint64_t totalBytes = 0;
    };

    // Newer content that the channel offers: its generation, the bytes that installing it downloads and the bytes of its required content that the device already holds, which it reuses.
    struct Update {
        std::uint64_t generation = 0;
        std::uint64_t downloadBytes = 0;
        std::uint64_t reusedBytes = 0;
    };

    // The content and its downloads for debugging. The reads count since the content was mounted: the shards open now, the chunks decoded with their plain bytes and the seconds that reading, decrypting, decompressing and checking them took, and the reads that run now. The downloads count since the app started, with the records that still wait, the range requests that run, the bytes per second over the last half second and the bytes that the last update offer reuses. A survey on a worker, at most once a second while something reads the statistics, counts the shards of the content that the device holds as files, installed with the app or by a store, the shards it does not, whose records the local store or the server brings, the chunks that the device holds in neither, and the prefetched chunks among them.
    struct Statistics {
        std::uint64_t generation = 0;
        std::uint64_t catalogFiles = 0;
        std::uint64_t storedRecords = 0;
        std::uint64_t storedBytes = 0;
        std::uint64_t openShards = 0;
        std::uint64_t decodedChunks = 0;
        std::uint64_t decodedBytes = 0;
        double decodeTime = 0.0;
        std::uint64_t activeReads = 0;
        std::uint64_t downloadedBytes = 0;
        std::uint64_t requests = 0;
        std::uint64_t resumedRecords = 0;
        std::uint64_t pendingDownloads = 0;
        std::uint64_t wantedRecords = 0;
        std::uint64_t activeTransfers = 0;
        double downloadRate = 0.0;
        std::uint64_t reusedBytes = 0;
        std::uint64_t installedShards = 0;
        std::uint64_t remoteShards = 0;
        std::uint64_t missingChunks = 0;
        std::uint64_t pendingPrefetch = 0;
    };

    using ProgressCallback = std::function<void(const Progress&)>;
    using Completion = std::function<void(core::Result<void, Error> result)>;

    // The events of the updates of the content, whose texts are valid while the event is delivered.
    struct ContentUpdateAvailable {
        std::uint64_t generation = 0;
        std::uint64_t downloadBytes = 0;

        static void describe(core::TypeBuilder<ContentUpdateAvailable>& type) {
            type.name("ContentUpdateAvailable").category(core::TypeDescriptor::Category::Event).field<&ContentUpdateAvailable::generation>("generation").field<&ContentUpdateAvailable::downloadBytes>("downloadBytes");
        }
    };
    struct ContentUpdateReady {
        std::uint64_t generation = 0;

        static void describe(core::TypeBuilder<ContentUpdateReady>& type) {
            type.name("ContentUpdateReady").category(core::TypeDescriptor::Category::Event).field<&ContentUpdateReady::generation>("generation");
        }
    };
    struct ContentUpdateFailed {
        Error::Code code = Error::Code::UnsupportedFormat;
        std::string_view message;

        static void describe(core::TypeBuilder<ContentUpdateFailed>& type) {
            type.name("ContentUpdateFailed").category(core::TypeDescriptor::Category::Event).field<&ContentUpdateFailed::code>("code").field<&ContentUpdateFailed::message>("message");
        }
    };

    // The content that the app played last could not play again, so the package fell back to earlier content, which the app hears once it started.
    struct ContentRecovered {
        std::string_view manifest;
        std::string_view reason;

        static void describe(core::TypeBuilder<ContentRecovered>& type) {
            type.name("ContentRecovered").category(core::TypeDescriptor::Category::Event).field<&ContentRecovered::manifest>("manifest").field<&ContentRecovered::reason>("reason");
        }
    };

    static void addEvents(core::TypeRegistry& types);

    ContentManager(core::Engine& owner, const io::MountedPackage& package, const core::AppConfig& config);
    ~ContentManager();

    ContentManager(const ContentManager&) = delete;
    ContentManager& operator=(const ContentManager&) = delete;

    // Holds the start of the app until its required files are on the device, which a release with a store downloads through the transport, then collects what the store no longer needs, downloads the prefetched files and, with updates on, checks the channel. The rules of `haylen.json` that name preload groups need the group manifest, which comes down first when the device lacks it.
    void start(Transport& network);

    // Ends the downloads and checks that run, so nothing reaches the transport once its provider stops.
    void stop();

    // Brings files that the engine reads before the app starts, by their paths relative to `content`, and calls `ready` on the frame thread once all of them are on the device and readable, before the app starts. It calls `ready` at once when they are on the device already. In a release that holds the start for its required files, the files come down after them behind the update screen, which shows a failure and tries again. Otherwise the start of the app holds for them, and a failure shows the error screen. An error that `ready` throws later shows the error screen like an error of the start. The end of the owner drops the call. Throws `std::invalid_argument` for a file that does not exist.
    void bringBeforeStart(std::vector<std::string> paths, std::function<void()> ready, core::Lifetime owner = {});

    // Reports progress and drives the downloads once per frame.
    void update();

    // Whether the app plays a protected release, as it does in a release build.
    [[nodiscard]] bool isProtected() const noexcept;

    // The generation of the content that plays: 1 for the content that ships with a release, the generation of its channel for an update, and 0 in development.
    [[nodiscard]] std::uint64_t getGeneration() const;
    [[nodiscard]] std::string getChannel() const;

    [[nodiscard]] Status getStatus() const noexcept {
        return status;
    }
    [[nodiscard]] const std::optional<Error>& getError() const noexcept {
        return error;
    }
    [[nodiscard]] const Progress& getProgress() const noexcept {
        return progress;
    }

    // The update that the last check found, until it is installed.
    [[nodiscard]] std::optional<Update> getUpdate() const;

    // Whether the app waits for its required files before it starts, while the engine shows their download.
    [[nodiscard]] bool isHoldingStart() const noexcept {
        return holdingStart;
    }

    // Whether every byte of an asset, by its path relative to `content`, is on the device and readable now, so loading it never waits. A file of a package that a plugin mounts over the app, such as a mod, is on the device whatever the file that it covers needs. On the web the bytes that the browser keeps become readable once a load reads them in.
    [[nodiscard]] bool isLocal(std::string_view path) const;

    // Whether every asset of a preload group of the asset manager is on the device, so preloading it never waits for a download. Throws `std::invalid_argument` for a group that is not defined.
    [[nodiscard]] bool isGroupLocal(std::string_view group) const;

    // Reads the shards of a pack from a folder where a store installed them while the app runs, such as an asset pack that a store delivered on demand, so its assets load from then on. In development the folder of the app holds every pack, so it does nothing. Throws `std::runtime_error` for a path that is no folder.
    void addPackFolder(const std::filesystem::path& folder);

    // Adds a source of packs, which the manager asks after the sources before it for a pack that an asset needs, before the content server, and returns the connection that removes it. A source whose owner ended leaves the next time a pack is wanted. A source that the connection or its owner removes while it delivers counts as one that does not deliver the pack.
    core::Connection addPackSource(std::shared_ptr<PackSource> source, core::Lifetime owner = {});

    // Brings the assets that the device lacks, by their paths relative to `content`, and calls back once all of them are on the device and readable, for a load that follows: the assets of packs from the sources of packs first, and the rest from the content server. The end of the owner drops both calls, and the assets still arrive. Throws `std::invalid_argument` for an asset that does not exist.
    void acquire(const std::vector<std::string>& paths, ProgressCallback onProgress, Completion done, core::Lifetime owner = {});

    // Brings the assets that the device lacks like `acquire`, without reading them in where the store keeps them elsewhere, as on the web, so a large prefetch holds no memory for what nothing reads yet.
    void prefetch(const std::vector<std::string>& paths, ProgressCallback onProgress, Completion done, core::Lifetime owner = {});

    // Asks the channel for newer content and calls back with the update that it offers, or with nothing when the app plays the newest content. The end of the owner drops the call, and a found update still reaches `getUpdate`. Throws `std::logic_error` in an app without a content server.
    void check(std::function<void(core::Result<std::optional<Update>, Error> update)> done, core::Lifetime owner = {});

    // Installs the update that the last check found, checking first when none was found, as the content of the next start. The end of the owner drops both calls, and the update still installs. A call for an update that installs already waits for that install.
    void download(ProgressCallback onProgress, Completion done, core::Lifetime owner = {});

    // Starts the app again on the installed update, which a check and a download made ready. Throws `std::logic_error` when no update is ready.
    void apply();

    // Stops the check or the download that runs, which fail with `Cancelled`, and tries the required files again after a failure while the app waits for them.
    void cancel();
    void retry();

    [[nodiscard]] Statistics getStatistics() const;

    // The name of a status as Lua reads it, such as `downloading`.
    [[nodiscard]] static std::string_view getStatusName(Status value) noexcept;

  private:
    static constexpr std::chrono::milliseconds kRateInterval{500};
    static constexpr std::chrono::milliseconds kSurveyInterval{1000};

    // The seconds before the first try that the manager makes by itself after a failure that may pass, which double with each further failure up to the longest pause, and the largest share of a pause that chance takes off, so the devices that one failure of a server hit do not all come back at once.
    static constexpr double kFirstPause = 1.0;
    static constexpr double kLongestPause = 300.0;
    static constexpr double kPauseJitter = 0.5;

    // What the last survey of the content counted.
    struct Survey {
        std::uint64_t installedShards = 0;
        std::uint64_t remoteShards = 0;
        std::uint64_t missingChunks = 0;
        std::uint64_t pendingPrefetch = 0;
    };

    // A source of packs as the manager holds it. Removing it answers the requests that wait for it as not delivered, and its late answers change nothing.
    class PackSourceLink final : public core::Connection::Link {
      public:
        PackSourceLink(std::shared_ptr<PackSource> value, core::Lifetime sourceOwner) : source(std::move(value)), owner(std::move(sourceOwner)) {}

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return source != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

        std::shared_ptr<PackSource> source;
        core::Lifetime owner;
        std::map<std::uint64_t, std::function<void()>> waiting;
        core::ScopedConnection ending;
        bool blocked = false;
    };

    using PackSources = std::vector<std::shared_ptr<PackSourceLink>>;

    // An update that installs, with everyone who asked for it. Nobody joins one that was cancelled.
    struct Install {
        std::shared_ptr<const UpdateOffer> offer;
        std::vector<ProgressCallback> progress;
        std::vector<Completion> done;
        bool cancelled = false;
    };

    // What the app needs of a domain of its release before it starts and that the device lacks.
    struct Lacking;

    // Files that the engine reads before the app starts, and what reads them once they are on the device.
    struct StartFiles {
        std::vector<std::string> paths;
        std::function<void()> ready;
    };

    void bringAssets(const std::vector<std::string>& paths, ProgressCallback onProgress, Completion done, bool readIn);

    // Asks the sources for each pack in turn, and then for the next pack, until every pack was asked for or a source failed.
    void deliverPacks(std::vector<std::string> packs, std::size_t index, std::shared_ptr<const PackSources> sources, ProgressCallback onProgress, Completion done);
    void askSource(std::string pack, std::shared_ptr<const PackSources> sources, std::size_t index, ProgressCallback onProgress, Completion done);
    void fetchFromServer(std::vector<std::string> wanted, ProgressCallback onProgress, Completion done, bool readIn);

    void startCheck();

    // Installs the offer, or joins the install of the same update that runs already, such as the one that the engine started by itself, so the app hears once that the update is ready.
    void installOffer(ProgressCallback onProgress, Completion done);
    void finishInstall(Install& install, const core::Result<void, Error>& installed);
    void bringRequired();

    // What the device lacks of the files that the app needs before it starts: of the app domain, whose shaders of the engine a page brings for its shader language alone, and of the content.
    [[nodiscard]] static std::vector<Lacking> findRequired(const ReleasePackage& package, const core::AppConfig::Content& rules, gpu::Language device);
    void fetchRequired(std::vector<Lacking> lacking, std::size_t index);
    void finishRequired(const core::Result<void, Error>& brought);
    void bringGroupManifest();
    void bringStartFiles();
    void finishStart();

    // Runs a step of the start that reads files once they arrived, and returns false when it failed, whose error shows the error screen as an error of the start.
    [[nodiscard]] bool runStartStep(const std::function<void()>& step);
    void prefetchRules();
    void startSurvey();
    void fail(const Error& failure);
    void settle();

    // The network and the state of the app steer the work of the manager: the work that failed starts again when the network comes back or the pause after the failure ends, and the background downloads stop while the app is in the background.
    void listen();
    void resumeFailed();

    // Plans the next try of the work that failed, and returns `false` for a failure that stays whatever the manager tries and for one that the app asked for. Records that arrived since the last plan make the pause the first one again.
    [[nodiscard]] bool planRetry(const Error& failure);
    void pauseBackground();
    void resumeBackground();

    // Brings back the content that the device removed while the app was in the background, such as the caches that iOS and tvOS may empty, and asks for it again when the network returns after a failure.
    void bringBackLost();
    void finishBringingBack(const core::Result<void, Error>& brought);

    // The room that downloading records needs, or the error that tells how much the device lacks.
    [[nodiscard]] std::optional<Error> checkRoom(std::uint64_t downloadBytes, std::uint64_t records, std::uint64_t available) const;

    // Whether the content has a server to download from: the server of `haylen.json`, or the place that the release of a web page stays.
    [[nodiscard]] bool hasServer() const noexcept;

    // The address of a shard: next to the release on a web page for the shards that ship with the app, or in the publication tree of the server.
    [[nodiscard]] std::string locate(const ShardReference& pack) const;
    [[nodiscard]] std::string toPackagePath(std::string_view path) const;

    core::Engine& engine;
    const io::MountedPackage& mounted;
    std::shared_ptr<ReleasePackage> release;
    core::AppConfig::Content settings;

    // The shader language of the GPU device, whose parts of the shader packages the manager brings, which a device that replaces a lost one shares.
    gpu::Language language = gpu::Language::None;
    std::unique_ptr<Downloader> downloader;
    std::unique_ptr<Updater> updater;
    std::unique_ptr<ContentRestorer> restorer;
    std::shared_ptr<const UpdateOffer> offer;

    // The update that was installed last, which a restart plays, also once a check found newer content.
    std::shared_ptr<const UpdateOffer> readyUpdate;
    std::vector<std::shared_ptr<Install>> installs;
    std::shared_ptr<core::LifetimeSource> startHold;
    core::ScopedConnection recoveryReport;
    std::vector<core::ScopedConnection> listeners;
    core::LifetimeSource lifetime;
    std::set<std::string> broughtInDevelopment;
    std::vector<StartFiles> startFiles;
    PackSources packSources;
    std::uint64_t packRequests = 0;
    Status status = Status::Idle;
    std::optional<Error> error;
    Progress progress;
    bool holdingStart = false;
    bool inBackground = false;
    bool lostWanted = false;
    bool prefetchWanted = false;
    bool prefetching = false;
    bool checkAgain = false;
    std::uint64_t prefetchRequest = 0;
    std::optional<std::chrono::steady_clock::time_point> retryAt;
    double retryPause = kFirstPause;
    std::uint64_t retryRecords = 0;
    math::Random random;
    std::chrono::steady_clock::time_point rateSampled = std::chrono::steady_clock::now();
    std::uint64_t rateBytes = 0;
    double downloadRate = 0.0;
    Survey survey;
    mutable bool surveyWanted = false;
    bool surveying = false;
    std::chrono::steady_clock::time_point surveyed;
};

} // namespace haylen::content

namespace haylen::core {

template <> struct EnumNames<haylen::content::ContentManager::Status> : EnumTable<haylen::content::ContentManager::Status> {
    static constexpr std::array<Entry, 5> kNames{{{"idle", Value::Idle}, {"checking", Value::Checking}, {"downloading", Value::Downloading}, {"ready", Value::Ready}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
