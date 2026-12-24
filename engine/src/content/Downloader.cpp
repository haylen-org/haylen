#include "content/Downloader.hpp"

#include <algorithm>
#include <format>
#include <unordered_set>

#include "content/RangePlanner.hpp"
#include "content/ShardIndexFile.hpp"
#include "content/format/ChunkRecord.hpp"
#include "content/format/ShardHeader.hpp"
#include "haylen/content/SecureMemory.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::content {

Downloader::Downloader(core::JobSystem& jobSystem, Transport& contentTransport, std::shared_ptr<LocalStore> localStore) : jobs(jobSystem), transport(contentTransport), store(std::move(localStore)) {
    for (PartialRecord& partial : store->listPartials()) {
        const auto key = std::make_pair(partial.shardId, partial.recordOffset);
        partials.insert_or_assign(key, std::move(partial));
    }
}

std::vector<Catalog::Chunk> Downloader::findMissing(const ShardSet& shards, std::span<const Catalog::Chunk> chunks) {
    std::unordered_set<Digest, Digest::Hash> listed;
    std::vector<Catalog::Chunk> missing;
    for (const Catalog::Chunk& chunk : chunks) {
        if (listed.insert(chunk.storedId).second && !shards.hasChunk(chunk)) {
            missing.push_back(chunk);
        }
    }

    return missing;
}

std::uint64_t Downloader::measure(std::span<const Catalog::Chunk> chunks, const LocalStore& store) {
    std::uint64_t bytes = 0;
    for (const Catalog::Chunk& chunk : chunks) {
        if (!store.holds(chunk.storedId)) {
            bytes += ChunkRecord::kHeaderSize + chunk.encodedSize;
        }
    }

    return bytes;
}

std::uint64_t Downloader::fetch(std::shared_ptr<const ShardSet> shardSet, std::span<const Catalog::Chunk> chunks, const Locator& locate, Callbacks callbacks, Priority priority, Use use) {
    const std::uint64_t id = nextRequest++;
    Request& request = requests[id];
    request.callbacks = std::move(callbacks);
    request.priority = priority;

    std::set<Digest> touched;
    std::vector<Digest> held;
    for (const Catalog::Chunk& chunk : chunks) {
        if (use == Use::Read) {
            request.records.push_back(chunk.storedId);
        }

        if (request.waiting.contains(chunk.storedId) || store->contains(chunk.storedId) || (use == Use::Keep && store->holds(chunk.storedId))) {
            continue;
        }

        request.waiting.insert(chunk.storedId);

        // A record that the store holds but cannot read yet, as on the web, comes in from the store instead of the network, so it downloads no byte.
        const bool inStore = store->holds(chunk.storedId);
        if (!inStore) {
            request.progress.totalBytes += ChunkRecord::kHeaderSize + chunk.encodedSize;
        }

        const ShardReference& reference = shardSet->getReferences()[chunk.shard];
        auto [found, added] = wanted.try_emplace(chunk.storedId);
        found->second.requests.push_back(id);

        if (!added) {
            continue;
        }

        found->second.chunk = chunk;
        found->second.shard = reference.shardId;

        // A shard that failed before takes the address and the keys of the content that asks for it now.
        Shard& shard = shards[reference.shardId];
        if (!shard.index && !shard.indexing && shard.queued.empty()) {
            shard.reference = reference;
            shard.url = locate(reference);
            shard.keys = std::shared_ptr<const KeyRing>(shardSet, &shardSet->getKeys());
        }

        if (inStore) {
            found->second.transferring = true;
            held.push_back(chunk.storedId);
            continue;
        }

        shard.queued.push_back(chunk.storedId);
        touched.insert(reference.shardId);
    }

    if (!held.empty()) {
        loadHeld(std::move(held));
    }

    if (request.waiting.empty()) {
        complete(id, core::Result<void, Error>());
        return id;
    }

    for (const Digest& shardId : touched) {
        Shard& shard = shards.at(shardId);
        if (shard.index) {
            plan(shard);
        } else if (!shard.indexing) {
            indexShard(shard);
        }
    }

    pump();
    return id;
}

