#include "haylen/content/ContentManager.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <random>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include "content/ContentRestorer.hpp"
#include "content/Downloader.hpp"
#include "content/ReleasePackage.hpp"
#include "content/ShardSet.hpp"
#include "content/UpdateOffer.hpp"
#include "content/Updater.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/StartHolds.hpp"
#include "haylen/io/Path.hpp"
#include "io/MountedPackage.hpp"

namespace haylen::content {

struct ContentManager::Lacking {
    std::shared_ptr<const ShardSet> shards;
    std::vector<Catalog::Chunk> chunks;
};

std::string_view ContentManager::getStatusName(Status value) noexcept {
    return core::EnumNames<Status>::name(value);
}

ContentManager::ContentManager(core::Engine& owner, const io::MountedPackage& package, const core::AppConfig& config) : engine(owner), mounted(package), release(std::dynamic_pointer_cast<ReleasePackage>(package.getAppPackage())), settings(config.content), random(std::random_device{}()) {}

void ContentManager::addEvents(core::TypeRegistry& types) {
    types.add<ContentUpdateAvailable>();
    types.add<ContentUpdateReady>();
    types.add<ContentUpdateFailed>();
    types.add<ContentRecovered>();
}

ContentManager::~ContentManager() = default;

bool ContentManager::isProtected() const noexcept {
    return release != nullptr;
}

std::uint64_t ContentManager::getGeneration() const {
    return release ? release->getContent()->manifest->getEnvelope().generation : 0;
}

std::string ContentManager::getChannel() const {
    return settings.updates ? settings.updates->channel : std::string();
}

std::optional<ContentManager::Update> ContentManager::getUpdate() const {
    if (!offer) {
        return std::nullopt;
    }

    return Update{.generation = offer->generation, .downloadBytes = offer->downloadBytes, .reusedBytes = offer->reusedBytes};
}

std::string ContentManager::toPackagePath(std::string_view path) const {
    return io::Path::asset(engine.getAssets().locate(path));
}

bool ContentManager::isLocal(std::string_view path) const {
    // The file of a file system of a plugin is no content of the app, and its file system reads it where it is. An asset that does not exist is no download to wait for, and its load reports that it is missing.
    const assets::Manager& assets = engine.getAssets();
    if (!io::Path::scheme(path).empty() || !assets.exists(path)) {
        return true;
    }

    const std::string asset = assets.locate(path);
    const std::string file = io::Path::asset(asset);

    // A file of a package mounted over the app, such as a level of a mod, is read from there, so the file of the app that it covers is never downloaded for it.
    if (mounted.isCovered(file)) {
        return true;
    }

    if (!release) {
        return settings.getDelivery(asset) == Delivery::Required || broughtInDevelopment.contains(asset);
    }

    return release->isLocal(file, language);
}

bool ContentManager::isGroupLocal(std::string_view group) const {
    return std::ranges::all_of(engine.getAssets().getGroupPaths(group), [this](const std::string& path) { return isLocal(path); });
}

void ContentManager::addPackFolder(const std::filesystem::path& folder) {
    if (release) {
        release->addPackFolder(folder);
    }
}

void ContentManager::PackSourceLink::disconnect() {
    source.reset();
    const std::map<std::uint64_t, std::function<void()>> abandoned = std::exchange(waiting, {});
    for (const auto& [request, abandon] : abandoned) {
        abandon();
    }
}

core::Connection ContentManager::addPackSource(std::shared_ptr<PackSource> source, core::Lifetime owner) {
    std::erase_if(packSources, [](const std::shared_ptr<PackSourceLink>& link) { return !link->isConnected(); });
    const std::shared_ptr<PackSourceLink>& link = packSources.emplace_back(std::make_shared<PackSourceLink>(std::move(source), owner));

    // The end of the owner answers the packs that its source still delivers, as its connection does.
    // clang-format off
    link->ending = core::ScopedConnection(owner.onEnd([leaving = std::weak_ptr(link)] {
        if (const std::shared_ptr<PackSourceLink> held = leaving.lock()) {
            held->disconnect();
        }
    }));
    // clang-format on
    return core::Connection(link);
}

bool ContentManager::hasServer() const noexcept {
    return settings.updates.has_value() || !release->getRemoteAddress().empty();
}

std::string ContentManager::locate(const ShardReference& pack) const {
    // clang-format off
    const auto ships = [&pack](const ReleasePackage::Content& domain) {
        const std::vector<ShardReference>& shipped = domain.manifest->getEnvelope().shards;
        return std::ranges::find(shipped, pack) != shipped.end();
    };
    // clang-format on
    if (!release->getRemoteAddress().empty() && (ships(*release->getBundledContent()) || ships(*release->getApp()))) {
        return release->getRemoteAddress() + pack.getFileName();
    }

    return updater->locate(pack);
}

void ContentManager::fail(const Error& failure) {
    status = Status::Failed;
    error = failure;

    // The update screen tells the person what they can do, and the log what happened.
    if (holdingStart) {
        core::Log::warning("The content that the app needs to start did not come: {}", failure.what());
    }

    if (holdingStart || lostWanted) {
        static_cast<void>(planRetry(failure));
    }
}

bool ContentManager::planRetry(const Error& failure) {
    if (!hasServer() || !failure.isRetryable() || failure.getCode() == Error::Code::Cancelled) {
        return false;
    }

    if (retryAt) {
        return true;
    }

    const std::uint64_t records = downloader->getStatistics().storedRecords;
    if (std::exchange(retryRecords, records) != records) {
        retryPause = kFirstPause;
    }

    const double pause = retryPause * (1.0 - kPauseJitter * static_cast<double>(random.nextFloat()));
    retryPause = std::min(retryPause * 2.0, kLongestPause);
    retryAt = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(pause));
    engine.getFrames().requestFrameAfter(lifetime.getLifetime(), pause);
    return true;
}

