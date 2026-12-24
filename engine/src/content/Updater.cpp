#include "content/Updater.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <unordered_set>
#include <utility>

#include "content/PublicationLayout.hpp"
#include "content/format/ChannelDescriptor.hpp"
#include "content/format/ChunkRecord.hpp"
#include "content/format/StoreEntry.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::content {

Updater::Updater(std::shared_ptr<ReleasePackage> releasePackage, core::JobSystem& jobSystem, Transport& contentTransport, Downloader& recordDownloader, const core::AppConfig::Content& contentSettings) : release(std::move(releasePackage)), jobs(jobSystem), transport(contentTransport), downloader(recordDownloader), settings(contentSettings) {
    if (settings.updates) {
        baseUrl = settings.updates->baseUrl;
        channel = settings.updates->channel;
    }
}

Updater::~Updater() {
    stopping->store(true);
    lifetime.end();

    cancelDownloads();
}

std::string Updater::locate(const ShardReference& pack) const {
    return baseUrl + PublicationLayout::getPackPath(pack);
}

std::vector<Catalog::Chunk> Updater::getChunks(const Catalog& catalog, Delivery delivery, const core::AppConfig::Content& rules) {
    std::vector<Catalog::Chunk> chunks;
    std::unordered_set<std::uint64_t> listed;
    for (std::uint64_t index = 0; index < catalog.getFileCount(); ++index) {
        const Catalog::File file = catalog.getFile(index);
        if (file.delivery != delivery || isPacked(file.path, rules)) {
            continue;
        }

        for (std::uint64_t part = file.firstPart; part < file.firstPart + file.partCount; ++part) {
            const std::uint64_t chunk = catalog.getPart(part).chunk;
            if (listed.insert(chunk).second) {
                chunks.push_back(catalog.getChunk(chunk));
            }
        }
    }

    return chunks;
}

bool Updater::isPacked(std::string_view path, const core::AppConfig::Content& rules) {
    const std::string asset = io::Path::findAsset(path);
    return !asset.empty() && !rules.getPack(asset).empty();
}

void Updater::fetch(const std::string& url, std::uint64_t maximumSize, std::function<void(std::vector<std::uint8_t>, std::optional<Error>)> done) {
    auto bytes = std::make_shared<std::vector<std::uint8_t>>();
    // clang-format off
    transfers.push_back(transport.fetch({.url = url, .maximumSize = maximumSize}, {
        .onStart = [](const Transport::Start&) {},
        .onBytes = [bytes](std::span<const std::uint8_t> chunk) { bytes->insert(bytes->end(), chunk.begin(), chunk.end()); },
        .onComplete = [owner = lifetime.getLifetime(), bytes, done = std::move(done)](std::optional<Error> failure) {
            if (!owner.isEnded()) {
                done(std::move(*bytes), std::move(failure));
            }
        },
    }, lifetime.getLifetime()));
    // clang-format on
    std::erase_if(transfers, [](const std::shared_ptr<Transport::Transfer>& transfer) { return !transfer->isActive(); });
}

void Updater::check(std::function<void(std::optional<UpdateOffer>, std::optional<Error>)> done) {
    // The pointer of a channel changes with every release, so its address changes with every check to pass any cache on the way.
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    const std::string url = std::format("{}{}?check={}-{}", baseUrl, PublicationLayout::getChannelPath(channel), now, ++checks);
    // clang-format off
    fetch(url, kMaximumDescriptorSize, [this, done = std::move(done)](std::vector<std::uint8_t> bytes, std::optional<Error> failure) mutable {
        if (failure) {
            done(std::nullopt, std::move(failure));
            return;
        }

        // The answer leaves outside the block, whose failures are those of the pointer and never those of the caller.
        std::optional<ChannelDescriptor> descriptor;
        bool offered = false;
        try {
            descriptor = ChannelDescriptor::read(bytes, release->getTrustedKeys());
            if (descriptor->application != release->getCompatibility().application || descriptor->channel != channel) {
                throw Error(Error::Code::CorruptManifest, "The pointer of the channel \"" + channel + "\" names another app or channel.");
            }

            // A server can never take the app back to a generation older than one it accepted, nor offer another manifest under the same one.
            const StoreState state = release->getStore()->getState();
            const bool sameChannel = state.channel == channel;
            offered = descriptor->offersUpdate(sameChannel ? state.acceptedGeneration : 0, sameChannel ? state.acceptedManifest : Digest());
        } catch (const Error& error) {
            done(std::nullopt, error);
            return;
        }

        if (!offered || descriptor->manifest == release->getContent()->manifest->getId()) {
            done(std::nullopt, std::nullopt);
            return;
        }

        fetch(baseUrl + PublicationLayout::getManifestPath(descriptor->manifest), kMaximumManifestSize, [this, generation = descriptor->generation, manifest = descriptor->manifest, done = std::move(done)](std::vector<std::uint8_t> manifestBytes, std::optional<Error> manifestFailure) mutable {
            if (manifestFailure) {
                done(std::nullopt, std::move(manifestFailure));
                return;
            }

            readOffer(generation, manifest, std::move(manifestBytes), false, std::move(done));
        });
    });
    // clang-format on
}

