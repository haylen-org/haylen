#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "content/crypto/Digest.hpp"
#include "content/format/PartialRecord.hpp"
#include "content/format/StoreState.hpp"
#include "haylen/content/StoreFiles.hpp"

namespace haylen::content {

// The local content store of an app: the encrypted records that downloads brought, appended to segments of bounded size, the encrypted shard indexes and the signed manifests they came with, and the state that names the active manifest. Records stay sealed as they arrived, nothing in the store names a path, and no plain byte is ever written. A record becomes part of the store when it is added, and a new state becomes active only once every record it relies on is durable, so a crash leaves either the earlier state or the new one. Records are found by stored ID from any thread, while one thread at a time adds, removes and collects them.
class LocalStore final {
  public:
    // Segments close near this size by default, so the store holds few files without ever rewriting a large one.
    static constexpr std::uint64_t kSegmentTarget = std::uint64_t{256} << 20;

    // What the store writes keeps at least this much of the device free, or a twentieth of a download when that is larger.
    static constexpr std::uint64_t kSafetyMargin = std::uint64_t{64} << 20;

    struct Location {
        std::uint32_t segment = 0;
        std::uint64_t offset = 0;
        std::uint64_t size = 0;
        Digest keyId;
    };

    struct Statistics {
        std::uint64_t records = 0;
        std::uint64_t recordBytes = 0;
        std::uint64_t segments = 0;
        std::uint64_t segmentBytes = 0;
    };

    struct Collection {
        std::uint64_t removedRecords = 0;
        std::uint64_t movedRecords = 0;
        std::uint64_t freedBytes = 0;
    };

    // What a collection keeps: the live records, the manifests and the shards whose indexes and staged records stay.
    struct Retained {
        std::unordered_set<Digest, Digest::Hash> records;
        std::set<Digest> manifests{};
        std::set<Digest> shards{};
    };

    // Opens the store in its files: the newest whole state, the records its journal lists in segments that still hold them, and nothing that a crash or an earlier collection left behind. A store of another app opens empty, and a new build of the app starts again from the content it ships with, keeping the records and the generation it accepted.
    LocalStore(std::unique_ptr<StoreFiles> storeFiles, const Digest& application, std::uint64_t appBuild, std::uint64_t segmentTarget = kSegmentTarget);

    [[nodiscard]] StoreState getState() const;

    // Makes the records added so far durable, then applies the change to the current state and writes it into the slot that does not hold the current one, as one step that no other commit or collection comes between.
    void commit(const std::function<void(StoreState&)>& change);

    // Writes the manifest and commits the change as one step, so a collection never meets the manifest without the state that names it.
    void commit(const Digest& manifestId, std::span<const std::uint8_t> manifest, const std::function<void(StoreState&)>& change);

    // Whether the store holds a record that can be read now.
    [[nodiscard]] bool contains(const Digest& storedId) const;

    // Whether the store holds a record, which on the web may need `load` before it can be read.
    [[nodiscard]] bool holds(const Digest& storedId) const;

    // Reads records that the store holds in, and calls back with whether all of them came in, as `StoreFiles::load` does.
    void load(const std::vector<Digest>& storedIds, std::function<void(bool)> done);

    // Keeps records readable for the whole run, also once a collection moved them.
    void pin(const std::vector<Digest>& storedIds);

    // Reads a record whole into the buffer with the ID of the key that sealed it, and returns false when the store does not hold it. Throws `CacheCorrupt` when its segment lost it.
    bool readRecord(const Digest& storedId, std::vector<std::uint8_t>& record, Digest& keyId) const;

    // Adds a verified record sealed under the key, unless the store holds it already.
    void addRecord(const Digest& keyId, std::span<const std::uint8_t> record);

    // Forgets a record that failed its checks, so the next download replaces it.
    void removeRecord(const Digest& storedId);
    void flush();

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> readManifest(const Digest& id) const;
    [[nodiscard]] std::optional<std::vector<std::uint8_t>> readShardIndex(const Digest& shard) const;
    void writeShardIndex(const Digest& shard, std::span<const std::uint8_t> bytes);

    void writePartial(const PartialRecord& partial);

    // Reads every staged start of a record that is whole, when a downloader starts, and removes the staged files that are damaged or hold another record than their name says, so their records download whole.
    [[nodiscard]] std::vector<PartialRecord> listPartials();
    void removePartial(const Digest& shard, std::uint64_t recordOffset);

    // Asks what the current state retains and removes the records outside it, and the manifests, shard indexes and staged records that are no longer kept, as one step that no commit comes between, and moves the live records of segments that are mostly dead into new ones, without ever touching what the live set uses. It moves records only when the device has room for them and its margin, and otherwise removes only the segments that hold no live record. The new journal becomes active with a new state, so a collection that a crash interrupts leaves the store as it was, and one that `stop` ends before it switches throws `UpdateInterrupted` and leaves the store as it was too.
    Collection collect(const std::function<Retained(const StoreState&)>& retain, const std::atomic<bool>& stop);

    // Forgets the records whose segment the platform deleted or cut short while the app ran, as iOS and tvOS may do with the caches of an app they suspended, and returns how many it forgot, which downloads bring back.
    std::size_t forgetLostRecords();

    // The bytes of records that the files of the store have not written yet, which downloads keep within a bound.
    [[nodiscard]] std::uint64_t getUnwrittenBytes() const;

    [[nodiscard]] Statistics getStatistics() const;
    [[nodiscard]] std::uint64_t getAvailableSpace() const;

    // Whether what the store holds is there at the next start of the app.
    [[nodiscard]] bool isPersistent() const;

  private:
    static constexpr std::string_view kSegmentFolder = "segments";
    static constexpr std::string_view kManifestFolder = "manifests";
    static constexpr std::string_view kIndexFolder = "indexes";
    static constexpr std::string_view kStagingFolder = "staging";
    static constexpr std::array<std::uint8_t, 16> kSegmentHeader = {'H', 'S', 'E', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 1, 0, 0, 0, 0, 0, 0, 0};

    [[nodiscard]] static std::string getSegmentName(std::uint32_t segment);
    [[nodiscard]] static std::string getJournalName(std::uint64_t journal);
    [[nodiscard]] static std::string getStateName(std::uint64_t sequence);
    [[nodiscard]] static std::string getPartialName(const Digest& shard, std::uint64_t recordOffset);

    [[nodiscard]] StoreState readState(const Digest& application, std::uint64_t appBuild) const;
    void readJournal();
    std::size_t eraseLostRecords();
    void removeLeftovers();
    void writeState(StoreState next);
    void commitLocked(const std::function<void(StoreState&)>& change);
    Location appendRecord(const Digest& keyId, std::span<const std::uint8_t> record);
    [[nodiscard]] bool isPinned(const Digest& storedId) const;
    [[nodiscard]] std::vector<StoreFiles::Range> getRanges(const std::vector<Digest>& storedIds) const;

    std::unique_ptr<StoreFiles> files;
    mutable std::shared_mutex mutex;
    std::mutex writeMutex;
    StoreState state;
    std::unordered_map<Digest, Location, Digest::Hash> records;

    // The records that stay readable for the whole run, under a lock that no write to the disk holds, since the frame thread pins them.
    mutable std::mutex pinMutex;
    std::unordered_set<Digest, Digest::Hash> pinned;
    std::uint64_t target;
    std::uint32_t appendSegment = 1;

    // The end of what the store wrote to the segment it appends to, which tells it that the segment lost records.
    std::uint64_t appendEnd = 0;
    std::set<std::string> dirty;
};

} // namespace haylen::content