// The store of a release outlives the app that plays it, so on the web an answer may come after a restart, when the jobs of the app that asked are gone.
void Downloader::loadHeld(std::vector<Digest> storedIds) {
    // clang-format off
    store->load(storedIds, [this, &pool = jobs, owner = lifetime.getLifetime(), storedIds](bool) {
        if (owner.isEnded()) {
            return;
        }

        pool.postToFrame([this, owner, storedIds] {
            if (owner.isEnded()) {
                return;
            }

            // A record the store lost on the way downloads like any other.
            std::set<Digest> touched;
            for (const Digest& storedId : storedIds) {
                const auto found = wanted.find(storedId);
                if (found == wanted.end()) {
                    continue;
                }

                if (store->contains(storedId)) {
                    stored(storedId, core::Result<void, Error>());
                    continue;
                }

                found->second.transferring = false;
                for (const std::uint64_t id : found->second.requests) {
                    requests.at(id).progress.totalBytes += ChunkRecord::kHeaderSize + found->second.chunk.encodedSize;
                }

                shards.at(found->second.shard).queued.push_back(storedId);
                touched.insert(found->second.shard);
            }

            for (const Digest& shardId : touched) {
                Shard& shard = shards.at(shardId);
                if (shard.index) {
                    plan(shard);
                } else if (!shard.indexing) {
                    indexShard(shard);
                }
            }

            pump();
        });
    });
    // clang-format on
}