void Updater::readOffer(std::uint64_t generation, const Digest& manifest, std::vector<std::uint8_t> bytes, bool keyRequested, std::function<void(std::optional<UpdateOffer>, std::optional<Error>)> done) {
    // Verifying, decrypting and measuring the offer runs on the task pool, which also opens the shard files the measure looks into.
    // clang-format off
    jobs.schedule([this, &pool = jobs, owner = lifetime.getLifetime(), releasePackage = release, channelName = channel, rules = settings, generation, manifest, bytes = std::move(bytes), keyRequested, started = cancels, done = std::move(done)]() mutable {
        std::optional<UpdateOffer> offer;
        std::optional<Error> failure;
        try {
            auto shared = std::make_shared<const std::vector<std::uint8_t>>(bytes);
            offer = UpdateOffer{.generation = generation, .content = releasePackage->load(*shared), .manifest = shared};
            const Manifest::Envelope& envelope = offer->content->manifest->getEnvelope();
            if (offer->content->manifest->getId() != manifest || envelope.generation != generation || envelope.channel != channelName) {
                throw Error(Error::Code::CorruptManifest, "The manifest \"" + manifest.toHex() + "\" is not the one its channel names.");
            }

            const std::vector<Catalog::Chunk> required = getChunks(*offer->content->catalog, Delivery::Required, rules);
            offer->missing = Downloader::findMissing(*offer->content->shards, required);
            offer->downloadBytes = Downloader::measure(offer->missing, *releasePackage->getStore());

            // What the update shares with the content on the device, which the shard files and the store already hold, never downloads again.
            std::uint64_t requiredBytes = 0;
            for (const Catalog::Chunk& chunk : required) {
                requiredBytes += ChunkRecord::kHeaderSize + chunk.encodedSize;
            }

            offer->reusedBytes = requiredBytes - offer->downloadBytes;
        } catch (const Error& error) {
            offer.reset();
            failure = error;
        } catch (const std::exception& error) {
            // The files of the release that the measure opens can fail to read, such as a pack folder that went away.
            offer.reset();
            failure = Error(Error::Code::CacheCorrupt, core::ExceptionText::describe(error));
        }

        // An update encrypted under a key the app does not hold yet asks the key provider for it once, and reads the offer again with it.
        const std::optional<Digest> key = failure && failure->getCode() == Error::Code::UnknownKeyId && !keyRequested ? Digest::fromHex(failure->getDetails().keyId) : std::nullopt;
        pool.postToFrame([this, owner, generation, manifest, bytes = std::move(bytes), key, started, offer = std::move(offer), failure = std::move(failure), done = std::move(done)]() mutable {
            if (owner.isEnded()) {
                return;
            }

            if (cancels != started) {
                done(std::nullopt, Error(Error::Code::NetworkCancelled, "The check for an update was cancelled."));
                return;
            }

            if (key) {
                requestKey(generation, manifest, std::move(bytes), *key, std::move(done));
                return;
            }

            done(std::move(offer), std::move(failure));
        });
    });
    // clang-format on
}