// The download of an update goes on after a check that ran beside it ended.
void ContentManager::settle() {
    if (!installs.empty()) {
        status = Status::Downloading;
        return;
    }

    status = readyUpdate ? Status::Ready : Status::Idle;
}

void ContentManager::start(Transport& network) {
    // Development plays the folder of the app, which holds the group manifest of the rules.
    if (!release) {
        settings.expandGroups(engine.getPackage());
        return;
    }

    language = engine.getGraphics().getGpu().getLanguage();
    if (release->getStore()) {
        downloader = std::make_unique<Downloader>(engine.getJobs(), network, release->getStore());
        updater = std::make_unique<Updater>(release, engine.getJobs(), network, *downloader, settings, language);
    }

    if (downloader && hasServer()) {
        restorer = std::make_unique<ContentRestorer>(engine.getJobs(), *downloader, release->getLostChunks(), [this](const ShardReference& pack) { return locate(pack); }, [this](const Error& failure) { static_cast<void>(planRetry(failure)); });
    }

    // The app hears of a fall back once it runs, so the listeners that its main module adds receive it.
    if (const std::optional<ReleasePackage::Recovery> recovery = release->takeRecovery()) {
        // clang-format off
        recoveryReport = core::ScopedConnection(engine.getEvents().on<core::Engine::AppStarted>([this, manifest = recovery->failed.toHex(), reason = recovery->reason](const core::Engine::AppStarted&, core::EventBus::Event&) {
            engine.getEvents().emit(ContentRecovered{.manifest = manifest, .reason = reason});
        }, {.once = true}));
        // clang-format on
    }

    // A release without a store downloads nothing, so the group manifest of its rules must be on the device.
    if (!downloader) {
        settings.expandGroups(engine.getPackage());
        return;
    }

    listen();
    startHold = std::make_shared<core::LifetimeSource>();
    engine.getStartHolds().hold({.owner = startHold->getLifetime(), .seconds = 0.0, .reason = "the content that the app needs to start"});
    holdingStart = true;
    bringRequired();
}

void ContentManager::listen() {
    core::EventBus& events = engine.getEvents();
    listeners.emplace_back(events.on<core::Engine::NetworkOnline>([this](const core::Engine::NetworkOnline&, core::EventBus::Event&) { resumeFailed(); }));
    listeners.emplace_back(events.on<core::Engine::AppBackground>([this](const core::Engine::AppBackground&, core::EventBus::Event&) { pauseBackground(); }));
    listeners.emplace_back(events.on<core::Engine::AppActive>([this](const core::Engine::AppActive&, core::EventBus::Event&) { resumeBackground(); }));
}

void ContentManager::resumeFailed() {
    retryAt.reset();
    if (holdingStart) {
        if (status == Status::Failed && error && error->isRetryable()) {
            bringRequired();
        }

        return;
    }

    if (lostWanted) {
        bringBackLost();
    }

    if (restorer) {
        restorer->resume();
    }

    if (prefetchWanted && !prefetching && !inBackground) {
        prefetchRules();
    }

    if (checkAgain) {
        startCheck();
    }
}

void ContentManager::pauseBackground() {
    inBackground = true;

    if (prefetchRequest != 0) {
        downloader->cancel(std::exchange(prefetchRequest, 0));
    }
}

void ContentManager::resumeBackground() {
    inBackground = false;
    bringBackLost();
    if (restorer) {
        restorer->resume();
    }

    if (prefetchWanted && !prefetching) {
        prefetchRules();
    }
}

void ContentManager::bringBackLost() {
    if (!downloader || holdingStart) {
        return;
    }

    const std::shared_ptr<const ReleasePackage::Content> content = release->getContent();
    // clang-format off
    engine.getJobs().run([store = release->getStore(), content, wanted = lostWanted, chunks = Updater::getChunks(*content->catalog, Delivery::Required, settings, language)] {
        const std::size_t lost = store->forgetLostRecords();
        return std::pair(lost, lost > 0 || wanted ? Downloader::findMissing(*content->shards, chunks) : std::vector<Catalog::Chunk>{});
    }, [this, owner = lifetime.getLifetime(), content, wanted = lostWanted](core::Result<std::pair<std::size_t, std::vector<Catalog::Chunk>>> found) {
        if (owner.isEnded() || !found.isOk() || (found.getValue().first == 0 && !wanted)) {
            return;
        }

        if (found.getValue().first > 0) {
            core::Log::warning("The device removed {} downloaded records of the content while the app was in the background, so the content it needs comes down again.", found.getValue().first);

            if (!prefetching && !inBackground) {
                prefetchRules();
            }
        }

        // The prefetch, a read or the app may have brought back what the device removed.
        if (found.getValue().second.empty()) {
            finishBringingBack({});
            return;
        }

        downloader->fetch(content->shards, found.getValue().second, [this](const ShardReference& pack) { return locate(pack); }, {
            .onProgress = {},
            .onComplete = [this, owner](const core::Result<void, Error>& result) {
                if (!owner.isEnded()) {
                    finishBringingBack(result);
                }
            },
        }, Downloader::Priority::Foreground, Downloader::Use::Read);
    });
    // clang-format on
}