void Downloader::indexShard(Shard& shard) {
    shard.indexing = true;
    // clang-format off
    jobs.schedule([this, &pool = jobs, owner = lifetime.getLifetime(), localStore = store, reference = shard.reference, keys = shard.keys] {
        std::shared_ptr<const ShardReader> index;
        try {
            if (std::optional<std::vector<std::uint8_t>> bytes = localStore->readShardIndex(reference.shardId)) {
                index = std::make_shared<const ShardReader>(std::make_unique<ShardIndexFile>(std::move(*bytes), reference), reference, *keys);
            }
        } catch (const Error&) {
        }

        pool.postToFrame([this, owner, reference, index] {
            if (owner.isEnded()) {
                return;
            }

            Shard& indexed = shards.at(reference.shardId);
            if (index) {
                indexed.index = index;
                plan(indexed);
                pump();
                return;
            }

            // The header comes first, since it says where the index lies at the end of the shard.
            fetchRange(reference.shardId, 0, ShardHeader::kSize, [this, reference](core::Result<std::vector<std::uint8_t>, Error> header) {
                if (!header.isOk()) {
                    failShard(reference.shardId, header.getFailure());
                    return;
                }

                const auto parsed = core::Result<ShardHeader, Error>::attempt([&] { return ShardHeader::parse(std::span(header.getValue()).first<ShardHeader::kSize>(), reference.fileSize); });
                if (!parsed.isOk()) {
                    failShard(reference.shardId, parsed.getFailure());
                    return;
                }

                const ShardHeader& place = parsed.getValue();
                fetchRange(reference.shardId, place.indexOffset, place.indexSize, [this, reference, joined = std::move(header).getValue()](const core::Result<std::vector<std::uint8_t>, Error>& index) mutable {
                    if (!index.isOk()) {
                        failShard(reference.shardId, index.getFailure());
                        return;
                    }

                    joined.insert(joined.end(), index.getValue().begin(), index.getValue().end());
                    receiveIndex(reference.shardId, std::move(joined));
                });
            });
        });
    }, {.pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void Downloader::receiveIndex(const Digest& shardId, std::vector<std::uint8_t> bytes) {
    const Shard& shard = shards.at(shardId);
    // clang-format off
    jobs.schedule([this, &pool = jobs, owner = lifetime.getLifetime(), localStore = store, reference = shard.reference, keys = shard.keys, bytes = std::move(bytes)]() mutable {
        const auto index = core::Result<std::shared_ptr<const ShardReader>, Error>::attempt([&] {
            auto reader = std::make_shared<const ShardReader>(std::make_unique<ShardIndexFile>(bytes, reference), reference, *keys);
            localStore->writeShardIndex(reference.shardId, bytes);
            return reader;
        });

        pool.postToFrame([this, owner, shardId = reference.shardId, index] {
            if (owner.isEnded()) {
                return;
            }

            if (!index.isOk()) {
                failShard(shardId, index.getFailure());
                return;
            }

            Shard& indexed = shards.at(shardId);
            indexed.index = index.getValue();
            plan(indexed);
            pump();
        });
    });
    // clang-format on
}

void Downloader::fetchRange(const Digest& shardId, std::uint64_t offset, std::uint64_t size, std::function<void(core::Result<std::vector<std::uint8_t>, Error> bytes)> done) {
    const Shard& shard = shards.at(shardId);
    auto fetch = std::make_shared<Fetch>();
    fetch->bytes.reserve(static_cast<std::size_t>(size));
    ++statistics.requests;
    // clang-format off
    transport.fetch({.url = shard.url, .offset = offset, .size = size, .fileSize = shard.reference.fileSize}, {
        .onStart = [this, owner = lifetime.getLifetime(), shardId, fetch](const Transport::Start& started) {
            if (!owner.isEnded() && started.whole) {
                fetch->whole = true;
                beginWhole(shardId);
            }
        },
        .onBytes = [this, owner = lifetime.getLifetime(), shardId, fetch](std::span<const std::uint8_t> chunk) {
            if (owner.isEnded()) {
                return;
            }

            if (fetch->whole) {
                receiveWhole(shardId, chunk);
                return;
            }

            statistics.downloadedBytes += chunk.size();
            fetch->bytes.insert(fetch->bytes.end(), chunk.begin(), chunk.end());
        },
        .onComplete = [this, owner = lifetime.getLifetime(), shardId, fetch, done = std::move(done)](const core::Result<void, Error>& result) {
            if (owner.isEnded()) {
                return;
            }

            if (fetch->whole) {
                finishWhole(shardId, result);
                return;
            }

            using Bytes = core::Result<std::vector<std::uint8_t>, Error>;
            done(result.isOk() ? Bytes(std::move(fetch->bytes)) : Bytes(result.getFailure()));
        },
    }, lifetime.getLifetime());
    // clang-format on
}

void Downloader::failShard(const Digest& shardId, const Error& error) {
    wholes.erase(shardId);
    Shard& shard = shards.at(shardId);
    shard.indexing = false;
    const std::vector<Digest> queued = std::exchange(shard.queued, {});
    for (const Digest& storedId : queued) {
        fail(storedId, error);
    }

    dropUnwanted();
}

void Downloader::plan(Shard& shard) {
    std::vector<std::pair<Digest, ShardIndex::Entry>> records;
    for (const Digest& storedId : std::exchange(shard.queued, {})) {
        if (!wanted.contains(storedId) || wanted.at(storedId).verifying) {
            continue;
        }

        const ShardIndex::Entry* entry = shard.index->getIndex().find(storedId);
        if (entry == nullptr) {
            fail(storedId, Error(Error::Code::MissingChunk, "The shard \"" + shard.reference.shardId.toHex() + "\" does not hold the chunk \"" + storedId.toHex() + "\" that its catalog places in it."));
            continue;
        }

        records.emplace_back(storedId, *entry);
        wanted.at(storedId).transferring = true;
    }

    std::ranges::sort(records, {}, [](const auto& record) { return record.second.recordOffset; });

    // Staged bytes that are not the start of the record that the index describes are damaged, so the record downloads whole.
    for (const auto& [storedId, entry] : records) {
        const auto partial = partials.find({shard.reference.shardId, entry.recordOffset});
        if (partial != partials.end() && partial->second.recordSize != ChunkRecord::kHeaderSize + entry.encodedSize) {
            discardPartial(shard.reference.shardId, entry.recordOffset);
        }
    }

    // A record with staged bytes starts a range of its own, so its download goes on from where it stopped.
    std::size_t begin = 0;
    while (begin < records.size()) {
        std::size_t end = begin + 1;
        while (end < records.size() && !partials.contains({shard.reference.shardId, records[end].second.recordOffset})) {
            ++end;
        }

        std::vector<RangePlanner::Span> spans;
        spans.reserve(end - begin);
        for (std::size_t index = begin; index < end; ++index) {
            spans.push_back({.offset = records[index].second.recordOffset, .size = ChunkRecord::kHeaderSize + records[index].second.encodedSize});
        }

        for (const RangePlanner::Range& range : RangePlanner::plan(spans)) {
            auto transfer = std::make_shared<Transfer>();
            transfer->shard = shard.reference.shardId;
            const auto first = records.begin() + static_cast<std::ptrdiff_t>(begin + range.first);
            transfer->records.assign(first, first + static_cast<std::ptrdiff_t>(range.count));
            waitingTransfers.push_back(std::move(transfer));
        }

        begin = end;
    }
}

bool Downloader::isForeground(const Transfer& transfer) const {
    // clang-format off
    return std::any_of(transfer.records.begin() + static_cast<std::ptrdiff_t>(transfer.current), transfer.records.end(), [this](const auto& record) {
        const auto found = wanted.find(record.first);
        return found != wanted.end() && std::ranges::any_of(found->second.requests, [this](std::uint64_t id) { return requests.at(id).priority == Priority::Foreground; });
    });
    // clang-format on
}

void Downloader::pump() {
    while (activeTransfers.size() < kMaximumTransfers && !waitingTransfers.empty() && verifyingBytes + store->getUnwrittenBytes() <= kMaximumHeldBytes) {
        // The foreground goes first, and background work takes a request only while nothing in the foreground waits and it holds fewer than its share. The ranges of a shard that comes whole wait for it, since it brings their records.
        auto next = std::ranges::find_if(waitingTransfers, [this](const std::shared_ptr<Transfer>& waiting) { return !wholes.contains(waiting->shard) && isForeground(*waiting); });
        if (next == waitingTransfers.end()) {
            const auto background = std::ranges::count_if(activeTransfers, [this](const std::shared_ptr<Transfer>& active) { return !isForeground(*active); });
            next = std::ranges::find_if(waitingTransfers, [this](const std::shared_ptr<Transfer>& waiting) { return !wholes.contains(waiting->shard); });
            if (static_cast<std::size_t>(background) >= kMaximumBackgroundTransfers || next == waitingTransfers.end()) {
                return;
            }
        }

        std::shared_ptr<Transfer> transfer = std::move(*next);
        waitingTransfers.erase(next);
        // clang-format off
        const bool needed = std::ranges::any_of(transfer->records, [this](const auto& record) {
            const auto found = wanted.find(record.first);
            return found != wanted.end() && !found->second.requests.empty();
        });
        // clang-format on
        if (needed) {
            start(std::move(transfer));
            continue;
        }

        for (const auto& [storedId, entry] : transfer->records) {
            if (const auto found = wanted.find(storedId); found != wanted.end()) {
                found->second.transferring = false;
            }
        }

        dropUnwanted();
    }
}

void Downloader::start(std::shared_ptr<Transfer> transfer) {
    const Shard& shard = shards.at(transfer->shard);
    const ShardIndex::Entry& first = transfer->records.front().second;
    const ShardIndex::Entry& last = transfer->records.back().second;
    const std::uint64_t offset = first.recordOffset;
    const std::uint64_t size = last.recordOffset + ChunkRecord::kHeaderSize + last.encodedSize - offset;

    // A record whose download stopped before goes on from its staged bytes, and its range starts with it.
    Transport::Request request{.url = shard.url, .offset = offset, .size = size, .fileSize = shard.reference.fileSize};
    if (const auto partial = partials.find({transfer->shard, offset}); partial != partials.end()) {
        request.held = partial->second.bytes.size();
        request.validator = partial->second.validator;
        transfer->buffer = partial->second.bytes;
    }

    transfer->position = offset + request.held;
    activeTransfers.push_back(transfer);
    ++statistics.requests;

    // clang-format off
    transfer->handle = transport.fetch(std::move(request), {
        .onStart = [this, owner = lifetime.getLifetime(), transfer, offset](const Transport::Start& started) {
            if (owner.isEnded()) {
                return;
            }

            transfer->validator = started.validator;
            if (started.whole) {
                transfer->whole = true;
                transfer->buffer.clear();
                beginWhole(transfer->shard);
                return;
            }

            if (started.resumed) {
                ++statistics.resumedRecords;

                if (const auto resumed = wanted.find(transfer->records.front().first); resumed != wanted.end()) {
                    resumed->second.resumed = true;
                }

                return;
            }

            transfer->buffer.clear();
            transfer->position = offset;
        },
        .onBytes = [this, owner = lifetime.getLifetime(), transfer](std::span<const std::uint8_t> bytes) {
            if (owner.isEnded()) {
                return;
            }

            if (transfer->whole) {
                receiveWhole(transfer->shard, bytes);
                return;
            }

            receive(*transfer, bytes);
        },
        .onComplete = [this, owner = lifetime.getLifetime(), transfer](const core::Result<void, Error>& result) {
            if (!owner.isEnded()) {
                finishTransfer(transfer, result);
            }
        },
    }, lifetime.getLifetime());
    // clang-format on
}

void Downloader::receive(Transfer& transfer, std::span<const std::uint8_t> bytes) {
    statistics.downloadedBytes += bytes.size();

    while (!bytes.empty() && transfer.current < transfer.records.size()) {
        const auto& [storedId, entry] = transfer.records[transfer.current];
        const std::uint64_t end = entry.recordOffset + ChunkRecord::kHeaderSize + entry.encodedSize;

        // The bytes between two records of a range belong to records nobody asked for.
        if (transfer.position < entry.recordOffset) {
            const auto skipped = static_cast<std::size_t>(std::min<std::uint64_t>(entry.recordOffset - transfer.position, bytes.size()));
            transfer.position += skipped;
            bytes = bytes.subspan(skipped);
            continue;
        }

        const auto taken = static_cast<std::size_t>(std::min<std::uint64_t>(end - transfer.position, bytes.size()));
        transfer.buffer.insert(transfer.buffer.end(), bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(taken));
        transfer.position += taken;
        bytes = bytes.subspan(taken);

        if (const auto found = wanted.find(storedId); found != wanted.end()) {
            for (const std::uint64_t id : found->second.requests) {
                Request& request = requests.at(id);
                request.progress.receivedBytes += taken;
                request.changed = true;
            }
        }

        if (transfer.position == end) {
            verify(transfer.shard, storedId, std::exchange(transfer.buffer, {}));
            ++transfer.current;
        }
    }
}

void Downloader::finishTransfer(const std::shared_ptr<Transfer>& transfer, const core::Result<void, Error>& result) {
    std::erase(activeTransfers, transfer);
    if (transfer->whole) {
        finishWholeTransfer(*transfer, result);
        return;
    }

    if (!result.isOk() && !transfer->abandoned && transfer->current < transfer->records.size()) {
        // The first bytes of the record that stopped stay for a resume, as long as they are worth a request of their own.
        const auto& [storedId, entry] = transfer->records[transfer->current];
        if (transfer->buffer.size() >= kMinimumPartialSize && !transfer->validator.empty()) {
            PartialRecord partial{.shardId = transfer->shard, .recordOffset = entry.recordOffset, .recordSize = ChunkRecord::kHeaderSize + entry.encodedSize, .validator = transfer->validator, .bytes = std::move(transfer->buffer)};
            partials.insert_or_assign({transfer->shard, entry.recordOffset}, partial);
            // A device that refuses the staged bytes only costs the resume, and the record downloads whole next time.
            // clang-format off
            jobs.schedule([localStore = store, partial = std::move(partial)] {
                try {
                    localStore->writePartial(partial);
                } catch (const Error&) {
                }
            }, {.pool = core::JobSystem::Pool::Io});
            // clang-format on
        }

        for (std::size_t index = transfer->current; index < transfer->records.size(); ++index) {
            fail(transfer->records[index].first, result.getFailure());
        }
    }

    // A record of a transfer that stopped because nobody wanted it may have found a request since, which downloads it again.
    std::set<Digest> touched;
    for (std::size_t index = transfer->current; index < transfer->records.size(); ++index) {
        const auto found = wanted.find(transfer->records[index].first);
        if (found == wanted.end()) {
            continue;
        }

        found->second.transferring = false;
        if (!found->second.requests.empty()) {
            shards.at(found->second.shard).queued.push_back(found->first);
            touched.insert(found->second.shard);
        }
    }

    for (const Digest& shardId : touched) {
        Shard& shard = shards.at(shardId);
        if (shard.index) {
            plan(shard);
        } else if (!shard.indexing) {
            indexShard(shard);
        }
    }

    dropUnwanted();
    pump();
}

// The records of the range that the whole shard did not bring fail with what stopped it, or are planned again, which a shard that lacks them reports.
void Downloader::finishWholeTransfer(const Transfer& transfer, const core::Result<void, Error>& result) {
    const core::Result<void, Error> whole = !result.isOk() || !wholes.contains(transfer.shard) ? result : wholes.at(transfer.shard).checked;
    finishWhole(transfer.shard, result);
    for (const auto& [storedId, entry] : transfer.records) {
        const auto found = wanted.find(storedId);
        if (found == wanted.end() || found->second.verifying) {
            continue;
        }

        found->second.transferring = false;
        if (!whole.isOk()) {
            fail(storedId, whole.getFailure());
        } else {
            shards.at(found->second.shard).queued.push_back(storedId);
        }
    }

    if (Shard& shard = shards.at(transfer.shard); shard.index) {
        plan(shard);
    }

    dropUnwanted();
    pump();
}

void Downloader::verify(const Digest& shardId, const Digest& storedId, std::vector<std::uint8_t> record) {
    const auto found = wanted.find(storedId);
    if (found == wanted.end()) {
        return;
    }

    const Shard& shard = shards.at(shardId);
    const ShardIndex::Entry entry = *shard.index->getIndex().find(storedId);
    discardPartial(shardId, entry.recordOffset);

    // The record is checked against the signed catalog and the index of its shard and opened on the task pool, and only then written to the store on the I/O pool.
    const std::uint64_t size = record.size();
    verifyingBytes += size;
    found->second.verifying = true;
    // clang-format off
    jobs.schedule([this, &pool = jobs, owner = lifetime.getLifetime(), localStore = store, chunk = found->second.chunk, entry, keys = shard.keys, keyId = shard.index->getHeader().keyId, size, record = std::move(record)]() mutable {
        const auto opened = core::Result<void, Error>::attempt([&] {
            const ChunkRecord header = ChunkRecord::parse(std::span(record).first<ChunkRecord::kHeaderSize>());
            if (!header.describes(chunk) || header.codec != entry.codec || header.profile != entry.profile || header.plainSize != entry.plainSize) {
                throw Error(Error::Code::CorruptChunk, "The downloaded chunk \"" + chunk.storedId.toHex() + "\" is damaged or was changed on its way.");
            }

            std::vector<std::uint8_t> ciphertext(record.begin() + ChunkRecord::kHeaderSize, record.end());
            std::vector<std::uint8_t> plain;
            header.open(*keys->get(keyId), ciphertext, plain);
            SecureMemory::wipe(plain);
        });

        if (!opened.isOk()) {
            pool.postToFrame([this, owner, storedId = chunk.storedId, size, opened] {
                if (!owner.isEnded()) {
                    verifyingBytes -= size;
                    rejected(storedId, opened.getFailure());
                }
            });
            return;
        }

        pool.schedule([this, &pool, owner, localStore, storedId = chunk.storedId, keyId, size, record = std::move(record)] {
            const auto written = core::Result<void, Error>::attempt([&] { localStore->addRecord(keyId, record); });

            pool.postToFrame([this, owner, storedId, size, written] {
                if (!owner.isEnded()) {
                    verifyingBytes -= size;
                    stored(storedId, written);
                }
            });
        }, {.pool = core::JobSystem::Pool::Io});
    });
    // clang-format on
}

void Downloader::beginWhole(const Digest& shardId) {
    wholes.try_emplace(shardId);
}

// The pieces of the file arrive in its order: the header first, the records up to the index and the index at the end of the file, whose size the transport checked against the shard.
void Downloader::receiveWhole(const Digest& shardId, std::span<const std::uint8_t> bytes) {
    statistics.downloadedBytes += bytes.size();
    const auto found = wholes.find(shardId);
    if (found == wholes.end()) {
        return;
    }

    WholeShard& whole = found->second;
    while (!bytes.empty() && whole.checked.isOk()) {
        const auto taken = static_cast<std::size_t>(std::min<std::uint64_t>(whole.pieceEnd - whole.position, bytes.size()));
        whole.piece.insert(whole.piece.end(), bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(taken));
        whole.position += taken;
        bytes = bytes.subspan(taken);
        if (whole.position < whole.pieceEnd) {
            continue;
        }

        whole.checked = core::Result<void, Error>::attempt([&] { receiveWholePiece(shardId, whole); });
    }
}

// A record header names how long its record is, and a record that would reach into the index belongs to no shard that the publisher wrote.
void Downloader::receiveWholePiece(const Digest& shardId, WholeShard& whole) {
    if (!whole.header) {
        whole.header = ShardHeader::parse(std::span(whole.piece).first<ShardHeader::kSize>(), shards.at(shardId).reference.fileSize);
        whole.headerBytes = std::exchange(whole.piece, {});
        startWholePiece(whole);
        return;
    }

    const ShardHeader& header = *whole.header;
    if (whole.pieceStart >= header.indexOffset) {
        std::vector<std::uint8_t> index = std::move(whole.headerBytes);
        index.insert(index.end(), whole.piece.begin(), whole.piece.end());
        whole.piece.clear();
        whole.indexed = true;
        if (!shards.at(shardId).index) {
            receiveIndex(shardId, std::move(index));
        }

        return;
    }

    if (whole.piece.size() == ChunkRecord::kHeaderSize) {
        const ChunkRecord record = ChunkRecord::parse(std::span(whole.piece).first<ChunkRecord::kHeaderSize>());
        whole.pieceEnd = whole.pieceStart + ChunkRecord::kHeaderSize + record.encodedSize;
        if (whole.pieceEnd > header.indexOffset) {
            throw Error(Error::Code::CorruptChunk, "The downloaded shard \"" + shardId.toHex() + "\" is damaged or was not made by this version of Haylen.");
        }

        return;
    }

    keepRecord(shardId, header.keyId, whole.pieceStart, std::exchange(whole.piece, {}));
    startWholePiece(whole);
}

// The next piece is the header of a record, or the index once the records end.
void Downloader::startWholePiece(WholeShard& whole) {
    const ShardHeader& header = *whole.header;
    whole.pieceStart = whole.position;
    whole.pieceEnd = whole.position < header.indexOffset ? whole.position + ChunkRecord::kHeaderSize : header.indexOffset + header.indexSize;
}

// Every record of a whole shard that the store lacks stays on the device, also one that no request waits for yet, so a later request finds it there. A record that a request waits for is checked against the signed catalog too, and its transfer, if one was planned, no longer needs it.
void Downloader::keepRecord(const Digest& shardId, const Digest& keyId, std::uint64_t recordOffset, std::vector<std::uint8_t> record) {
    const ChunkRecord header = ChunkRecord::parse(std::span(record).first<ChunkRecord::kHeaderSize>());
    discardPartial(shardId, recordOffset);
    const auto found = wanted.find(header.storedId);
    if (store->holds(header.storedId) || (found != wanted.end() && found->second.verifying)) {
        return;
    }

    std::optional<Catalog::Chunk> chunk;
    if (found != wanted.end()) {
        chunk = found->second.chunk;
        found->second.verifying = true;
        found->second.transferring = true;
        std::erase(shards.at(shardId).queued, header.storedId);
        for (const std::uint64_t id : found->second.requests) {
            Request& request = requests.at(id);
            request.progress.receivedBytes += record.size();
            request.changed = true;
        }
    }

    const std::uint64_t size = record.size();
    verifyingBytes += size;
    // clang-format off
    jobs.schedule([this, &pool = jobs, owner = lifetime.getLifetime(), localStore = store, chunk, keys = shards.at(shardId).keys, keyId, header, size, record = std::move(record)]() mutable {
        const auto written = core::Result<void, Error>::attempt([&] {
            if (chunk && !header.describes(*chunk)) {
                throw Error(Error::Code::CorruptChunk, "The downloaded chunk \"" + chunk->storedId.toHex() + "\" is damaged or was changed on its way.");
            }

            std::vector<std::uint8_t> ciphertext(record.begin() + ChunkRecord::kHeaderSize, record.end());
            std::vector<std::uint8_t> plain;
            header.open(*keys->get(keyId), ciphertext, plain);
            SecureMemory::wipe(plain);
            localStore->addRecord(keyId, record);
        });

        pool.postToFrame([this, owner, storedId = header.storedId, size, written] {
            if (!owner.isEnded()) {
                verifyingBytes -= size;
                stored(storedId, written);
            }
        });
    });
    // clang-format on
}

// A whole shard that stopped keeps the records that arrived whole, and one that stopped before its index fails the records that wait for the index.
void Downloader::finishWhole(const Digest& shardId, const core::Result<void, Error>& result) {
    const auto found = wholes.find(shardId);
    if (found == wholes.end()) {
        return;
    }

    const core::Result<void, Error> whole = result.isOk() ? std::move(found->second.checked) : result;
    const bool indexed = found->second.indexed;
    wholes.erase(found);

    Shard& shard = shards.at(shardId);
    if (!whole.isOk() && !indexed && !shard.index) {
        failShard(shardId, whole.getFailure());
        pump();
        return;
    }

    if (shard.index) {
        plan(shard);
    }

    pump();
}

void Downloader::stored(const Digest& storedId, const core::Result<void, Error>& written) {
    if (!written.isOk()) {
        fail(storedId, written.getFailure());
        return;
    }

    const auto found = wanted.find(storedId);
    if (found == wanted.end()) {
        return;
    }

    ++statistics.storedRecords;
    const std::vector<std::uint64_t> waiting = std::move(found->second.requests);
    wanted.erase(found);

    for (const std::uint64_t id : waiting) {
        Request& request = requests.at(id);
        request.waiting.erase(storedId);

        if (request.waiting.empty()) {
            complete(id, std::move(request.result));
        }
    }
}

// A record that went on from its staged bytes may fail its checks because the device damaged those bytes, so it downloads once more, whole, before its requests fail.
void Downloader::rejected(const Digest& storedId, const Error& error) {
    const auto found = wanted.find(storedId);
    if (found == wanted.end()) {
        return;
    }

    Wanted& record = found->second;
    if (!record.resumed || record.requests.empty()) {
        fail(storedId, error);
        return;
    }

    record.resumed = false;
    record.verifying = false;
    for (const std::uint64_t id : record.requests) {
        Request& request = requests.at(id);
        request.progress.totalBytes += ChunkRecord::kHeaderSize + record.chunk.encodedSize;
        request.changed = true;
    }

    Shard& shard = shards.at(record.shard);
    shard.queued.push_back(storedId);
    plan(shard);
    pump();
}

void Downloader::discardPartial(const Digest& shard, std::uint64_t recordOffset) {
    if (partials.erase({shard, recordOffset}) > 0) {
        jobs.schedule([localStore = store, shard, recordOffset] { localStore->removePartial(shard, recordOffset); }, {.pool = core::JobSystem::Pool::Io});
    }
}

// The attempt at the record is over, so the record stops being wanted and a later request downloads it again.
void Downloader::fail(const Digest& storedId, const Error& error) {
    const auto found = wanted.find(storedId);
    if (found == wanted.end()) {
        return;
    }

    Error failure = error;
    Error::Details& details = failure.getDetails();
    details.packId = found->second.shard.toHex();
    details.contentId = found->second.chunk.contentId.toHex();
    details.storedId = storedId.toHex();
    const std::vector<std::uint64_t> waiting = std::move(found->second.requests);
    wanted.erase(found);

    for (const std::uint64_t id : waiting) {
        fail(id, storedId, failure);
    }
}

// A request that failed stops waiting for the records that did not arrive, and reports its failure once the records that arrived are checked and on the device, so an attempt after it never downloads them again.
void Downloader::fail(std::uint64_t id, const Digest& storedId, const Error& error) {
    const auto found = requests.find(id);
    if (found == requests.end()) {
        return;
    }

    Request& request = found->second;
    request.waiting.erase(storedId);

    if (request.result.isOk()) {
        request.result = error;
    }

    // clang-format off
    std::erase_if(request.waiting, [this, id](const Digest& waited) {
        const auto record = wanted.find(waited);
        if (record != wanted.end() && record->second.verifying) {
            return false;
        }

        if (record != wanted.end()) {
            std::erase(record->second.requests, id);
        }

        return true;
    });
    // clang-format on
    if (request.waiting.empty()) {
        complete(id, request.result);
        return;
    }

    dropUnwanted();
}

void Downloader::cancel(std::uint64_t request) {
    if (requests.contains(request)) {
        complete(request, Error(Error::Code::NetworkCancelled, "The download was cancelled."));
        dropUnwanted();
        pump();
    }
}

void Downloader::complete(std::uint64_t id, core::Result<void, Error> brought) {
    const auto found = requests.find(id);
    if (found == requests.end()) {
        return;
    }

    Request request = std::move(found->second);
    requests.erase(found);
    for (const Digest& storedId : request.waiting) {
        if (const auto record = wanted.find(storedId); record != wanted.end()) {
            std::erase(record->second.requests, id);
        }
    }

    // The callbacks run in a later turn of the loop, so callers never meet them inside their own call.
    // clang-format off
    auto finish = [&pool = jobs, owner = lifetime.getLifetime(), callbacks = std::move(request.callbacks), progress = request.progress](core::Result<void, Error> result) mutable {
        if (owner.isEnded()) {
            return;
        }

        pool.postToFrame([owner, callbacks = std::move(callbacks), progress, result = std::move(result)] {
            if (owner.isEnded()) {
                return;
            }

            if (callbacks.onProgress && result.isOk()) {
                callbacks.onProgress({.receivedBytes = progress.totalBytes, .totalBytes = progress.totalBytes});
            }

            callbacks.onComplete(result);
        });
    };
    if (!brought.isOk() || request.records.empty()) {
        finish(std::move(brought));
    } else {
        store->load(request.records, [finish = std::move(finish)](bool ok) mutable {
            finish(ok ? core::Result<void, Error>() : core::Result<void, Error>(Error(Error::Code::CacheCorrupt, "The content store could not read in the downloaded content. Try again.")));
        });
    }
    // clang-format on
    dropUnwanted();
}

void Downloader::dropUnwanted() {
    std::erase_if(wanted, [](const auto& record) { return record.second.requests.empty() && !record.second.transferring; });

    // A request whose records nobody waits for anymore stops, so it downloads nothing that no one needs. A transfer that a transport ends inside its cancel leaves the active ones at once.
    const std::vector<std::shared_ptr<Transfer>> running = activeTransfers;
    for (const std::shared_ptr<Transfer>& transfer : running) {
        // clang-format off
        const bool needed = std::any_of(transfer->records.begin() + static_cast<std::ptrdiff_t>(transfer->current), transfer->records.end(), [this](const auto& record) {
            const auto found = wanted.find(record.first);
            return found != wanted.end() && !found->second.requests.empty();
        });
        // clang-format on
        if (!needed && !transfer->abandoned && !transfer->whole) {
            transfer->abandoned = true;
            transfer->handle->cancel();
        }
    }
}

void Downloader::update() {
    std::vector<std::pair<std::function<void(const Progress&)>, Progress>> reports;
    for (auto& [id, request] : requests) {
        if (request.changed && request.callbacks.onProgress) {
            reports.emplace_back(request.callbacks.onProgress, request.progress);
        }

        request.changed = false;
    }

    for (const auto& [report, progress] : reports) {
        report(progress);
    }

    if (!waitingTransfers.empty()) {
        pump();
    }
}

} // namespace haylen::content