void Updater::requestKey(std::uint64_t generation, const Digest& manifest, std::vector<std::uint8_t> bytes, const Digest& key, std::function<void(std::optional<UpdateOffer>, std::optional<Error>)> done) {
    // clang-format off
    release->acquireKey(key, [this, &pool = jobs, owner = lifetime.getLifetime(), generation, manifest, bytes = std::move(bytes), key, started = cancels, done = std::move(done)](bool given) mutable {
        pool.postToFrame([this, owner, generation, manifest, bytes = std::move(bytes), key, started, given, done = std::move(done)]() mutable {
            if (owner.isEnded()) {
                return;
            }

            if (cancels != started) {
                done(std::nullopt, Error(Error::Code::NetworkCancelled, "The check for an update was cancelled."));
                return;
            }

            if (given) {
                readOffer(generation, manifest, std::move(bytes), true, std::move(done));
                return;
            }

            done(std::nullopt, Error(Error::Code::KeyUnavailable, "The update \"" + manifest.toHex() + "\" needs the content key \"" + key.toHex() + "\", which the key provider of the app did not give. The app keeps playing its content, and the update installs once the provider gives the key, such as after the player signs in.", {.manifestId = manifest.toHex(), .keyId = key.toHex()}));
        });
    });
    // clang-format on
}

std::uint64_t Updater::getRequiredSpace(std::uint64_t downloadBytes, std::uint64_t records) noexcept {
    const std::uint64_t overhead = records * StoreEntry::kSize + Downloader::kMaximumTransfers * (ChunkRecord::kHeaderSize + ChunkRecord::kMaximumPlainSize);
    return downloadBytes + overhead + std::max(LocalStore::kSafetyMargin, downloadBytes / 20);
}

std::uint64_t Updater::getRequiredSpace(const UpdateOffer& offer) noexcept {
    // Beyond what its records take, an install writes the indexes of their shards and the manifest.
    const std::uint64_t records = offer.missing.size();
    return getRequiredSpace(offer.downloadBytes, records) + records * ShardIndex::kEntrySize + offer.content->manifest->getEnvelope().shards.size() * ShardHeader::kSize + offer.manifest->size();
}

void Updater::install(const UpdateOffer& offer, std::function<void(const Downloader::Progress&)> progress, std::function<void(std::optional<Error>)> installed) {
    // Every failure of an install names the manifest it brings.
    // clang-format off
    auto done = [manifestId = offer.content->manifest->getId().toHex(), installed = std::move(installed)](std::optional<Error> failure) {
        if (failure && failure->getDetails().manifestId.empty()) {
            failure->getDetails().manifestId = manifestId;
        }

        installed(std::move(failure));
    };
    jobs.schedule([this, &pool = jobs, owner = lifetime.getLifetime(), store = release->getStore(), offer, started = cancels, progress = std::move(progress), done = std::move(done)]() mutable {
        const std::uint64_t available = store->getAvailableSpace();
        const std::uint64_t required = getRequiredSpace(offer);
        std::optional<Error> failure;
        if (required > available) {
            failure = Error(Error::Code::InsufficientStorage, std::format("The update needs {} bytes of room on the device and {} are free. Free some room and try again.", required, available), {.requiredBytes = required, .availableBytes = available});
        } else {
            try {
                markPending(*store, offer);
            } catch (const Error& error) {
                failure = error;
            }
        }

        pool.postToFrame([this, owner, started, failure = std::move(failure), offer = std::move(offer), progress = std::move(progress), done = std::move(done)]() mutable {
            if (owner.isEnded()) {
                return;
            }

            if (cancels != started) {
                done(Error(Error::Code::NetworkCancelled, "The download was cancelled."));
                return;
            }

            if (failure) {
                done(std::move(failure));
                return;
            }

            const auto request = std::make_shared<std::uint64_t>(0);
            *request = downloader.fetch(offer.content->shards, offer.missing, [this](const ShardReference& pack) { return locate(pack); }, {
                .onProgress = std::move(progress),
                .onComplete = [this, owner, request, offer, done = std::move(done)](std::optional<Error> downloadFailure) mutable {
                    if (owner.isEnded()) {
                        return;
                    }

                    downloads.erase(*request);

                    if (downloadFailure) {
                        done(std::move(downloadFailure));
                        return;
                    }

                    commit(offer, std::move(done));
                },
            });
            downloads.insert(*request);
        });
    }, {.pool = core::JobSystem::Pool::Io});
    // clang-format on
}