void ContentManager::finishBringingBack(const core::Result<void, Error>& brought) {
    const bool failedBefore = std::exchange(lostWanted, !brought.isOk());
    if (!brought.isOk()) {
        fail(brought.getFailure());
        return;
    }

    if (failedBefore && status == Status::Failed) {
        settle();
        error.reset();
    }
}

std::optional<Error> ContentManager::checkRoom(std::uint64_t downloadBytes, std::uint64_t records, std::uint64_t available) const {
    const std::uint64_t required = Updater::getRequiredSpace(downloadBytes, records);
    if (required <= available) {
        return std::nullopt;
    }

    return Error(Error::Code::DiskFull, std::format("The content needs {} bytes of room on the device and {} are free. Free some room and try again.", required, available), {.requiredBytes = required, .availableBytes = available});
}

void ContentManager::bringBeforeStart(std::vector<std::string> paths, std::function<void()> ready, core::Lifetime owner) {
    ready = owner.guard(std::move(ready));
    for (const std::string& path : paths) {
        if (!engine.getAssets().exists(path)) {
            throw std::invalid_argument("The asset \"" + path + "\" does not exist.");
        }
    }

    if (std::ranges::all_of(paths, [this](const std::string& path) { return isLocal(path); })) {
        ready();
        return;
    }

    if (holdingStart) {
        startFiles.push_back({.paths = std::move(paths), .ready = std::move(ready)});
        return;
    }

    // Without a start that waits for required files, as in development, the start holds for these files alone.
    // clang-format off
    auto hold = std::make_shared<core::LifetimeSource>();
    engine.getStartHolds().hold({.owner = hold->getLifetime(), .seconds = 0.0, .reason = "the files that the app needs to start"});
    acquire(paths, {}, [this, hold = std::move(hold), ready = std::move(ready)](const core::Result<void, Error>& result) mutable {
        if (!result.isOk()) {
            const core::Engine::PhaseScope scope(engine, core::Engine::Phase::Lifecycle);
            engine.reportError(result.getFailure());
            return;
        }

        static_cast<void>(runStartStep(ready));
        hold.reset();
    }, lifetime.getLifetime());
    // clang-format on
}

bool ContentManager::runStartStep(const std::function<void()>& step) {
    const core::Engine::PhaseScope scope(engine, core::Engine::Phase::Lifecycle);
    try {
        step();
    } catch (const std::exception& failure) {
        engine.reportError(failure);
        return false;
    }

    return true;
}

void ContentManager::bringRequired() {
    status = Status::Downloading;
    error.reset();
    progress = {};

    // The rules that name preload groups tell which files belong to packs only once the group manifest is read, which a release may not hold on the device yet, as on a web page.
    if (settings.hasGroupRules()) {
        bringGroupManifest();
        return;
    }

    // Finding what the device lacks opens the shard files it looks into, so it runs away from the frame thread.
    // clang-format off
    engine.getJobs().run([held = std::shared_ptr<const ReleasePackage>(release), rules = settings, device = language] {
        return std::pair(findRequired(*held, rules, device), held->getStore()->getAvailableSpace());
    }, [this, owner = lifetime.getLifetime()](core::Result<std::pair<std::vector<Lacking>, std::uint64_t>> found) {
        if (owner.isEnded()) {
            return;
        }

        if (!found.isOk()) {
            fail(Error(Error::Code::CacheCorrupt, found.getFailure().message));
            return;
        }

        const auto& [lacking, available] = found.getValue();
        if (lacking.empty()) {
            bringStartFiles();
            return;
        }

        if (!hasServer()) {
            fail(Error(Error::Code::StoreAssetUnavailable, "The content that the app needs to start is not on the device, and the app names no server to download it from. Install the app again."));
            return;
        }

        std::uint64_t downloadBytes = 0;
        std::uint64_t records = 0;
        for (const Lacking& domain : lacking) {
            downloadBytes += Downloader::measure(domain.chunks, *release->getStore());
            records += domain.chunks.size();
        }

        if (const std::optional<Error> room = checkRoom(downloadBytes, records, available)) {
            fail(*room);
            return;
        }

        progress = {.totalBytes = downloadBytes};
        fetchRequired(lacking, 0);
    });
    // clang-format on
}

std::vector<ContentManager::Lacking> ContentManager::findRequired(const ReleasePackage& package, const core::AppConfig::Content& rules, gpu::Language device) {
    std::vector<Lacking> lacking;
    for (const std::shared_ptr<const ReleasePackage::Content>& domain : {package.getApp(), package.getContent()}) {
        std::vector<Catalog::Chunk> missing = Downloader::findMissing(*domain->shards, Updater::getChunks(*domain->catalog, Delivery::Required, rules, device));
        if (!missing.empty()) {
            lacking.push_back({.shards = domain->shards, .chunks = std::move(missing)});
        }
    }

    return lacking;
}

