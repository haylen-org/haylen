#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "content/Downloader.hpp"
#include "content/LocalStore.hpp"
#include "content/ReleasePackage.hpp"
#include "content/UpdateOffer.hpp"
#include "content/format/Catalog.hpp"
#include "haylen/content/Delivery.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/gpu/Language.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::content {

// Updates the content of an app from the channel of a publication tree as one transaction. A check reads the signed pointer of the channel, rejects a generation older than the one the app accepted last, and downloads, verifies and decrypts the manifest it names. An install checks that the device has room for it, downloads the records of its required files that the device lacks, and only once all of them are verified and durable writes the new state of the store, which names the new content as active and the content before it as previous. A crash, a lost network or a full disk at any point leaves the content the app plays as it was, and the records already downloaded serve the next attempt, which resumes where this one stopped. The new content plays from the next start of the app. It runs on the thread that polls the event loop.
class Updater final {
  public:
    static constexpr std::uint64_t kMaximumDescriptorSize = 64 * 1024;
    static constexpr std::uint64_t kMaximumManifestSize = std::uint64_t{640} << 20;

    struct Collection {
        std::uint64_t removedRecords = 0;
        std::uint64_t freedBytes = 0;
    };

    // Receives what a check found: an offer, nothing when the app plays the newest content, or the error.
    using Found = std::function<void(core::Result<std::optional<UpdateOffer>, Error> offer)>;

    // Receives the end of an install, without an error once the new state is durable.
    using Installed = std::function<void(core::Result<void, Error> result)>;

    // The updates of the settings name the publication tree, with its address ending in a slash, and the channel, and their rules name the packs, which updates leave to the stores that deliver them. The settings outlive the updater, which reads their rules at every check, so rules whose preload groups expand later reach the next check. An update brings the shaders of the language of the device alone.
    Updater(std::shared_ptr<ReleasePackage> releasePackage, core::JobSystem& jobSystem, Transport& contentTransport, Downloader& recordDownloader, const core::AppConfig::Content& contentSettings, gpu::Language deviceLanguage = gpu::Language::None);
    ~Updater();

    Updater(const Updater&) = delete;
    Updater& operator=(const Updater&) = delete;

    // Asks the channel for newer content and calls back with what it offers, with nothing when the app plays the newest content, or with the error.
    void check(Found done);

    // Installs an offer as the content of the next start, and calls back with no error once the new state is durable. Throws nothing: a shortage of room fails with `DiskFull`, which names the bytes needed and available.
    void install(const UpdateOffer& offer, std::function<void(const Downloader::Progress&)> progress, Installed done);

    // Ends the check or install that runs with `Cancelled`.
    void cancel();

    // Removes from the store what neither the content that ships with the app, the active content, the previous one nor the one an install is bringing uses. A collection that runs when the updater goes away stops and leaves the store as it was.
    void collect(std::function<void(core::Result<Collection, Error> collected)> done);

    // The room that downloading records takes in the store: their bytes, their journal entries, the staged starts of the records that download at once and the margin the device keeps free.
    [[nodiscard]] static std::uint64_t getRequiredSpace(std::uint64_t downloadBytes, std::uint64_t records) noexcept;

    // The address of a pack of the publication tree.
    [[nodiscard]] std::string locate(const ShardReference& pack) const;

    // The chunks of the files of a catalog with a delivery that belong to no pack and that a device of the shader language needs, each once, since a store installs the packs on its own.
    [[nodiscard]] static std::vector<Catalog::Chunk> getChunks(const Catalog& catalog, Delivery delivery, const core::AppConfig::Content& rules, gpu::Language language = gpu::Language::None);

  private:
    // The way of an answer of a key provider to the frame thread. The answer comes from any thread and maybe after the app ended, so the job system leaves it as the updater goes away.
    struct AnswerPath {
        std::mutex mutex;
        core::JobSystem* jobs = nullptr;
    };

    void fetch(const std::string& url, std::uint64_t maxSize, std::function<void(core::Result<std::vector<std::uint8_t>, Error> bytes)> done);
    void readOffer(std::uint64_t generation, const Digest& manifest, std::vector<std::uint8_t> bytes, bool keyRequested, Found done);
    void requestKey(std::uint64_t generation, const Digest& manifest, std::vector<std::uint8_t> bytes, const Digest& key, Found done);
    void cancelDownloads();
    void commit(const UpdateOffer& offer, Installed done) const;
    static void markPending(LocalStore& store, const UpdateOffer& offer);
    [[nodiscard]] static LocalStore::Retained retain(const ReleasePackage& releasePackage, const StoreState& state);
    static void retain(const ReleasePackage::Content& content, LocalStore::Retained& retained);
    [[nodiscard]] static std::uint64_t getRequiredSpace(const UpdateOffer& offer) noexcept;
    [[nodiscard]] static bool isPacked(std::string_view path, const core::AppConfig::Content& rules);

    std::shared_ptr<ReleasePackage> release;
    core::JobSystem& jobs;
    Transport& transport;
    Downloader& downloader;
    const core::AppConfig::Content& settings;
    gpu::Language language;
    std::string baseUrl;
    std::string channel;
    core::LifetimeSource lifetime;
    std::shared_ptr<AnswerPath> answers = std::make_shared<AnswerPath>();
    std::shared_ptr<std::atomic<bool>> stopping = std::make_shared<std::atomic<bool>>(false);
    std::vector<std::shared_ptr<Transport::Transfer>> transfers;

    // The requests of the installs that run, such as one that the engine started by itself next to one of the app.
    std::set<std::uint64_t> downloads;
    std::uint64_t checks = 0;

    // The number of cancels so far, which a step of a check or an install that runs on a pool compares once it returns, since it holds no transfer that a cancel could end.
    std::uint64_t cancels = 0;
};

} // namespace haylen::content