// The store keeps the manifest of an install and names it as pending before the first record arrives, so the records of an install that a restart interrupts stay for the next attempt.
void Updater::markPending(LocalStore& store, const UpdateOffer& offer) {
    const Digest id = offer.content->manifest->getId();
    // clang-format off
    store.commit(id, *offer.manifest, [&id](StoreState& state) {
        if (state.active != id) {
            state.pending = id;
        }
    });
    // clang-format on
}

void Updater::commit(const UpdateOffer& offer, std::function<void(std::optional<Error>)> done) const {
    // The manifest and every record go to the disk before the state that names them, so a crash leaves either the earlier content or the new one.
    // clang-format off
    jobs.schedule([&pool = jobs, owner = lifetime.getLifetime(), store = release->getStore(), channelName = channel, offer, done = std::move(done)]() mutable {
        std::optional<Error> failure;
        try {
            const Digest id = offer.content->manifest->getId();
            store->commit(id, *offer.manifest, [&id, &channelName, &offer](StoreState& state) {
                if (state.active != id) {
                    state.previous = state.active;
                    state.active = id;
                }

                state.pending = Digest();
                state.channel = channelName;
                state.acceptedGeneration = offer.generation;
                state.acceptedManifest = id;
            });
        } catch (const Error& error) {
            failure = error;
        }

        pool.postToFrame([owner, failure = std::move(failure), done = std::move(done)]() mutable {
            if (!owner.isEnded()) {
                done(std::move(failure));
            }
        });
    }, {.pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void Updater::cancel() {
    ++cancels;

    // A transport may end a transfer inside its cancel, whose answer may start another check.
    const std::vector<std::shared_ptr<Transport::Transfer>> running = transfers;
    for (const std::shared_ptr<Transport::Transfer>& transfer : running) {
        transfer->cancel();
    }

    cancelDownloads();
}

void Updater::cancelDownloads() {
    for (const std::uint64_t request : downloads) {
        downloader.cancel(request);
    }
}

void Updater::collect(std::function<void(Collection, std::optional<Error>)> done) {
    // clang-format off
    jobs.schedule([&pool = jobs, owner = lifetime.getLifetime(), releasePackage = release, stop = stopping, done = std::move(done)]() mutable {
        Collection collection;
        std::optional<Error> failure;
        try {
            // The collection reads the state under the lock of the store, so an install that names its content as pending keeps its records.
            const LocalStore::Collection collected = releasePackage->getStore()->collect([&releasePackage](const StoreState& state) { return retain(*releasePackage, state); }, *stop);
            collection = {.removedRecords = collected.removedRecords, .freedBytes = collected.freedBytes};
        } catch (const Error& error) {
            failure = error;
        }

        pool.postToFrame([owner, collection, failure = std::move(failure), done = std::move(done)]() mutable {
            if (!owner.isEnded()) {
                done(collection, std::move(failure));
            }
        });
    }, {.pool = core::JobSystem::Pool::Io});
    // clang-format on
}

// What the store keeps: the content that ships with the app, and the active, previous and pending content that the state names.
LocalStore::Retained Updater::retain(const ReleasePackage& releasePackage, const StoreState& state) {
    LocalStore::Retained retained;
    retain(*releasePackage.getBundledContent(), retained);

    for (const Digest& id : {state.active, state.previous, state.pending}) {
        if (id.isZero()) {
            continue;
        }

        std::optional<std::vector<std::uint8_t>> bytes = releasePackage.getStore()->readManifest(id);
        if (!bytes) {
            continue;
        }

        retain(*releasePackage.load(std::move(*bytes)), retained);
        retained.manifests.insert(id);
    }

    return retained;
}

void Updater::retain(const ReleasePackage::Content& content, LocalStore::Retained& retained) {
    for (std::uint64_t index = 0; index < content.catalog->getChunkCount(); ++index) {
        retained.records.insert(content.catalog->getChunk(index).storedId);
    }

    for (const ShardReference& shard : content.manifest->getEnvelope().shards) {
        retained.shards.insert(shard.shardId);
    }
}

} // namespace haylen::content