// The domains come one after the other, and the progress counts both.
void ContentManager::fetchRequired(std::vector<Lacking> lacking, std::size_t index) {
    if (index == lacking.size()) {
        finishRequired({});
        return;
    }

    const std::shared_ptr<const ShardSet> shards = lacking[index].shards;
    const std::vector<Catalog::Chunk> chunks = lacking[index].chunks;
    // clang-format off
    downloader->fetch(shards, chunks, [this](const ShardReference& pack) { return locate(pack); }, {
        .onProgress = [this, before = progress.receivedBytes](const Downloader::Progress& received) { progress.receivedBytes = std::min(progress.totalBytes, before + received.receivedBytes); },
        .onComplete = [this, owner = lifetime.getLifetime(), lacking = std::move(lacking), index](const core::Result<void, Error>& result) mutable {
            if (owner.isEnded()) {
                return;
            }

            if (result.isOk()) {
                fetchRequired(std::move(lacking), index + 1);
                return;
            }

            finishRequired(result);
        },
    }, Downloader::Priority::Foreground, Downloader::Use::Read);
    // clang-format on
}

void ContentManager::finishRequired(const core::Result<void, Error>& brought) {
    if (brought.isOk()) {
        bringStartFiles();
        return;
    }

    // Downloaded content that cannot come back in full never keeps the app from starting while the content it ships with can play.
    if (release->getContent() != release->getBundledContent()) {
        core::Log::warning("The content of the app could not be brought back, so it plays the content it ships with: {}", brought.getFailure().what());
        release->mount(release->getBundledContent());
        bringRequired();
        return;
    }

    fail(brought.getFailure());
}

void ContentManager::bringGroupManifest() {
    if (isLocal(settings.groups)) {
        if (runStartStep([this] { settings.expandGroups(engine.getPackage()); })) {
            bringRequired();
        }

        return;
    }

    // clang-format off
    bringAssets({settings.groups}, [this](const Progress& received) { progress = received; }, [this, owner = lifetime.getLifetime()](const core::Result<void, Error>& result) {
        if (owner.isEnded()) {
            return;
        }

        if (!result.isOk()) {
            fail(result.getFailure());
            return;
        }

        bringGroupManifest();
    }, true);
    // clang-format on
}

// The files that the engine reads before the app starts come down after the required files, which usually hold them already, and are read before the start ends.
void ContentManager::bringStartFiles() {
    std::vector<std::string> wanted;
    for (const StartFiles& files : startFiles) {
        std::ranges::copy_if(files.paths, std::back_inserter(wanted), [this](const std::string& path) { return !isLocal(path); });
    }

    if (!wanted.empty()) {
        // clang-format off
        bringAssets(wanted, [this](const Progress& received) { progress = received; }, [this, owner = lifetime.getLifetime()](const core::Result<void, Error>& result) {
            if (owner.isEnded()) {
                return;
            }

            if (!result.isOk()) {
                fail(result.getFailure());
                return;
            }

            bringStartFiles();
        }, true);
        // clang-format on
        return;
    }

    const std::vector<StartFiles> arrived = std::exchange(startFiles, {});
    for (const StartFiles& files : arrived) {
        if (!runStartStep(files.ready)) {
            return;
        }
    }

    finishStart();
}

void ContentManager::finishStart() {
    holdingStart = false;
    settle();
    startHold.reset();

    // The required content stays readable for the whole run, which matters where the store reads records in from elsewhere, as on the web.
    std::vector<Digest> required;
    for (const std::shared_ptr<const ReleasePackage::Content>& domain : {release->getApp(), release->getContent()}) {
        for (const Catalog::Chunk& chunk : Updater::getChunks(*domain->catalog, Delivery::Required, settings, language)) {
            required.push_back(chunk.storedId);
        }
    }

    release->getStore()->pin(required);

    // The store forgets what no retained content uses before anything new arrives, and the background work begins after that.
    // clang-format off
    updater->collect([this, owner = lifetime.getLifetime()](const core::Result<Updater::Collection, Error>& collected) {
        if (owner.isEnded()) {
            return;
        }

        if (!collected.isOk()) {
            core::Log::warning("The content store could not drop what the app no longer uses: {}", collected.getFailure().what());
        }

        if (!hasServer()) {
            return;
        }

        prefetchRules();

        if (settings.updates && settings.updates->enabled) {
            startCheck();
        }
    });
    // clang-format on
}

void ContentManager::prefetchRules() {
    prefetchWanted = true;
    prefetching = true;
    const std::shared_ptr<const ReleasePackage::Content> content = release->getContent();
    // clang-format off
    engine.getJobs().run([content, rules = settings, device = language, store = release->getStore()] {
        return std::pair(Downloader::findMissing(*content->shards, Updater::getChunks(*content->catalog, Delivery::Prefetch, rules, device)), store->getAvailableSpace());
    }, [this, owner = lifetime.getLifetime(), content](core::Result<std::pair<std::vector<Catalog::Chunk>, std::uint64_t>> found) {
        if (owner.isEnded()) {
            return;
        }

        prefetching = false;

        if (!found.isOk() || found.getValue().first.empty()) {
            prefetchWanted = false;
            return;
        }

        // The app went to the background meanwhile, and the prefetch begins once it is active again.
        if (inBackground) {
            return;
        }

        const std::vector<Catalog::Chunk>& missing = found.getValue().first;
        if (const std::optional<Error> lacking = checkRoom(Downloader::measure(missing, *release->getStore()), missing.size(), found.getValue().second)) {
            core::Log::warning("The prefetched content does not download, and it downloads when the app asks for it: {}", lacking->what());
            prefetchWanted = false;
            return;
        }

        prefetching = true;
        prefetchRequest = downloader->fetch(content->shards, missing, [this](const ShardReference& pack) { return locate(pack); }, {
            .onComplete = [this, owner](const core::Result<void, Error>& result) {
                if (owner.isEnded()) {
                    return;
                }

                prefetching = false;
                prefetchRequest = 0;

                if (!result.isOk() && result.getFailure().getCode() == Error::Code::Cancelled) {
                    if (!inBackground) {
                        prefetchRules();
                    }

                    return;
                }

                if (!result.isOk()) {
                    core::Log::warning("The prefetched content stopped downloading, and it goes on after a pause, when the network comes back or when the app asks for it: {}", result.getFailure().what());
                    static_cast<void>(planRetry(result.getFailure()));
                    return;
                }

                prefetchWanted = false;
            },
        }, Downloader::Priority::Background);
    });
    // clang-format on
}

void ContentManager::stop() {
    restorer.reset();
    updater.reset();
    downloader.reset();
}

void ContentManager::startCheck() {
    // A check or an install that the manager starts by itself starts again when the network comes back after it failed for want of it, and stays stopped once the app cancelled it.
    // clang-format off
    check([this](const core::Result<std::optional<Update>, Error>& found) {
        if (!found.isOk()) {
            checkAgain = planRetry(found.getFailure());
            return;
        }

        if (!found.getValue()) {
            return;
        }

        // An update plays from the next start, which finds nothing of it where the store ends with this run.
        if (!release->getStore()->isPersistent()) {
            core::Log::info("Newer content is available and does not download by itself, since this device keeps no downloaded content for the next start of the app. The app can download it and apply it while it runs.");
            return;
        }

        download({}, [this](const core::Result<void, Error>& installed) {
            if (!installed.isOk()) {
                checkAgain = planRetry(installed.getFailure());
            }
        }, lifetime.getLifetime());
    });
    // clang-format on
}

void ContentManager::acquire(const std::vector<std::string>& paths, ProgressCallback onProgress, Completion done, core::Lifetime owner) {
    bringAssets(paths, owner.guard(std::move(onProgress)), owner.guard(std::move(done)), true);
}

void ContentManager::prefetch(const std::vector<std::string>& paths, ProgressCallback onProgress, Completion done, core::Lifetime owner) {
    bringAssets(paths, owner.guard(std::move(onProgress)), owner.guard(std::move(done)), false);
}

void ContentManager::bringAssets(const std::vector<std::string>& paths, ProgressCallback onProgress, Completion done, bool readIn) {
    std::vector<std::string> wanted;
    for (const std::string& path : paths) {
        if (!engine.getAssets().exists(path)) {
            throw std::invalid_argument("The asset \"" + path + "\" does not exist.");
        }

        if (!isLocal(path)) {
            wanted.push_back(engine.getAssets().locate(path));
        }
    }

    // Development has no downloads, and what it brings is there in the next frame, as fast content arrives in a release.
    if (!release || wanted.empty()) {
        // clang-format off
        engine.getJobs().postToFrame([this, owner = lifetime.getLifetime(), wanted, onProgress = std::move(onProgress), done = std::move(done)] {
            if (owner.isEnded()) {
                return;
            }

            broughtInDevelopment.insert(wanted.begin(), wanted.end());

            if (onProgress) {
                onProgress({.receivedBytes = 1, .totalBytes = 1});
            }

            done({});
        });
        // clang-format on
        return;
    }

    // The assets of packs come from the sources of packs first, and what they leave out from the server.
    std::vector<std::string> packs;
    for (const std::string& path : wanted) {
        const std::string pack(settings.getPack(path));
        if (!pack.empty() && std::ranges::find(packs, pack) == packs.end()) {
            packs.push_back(pack);
        }
    }

    std::erase_if(packSources, [](const std::shared_ptr<PackSourceLink>& link) { return !link->isConnected(); });

    if (packs.empty() || packSources.empty()) {
        fetchFromServer(std::move(wanted), std::move(onProgress), std::move(done), readIn);
        return;
    }

    // clang-format off
    deliverPacks(std::move(packs), 0, std::make_shared<const PackSources>(packSources), onProgress, [this, wanted = std::move(wanted), onProgress, done = std::move(done), readIn](core::Result<void, Error> delivered) mutable {
        if (!delivered.isOk()) {
            done(std::move(delivered));
            return;
        }

        std::erase_if(wanted, [this](const std::string& path) { return isLocal(path); });

        if (wanted.empty()) {
            done({});
            return;
        }

        fetchFromServer(std::move(wanted), std::move(onProgress), std::move(done), readIn);
    });
    // clang-format on
}

void ContentManager::deliverPacks(std::vector<std::string> packs, std::size_t index, std::shared_ptr<const PackSources> sources, ProgressCallback onProgress, Completion done) {
    if (index == packs.size()) {
        done({});
        return;
    }

    std::string pack = packs[index];
    // clang-format off
    askSource(std::move(pack), sources, 0, onProgress, [this, packs = std::move(packs), index, sources, onProgress, done = std::move(done)](core::Result<void, Error> delivered) mutable {
        if (!delivered.isOk()) {
            done(std::move(delivered));
            return;
        }

        deliverPacks(std::move(packs), index + 1, std::move(sources), std::move(onProgress), std::move(done));
    });
    // clang-format on
}

void ContentManager::askSource(std::string pack, std::shared_ptr<const PackSources> sources, std::size_t index, ProgressCallback onProgress, Completion done) {
    while (index < sources->size() && (!(*sources)[index]->isConnected() || (*sources)[index]->isBlocked())) {
        ++index;
    }

    if (index == sources->size()) {
        done({});
        return;
    }

    // The source stays alive through its call, also when its answer removes it.
    const std::shared_ptr<PackSourceLink>& link = (*sources)[index];
    const std::shared_ptr<PackSource> source = link->source;
    const std::uint64_t request = ++packRequests;

    // The source answers once, and a source that its connection removes first answers that it does not deliver the pack, in the next frame.
    // clang-format off
    auto answer = std::make_shared<PackSource::Delivery>();
    *answer = [this, owner = lifetime.getLifetime(), held = std::weak_ptr(link), request, pack, sources, index, onProgress, done = std::move(done)](const core::Result<std::optional<std::filesystem::path>, Error>& folder) mutable {
        const std::shared_ptr<PackSourceLink> asked = held.lock();

        if (owner.isEnded() || !done) {
            return;
        }

        Completion finish = std::exchange(done, nullptr);

        if (asked) {
            asked->waiting.erase(request);
        }

        if (!folder.isOk()) {
            finish(folder.getFailure());
            return;
        }

        if (!folder.getValue()) {
            askSource(std::move(pack), std::move(sources), index + 1, std::move(onProgress), std::move(finish));
            return;
        }

        try {
            addPackFolder(*folder.getValue());
        } catch (const std::runtime_error&) {
            finish(Error(Error::Code::StoreAssetUnavailable, "The source of packs delivered the pack \"" + pack + "\" into \"" + folder.getValue()->generic_string() + "\", which is no folder."));
            return;
        }

        finish({});
    };
    link->waiting.emplace(request, [&jobs = engine.getJobs(), owner = lifetime.getLifetime(), answer] {
        jobs.postToFrame([owner, answer] {
            if (!owner.isEnded()) {
                (*answer)(std::optional<std::filesystem::path>());
            }
        });
    });
    source->acquire(pack, [owner = lifetime.getLifetime(), onProgress](const PackSource::Progress& received) {
        if (!owner.isEnded() && onProgress) {
            onProgress({.receivedBytes = received.receivedBytes, .totalBytes = received.totalBytes});
        }
    }, [answer](core::Result<std::optional<std::filesystem::path>, Error> folder) {
        (*answer)(std::move(folder));
    });
    // clang-format on
}

void ContentManager::fetchFromServer(std::vector<std::string> wanted, ProgressCallback onProgress, Completion done, bool readIn) {
    if (!downloader || !hasServer()) {
        const std::string& path = wanted.front();
        const std::string pack(settings.getPack(path));
        std::string message = pack.empty() ? "The asset \"" + path + "\" is not on the device, and the app names no server to download it from." : "The asset \"" + path + "\" of the pack \"" + pack + "\" is not on the device, no source of packs delivered the pack, and the app names no server to download it from.";
        // clang-format off
        engine.getJobs().postToFrame([message = std::move(message), done = std::move(done)] {
            done(Error(Error::Code::StoreAssetUnavailable, message));
        });
        // clang-format on
        return;
    }

    std::vector<Catalog::Chunk> chunks;
    const std::shared_ptr<const ReleasePackage::Content> content = release->getContent();
    for (const std::string& path : wanted) {
        const Catalog::File file = content->catalog->getFile(*content->catalog->findFile(toPackagePath(path)));
        for (std::uint64_t part = file.firstPart; part < file.firstPart + file.partCount; ++part) {
            const Catalog::Chunk chunk = content->catalog->getChunk(content->catalog->getPart(part).chunk);
            if (chunk.isFor(language)) {
                chunks.push_back(chunk);
            }
        }
    }

    // clang-format off
    engine.getJobs().run([content, chunks = std::move(chunks), store = release->getStore()] {
        return std::pair(Downloader::findMissing(*content->shards, chunks), store->getAvailableSpace());
    }, [this, owner = lifetime.getLifetime(), content, onProgress = std::move(onProgress), done = std::move(done), readIn](core::Result<std::pair<std::vector<Catalog::Chunk>, std::uint64_t>> found) mutable {
        if (owner.isEnded()) {
            return;
        }

        if (!found.isOk()) {
            done(Error(Error::Code::CacheCorrupt, found.getFailure().message));
            return;
        }

        const std::vector<Catalog::Chunk>& missing = found.getValue().first;
        if (std::optional<Error> lacking = missing.empty() ? std::nullopt : checkRoom(Downloader::measure(missing, *release->getStore()), missing.size(), found.getValue().second)) {
            done(std::move(*lacking));
            return;
        }

        downloader->fetch(content->shards, missing, [this](const ShardReference& pack) { return locate(pack); }, {
            .onProgress = [onProgress = std::move(onProgress)](const Downloader::Progress& received) {
                if (onProgress) {
                    onProgress({.receivedBytes = received.receivedBytes, .totalBytes = received.totalBytes});
                }
            },
            .onComplete = [this, owner, done = std::move(done)](core::Result<void, Error> result) {
                if (!owner.isEnded() && result.isOk() && restorer) {
                    restorer->resume();
                }

                done(std::move(result));
            },
        }, Downloader::Priority::Foreground, readIn ? Downloader::Use::Read : Downloader::Use::Keep);
    });
    // clang-format on
}

void ContentManager::check(std::function<void(core::Result<std::optional<Update>, Error> update)> done, core::Lifetime owner) {
    if (!release) {
        throw std::logic_error("The app plays its folder in development, which has no updates. Build it in the Release configuration to check for updates.");
    }

    if (!settings.updates) {
        throw std::logic_error("The app names no content server, so it has no updates. Name one in \"content.updates\" of \"haylen.json\".");
    }

    if (!updater) {
        throw std::runtime_error("The content store of the app could not be opened on this device, so it has no updates. The log of the app tells why.");
    }

    // This check stands in for the one that failed before.
    checkAgain = false;

    // The status tells of the content that the start waits for, which the person sees and tries again, and of an update that comes down before a check beside them.
    if (!holdingStart && installs.empty()) {
        status = Status::Checking;
        error.reset();
    }

    // clang-format off
    updater->check([this, manager = lifetime.getLifetime(), done = owner.guard(std::move(done))](const core::Result<std::optional<UpdateOffer>, Error>& found) {
        if (manager.isEnded()) {
            return;
        }

        if (!found.isOk()) {
            const Error& failure = found.getFailure();
            if (!holdingStart && installs.empty()) {
                fail(failure);
            }

            engine.getEvents().emit(ContentUpdateFailed{.code = failure.getCode(), .message = failure.what()});
            done(failure);
            return;
        }

        if (!holdingStart) {
            settle();
        }

        // A check that read the channel before an install ended may still find the update that is ready by now.
        const bool ready = readyUpdate && found.getValue() && found.getValue()->generation <= readyUpdate->generation;
        if (!found.getValue() || ready) {
            offer.reset();
            done(std::optional<Update>());
            return;
        }

        offer = std::make_shared<const UpdateOffer>(*found.getValue());
        engine.getEvents().emit(ContentUpdateAvailable{.generation = offer->generation, .downloadBytes = offer->downloadBytes});
        done(getUpdate());
    });
    // clang-format on
}

void ContentManager::download(ProgressCallback onProgress, Completion done, core::Lifetime owner) {
    onProgress = owner.guard(std::move(onProgress));
    done = owner.guard(std::move(done));
    if (offer) {
        installOffer(std::move(onProgress), std::move(done));
        return;
    }

    // clang-format off
    check([this, onProgress = std::move(onProgress), done = std::move(done)](const core::Result<std::optional<Update>, Error>& found) mutable {
        if (!found.isOk() || !found.getValue()) {
            done(found.isOk() ? core::Result<void, Error>() : core::Result<void, Error>(found.getFailure()));
            return;
        }

        installOffer(std::move(onProgress), std::move(done));
    });
    // clang-format on
}

void ContentManager::installOffer(ProgressCallback onProgress, Completion done) {
    const Digest update = offer->content->manifest->getId();
    const auto running = std::ranges::find_if(installs, [&update](const std::shared_ptr<Install>& install) { return !install->cancelled && install->offer->content->manifest->getId() == update; });
    if (running != installs.end()) {
        (*running)->progress.push_back(std::move(onProgress));
        (*running)->done.push_back(std::move(done));
        return;
    }

    const std::shared_ptr<Install>& install = installs.emplace_back(std::make_shared<Install>(Install{.offer = offer, .progress = {std::move(onProgress)}, .done = {std::move(done)}}));
    if (!holdingStart) {
        status = Status::Downloading;
        error.reset();
        progress = {.totalBytes = offer->downloadBytes};
    }

    // clang-format off
    updater->install(*offer, [this, install](const Downloader::Progress& downloaded) {
        const Progress received{.receivedBytes = downloaded.receivedBytes, .totalBytes = downloaded.totalBytes};
        if (!holdingStart) {
            progress = received;
        }

        // A callback may ask for the same update again, whose callback then hears the next progress.
        const std::vector<ProgressCallback> reports = install->progress;
        for (const ProgressCallback& report : reports) {
            if (report) {
                report(received);
            }
        }
    }, [this, owner = lifetime.getLifetime(), install](const core::Result<void, Error>& installed) {
        if (!owner.isEnded()) {
            finishInstall(*install, installed);
        }
    });
    // clang-format on
}

void ContentManager::finishInstall(Install& install, const core::Result<void, Error>& installed) {
    std::erase_if(installs, [&install](const std::shared_ptr<Install>& running) { return running.get() == &install; });
    const std::vector<Completion> waiting = std::exchange(install.done, {});
    if (!installed.isOk()) {
        const Error& failure = installed.getFailure();
        if (!holdingStart) {
            fail(failure);
        }

        engine.getEvents().emit(ContentUpdateFailed{.code = failure.getCode(), .message = failure.what()});
    } else {
        readyUpdate = install.offer;
        if (!holdingStart) {
            status = Status::Ready;
        }

        // Newer content that a check found while this update came down stays the one to install.
        if (offer && offer->generation <= readyUpdate->generation) {
            offer.reset();
        }

        engine.getEvents().emit(ContentUpdateReady{.generation = readyUpdate->generation});
    }

    core::FailureList failures;
    for (const Completion& done : waiting) {
        failures.attempt([&] { done(installed); });
    }

    failures.raise();
}

void ContentManager::apply() {
    if (!readyUpdate) {
        throw std::logic_error("No content update is ready to apply. Download one first.");
    }

    release->mount(readyUpdate->content);
    engine.requestRestart();
}

void ContentManager::cancel() {
    checkAgain = false;
    for (const std::shared_ptr<Install>& install : installs) {
        install->cancelled = true;
    }

    if (updater) {
        updater->cancel();
    }
}

void ContentManager::retry() {
    if (holdingStart && status == Status::Failed) {
        bringRequired();
    }
}

void ContentManager::update() {
    const auto now = std::chrono::steady_clock::now();
    if (release && surveyWanted && !surveying && now - surveyed >= kSurveyInterval) {
        startSurvey();
    }

    if (!downloader) {
        return;
    }

    downloader->update();

    if (retryAt && now >= *retryAt && !inBackground) {
        resumeFailed();
    }

    if (now - rateSampled >= kRateInterval) {
        const std::uint64_t downloaded = downloader->getStatistics().downloadedBytes;
        downloadRate = static_cast<double>(downloaded - rateBytes) / std::chrono::duration<double>(now - rateSampled).count();
        rateBytes = downloaded;
        rateSampled = now;
    }
}

void ContentManager::startSurvey() {
    surveyWanted = false;
    surveying = true;
    // clang-format off
    engine.getJobs().run([release = std::shared_ptr<const ReleasePackage>(release), content = release->getContent(), rules = settings, device = language] {
        const std::vector<bool> contentShards = release->findInstalledShards(*content);
        const std::vector<bool> appShards = release->findInstalledShards(*release->getApp());
        const LocalStore* store = release->getStore().get();
        const auto isLocal = [&contentShards, store](const Catalog::Chunk& chunk) { return contentShards[chunk.shard] || (store != nullptr && store->contains(chunk.storedId)); };
        Survey counted;
        counted.installedShards = static_cast<std::uint64_t>(std::ranges::count(contentShards, true) + std::ranges::count(appShards, true));
        counted.remoteShards = contentShards.size() + appShards.size() - counted.installedShards;
        for (std::uint64_t index = 0; index < content->catalog->getChunkCount(); ++index) {
            const Catalog::Chunk chunk = content->catalog->getChunk(index);
            counted.missingChunks += !chunk.isFor(device) || isLocal(chunk) ? 0U : 1U;
        }

        for (const Catalog::Chunk& chunk : Updater::getChunks(*content->catalog, Delivery::Prefetch, rules, device)) {
            counted.pendingPrefetch += isLocal(chunk) ? 0U : 1U;
        }

        return counted;
    }, [this, owner = lifetime.getLifetime()](core::Result<Survey> counted) {
        if (owner.isEnded()) {
            return;
        }

        surveying = false;
        surveyed = std::chrono::steady_clock::now();

        if (counted.isOk()) {
            survey = counted.getValue();
        }
    });
    // clang-format on
}

ContentManager::Statistics ContentManager::getStatistics() const {
    surveyWanted = true;
    Statistics statistics{.generation = getGeneration(), .installedShards = survey.installedShards, .remoteShards = survey.remoteShards, .missingChunks = survey.missingChunks, .pendingPrefetch = survey.pendingPrefetch};
    if (release) {
        const std::shared_ptr<const ReleasePackage::Content> content = release->getContent();
        statistics.catalogFiles = content->catalog->getFileCount();
        for (const ShardSet* shards : {release->getApp()->shards.get(), content->shards.get()}) {
            const ShardSet::Reads reads = shards->getReads();
            statistics.openShards += reads.openShards;
            statistics.decodedChunks += reads.decodedChunks;
            statistics.decodedBytes += reads.decodedBytes;
            statistics.decodeTime += static_cast<double>(reads.decodeNanoseconds) / 1.0e9;
            statistics.activeReads += reads.activeReads;
        }
    }

    if (downloader) {
        const LocalStore::Statistics stored = release->getStore()->getStatistics();
        statistics.storedRecords = stored.records;
        statistics.storedBytes = stored.segmentBytes;
        statistics.downloadedBytes = downloader->getStatistics().downloadedBytes;
        statistics.requests = downloader->getStatistics().requests;
        statistics.resumedRecords = downloader->getStatistics().resumedRecords;
        statistics.pendingDownloads = downloader->isIdle() ? 0 : 1;
        statistics.wantedRecords = downloader->getWantedRecords();
        statistics.activeTransfers = downloader->getActiveTransfers();
        statistics.downloadRate = downloadRate;
        statistics.reusedBytes = offer ? offer->reusedBytes : 0;
    }

    return statistics;
}

} // namespace haylen::content
