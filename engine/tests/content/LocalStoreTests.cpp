#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "content/FolderStoreFiles.hpp"
#include "content/LocalStore.hpp"
#include "content/crypto/ContentKey.hpp"
#include "content/format/ChunkRecord.hpp"
#include "content/format/PartialRecord.hpp"
#include "content/format/RecordSealer.hpp"
#include "content/format/StoreEntry.hpp"
#include "content/format/StoreState.hpp"
#include "haylen/content/Error.hpp"
#include "support/BrowserStoreFiles.hpp"
#include "support/CrashingStoreFiles.hpp"
#include "support/LimitedStoreFiles.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::content {

class LocalStoreTest : public ::testing::Test {
  protected:
    static constexpr std::uint64_t kAppBuild = 3;

    [[nodiscard]] std::unique_ptr<LocalStore> open(std::uint64_t appBuild = kAppBuild, std::uint64_t segmentTarget = LocalStore::kSegmentTarget) const {
        return std::make_unique<LocalStore>(std::make_unique<FolderStoreFiles>(folder.getPath()), application, appBuild, segmentTarget);
    }

    // Fills three segments of four records each and returns the records, with a store whose device reports the free room a test gives it.
    [[nodiscard]] std::vector<std::vector<std::uint8_t>> fillSegments(std::unique_ptr<LocalStore>& store, std::uint64_t availableBytes) const {
        std::vector<std::vector<std::uint8_t>> records;
        for (std::uint64_t seed = 0; seed < 12; ++seed) {
            records.push_back(makeRecord(seed));
        }

        store = std::make_unique<LocalStore>(std::make_unique<test::LimitedStoreFiles>(folder.getPath(), availableBytes), application, kAppBuild, 4 * records[0].size() + 16);
        for (const std::vector<std::uint8_t>& record : records) {
            store->addRecord(key.getId(), record);
        }

        return records;
    }

    // The first segment keeps all of its records, the second one of four and the third none.
    [[nodiscard]] static std::unordered_set<Digest, Digest::Hash> keepSomeRecords(const std::vector<std::vector<std::uint8_t>>& records) {
        std::unordered_set<Digest, Digest::Hash> live;
        for (const std::size_t index : {0U, 1U, 2U, 3U, 5U}) {
            live.insert(idOf(records[index]));
        }

        return live;
    }

    // What a collection retains whatever state the store holds.
    [[nodiscard]] static std::function<LocalStore::Retained(const StoreState&)> retaining(LocalStore::Retained retained) {
        return [retained = std::move(retained)](const StoreState&) { return retained; };
    }

    // A sealed record of random bytes, as a download brings it.
    [[nodiscard]] std::vector<std::uint8_t> makeRecord(std::uint64_t seed, std::size_t size = 4000) const {
        const std::vector<std::uint8_t> plain = test::TestFiles::randomBytes(size, seed);
        std::vector<std::uint8_t> ciphertext;
        const ChunkRecord record = RecordSealer::seal(key, plain, ChunkRecord::identifyContent(plain), ciphertext);
        const ChunkRecord::Header header = record.serialize();
        std::vector<std::uint8_t> bytes(header.begin(), header.end());
        bytes.insert(bytes.end(), ciphertext.begin(), ciphertext.end());
        return bytes;
    }

    [[nodiscard]] static Digest idOf(const std::vector<std::uint8_t>& record) {
        return ChunkRecord::parse(std::span(record).first<ChunkRecord::kHeaderSize>()).storedId;
    }

    [[nodiscard]] std::size_t countSegments() const {
        const std::filesystem::directory_iterator segments(folder.getPath() / "segments");
        return static_cast<std::size_t>(std::distance(std::filesystem::begin(segments), std::filesystem::end(segments)));
    }

    test::TemporaryDirectory folder;
    Digest application = Manifest::identifyApplication("com.haylen.app.tests");
    ContentKey key{test::ReleaseFixture::makeKey(1)};
};

TEST_F(LocalStoreTest, KeepsRecordsAcrossOpenings) {
    const std::vector<std::uint8_t> first = makeRecord(1);
    const std::vector<std::uint8_t> second = makeRecord(2);
    {
        const std::unique_ptr<LocalStore> store = open();
        store->addRecord(key.getId(), first);
        store->addRecord(key.getId(), second);
        store->addRecord(key.getId(), first);
        store->flush();
    }

    const std::unique_ptr<LocalStore> store = open();
    std::vector<std::uint8_t> read;
    Digest keyId;
    ASSERT_TRUE(store->readRecord(idOf(second), read, keyId));
    EXPECT_EQ(read, second);
    EXPECT_EQ(keyId, key.getId());
    EXPECT_TRUE(store->contains(idOf(first)));
    EXPECT_EQ(store->getStatistics().records, 2U);
    EXPECT_FALSE(store->readRecord(idOf(makeRecord(3)), read, keyId));
}

TEST_F(LocalStoreTest, ForgetsRemovedRecords) {
    const std::vector<std::uint8_t> record = makeRecord(1);
    {
        const std::unique_ptr<LocalStore> store = open();
        store->addRecord(key.getId(), record);
        store->removeRecord(idOf(record));
        EXPECT_FALSE(store->contains(idOf(record)));
        store->flush();
    }
    EXPECT_FALSE(open()->contains(idOf(record)));
}

TEST_F(LocalStoreTest, KeepsTheEarlierStateWhenTheNewestSlotTears) {
    const Digest earlier = Digest::of(test::TestFiles::bytes("earlier"));
    const Digest later = Digest::of(test::TestFiles::bytes("later"));
    {
        const std::unique_ptr<LocalStore> store = open();
        // clang-format off
        store->commit([&earlier](StoreState& state) {
            state.active = earlier;
            state.acceptedGeneration = 4;
        });
        // clang-format on
        store->commit([&later](StoreState& state) { state.active = later; });
        EXPECT_EQ(store->getState().active, later);
    }

    // The second commit went to the second slot, and a crash that tears it leaves the first one.
    std::filesystem::resize_file(folder.getPath() / "state-a", 20);
    const std::unique_ptr<LocalStore> store = open();
    EXPECT_EQ(store->getState().active, earlier);
    EXPECT_EQ(store->getState().acceptedGeneration, 4U);
}

TEST_F(LocalStoreTest, DropsATornJournalEntryAndAppendsAfterTheWholeOnes) {
    const std::vector<std::uint8_t> first = makeRecord(1);
    const std::vector<std::uint8_t> second = makeRecord(2);
    {
        const std::unique_ptr<LocalStore> store = open();
        store->addRecord(key.getId(), first);
        store->flush();
    }
    test::TestFiles::append(folder.getPath() / "journal-0", "torn entry");
    {
        const std::unique_ptr<LocalStore> store = open();
        EXPECT_TRUE(store->contains(idOf(first)));
        store->addRecord(key.getId(), second);
        store->flush();
    }

    const std::unique_ptr<LocalStore> store = open();
    EXPECT_TRUE(store->contains(idOf(first)));
    EXPECT_TRUE(store->contains(idOf(second)));
    EXPECT_EQ(std::filesystem::file_size(folder.getPath() / "journal-0"), 2 * StoreEntry::kSize);
}

TEST_F(LocalStoreTest, LosesTheRecordsOfASegmentThatThePlatformEvicted) {
    const std::vector<std::uint8_t> record = makeRecord(1);
    {
        const std::unique_ptr<LocalStore> store = open();
        store->addRecord(key.getId(), record);
        store->flush();
    }
    std::filesystem::remove_all(folder.getPath() / "segments");

    const std::vector<std::uint8_t> later = makeRecord(2, 9000);
    {
        const std::unique_ptr<LocalStore> store = open();
        EXPECT_FALSE(store->contains(idOf(record)));
        store->addRecord(key.getId(), later);
        EXPECT_TRUE(store->contains(idOf(later)));
        store->flush();
    }

    // The journal still names the lost record, which the next run never finds in the bytes of the later one.
    const std::unique_ptr<LocalStore> store = open();
    EXPECT_FALSE(store->contains(idOf(record)));
    EXPECT_TRUE(store->contains(idOf(later)));
}

// The store keeps its files open while the app runs, and iOS and tvOS may empty the caches of an app they suspended.
TEST_F(LocalStoreTest, ForgetsTheRecordsOfASegmentThatThePlatformRemovedWhileTheStoreRan) {
    const std::vector<std::uint8_t> first = makeRecord(1);
    const std::vector<std::uint8_t> second = makeRecord(2);
    const std::unique_ptr<LocalStore> store = open();
    store->addRecord(key.getId(), first);
    store->flush();

    std::filesystem::remove_all(folder.getPath() / "segments");
    EXPECT_EQ(store->forgetLostRecords(), 1U);
    EXPECT_FALSE(store->contains(idOf(first)));

    // A record that downloads again lands in the folder, where the next run finds it.
    store->addRecord(key.getId(), second);
    store->flush();
    std::vector<std::uint8_t> read;
    Digest keyId;
    ASSERT_TRUE(store->readRecord(idOf(second), read, keyId));
    EXPECT_EQ(read, second);
    EXPECT_TRUE(open()->contains(idOf(second)));
}

TEST_F(LocalStoreTest, ForgetsWhatARemovedSegmentHeldBeforeItWritesTheNextRecord) {
    const std::vector<std::uint8_t> first = makeRecord(1);
    const std::vector<std::uint8_t> second = makeRecord(2);
    const std::vector<std::uint8_t> third = makeRecord(3, 9000);
    const std::unique_ptr<LocalStore> store = open();
    store->addRecord(key.getId(), first);
    store->addRecord(key.getId(), second);
    store->flush();

    // A download lands before the store looks for what the platform removed, and its record is longer than the first one of the removed segment.
    std::filesystem::remove_all(folder.getPath() / "segments");
    store->addRecord(key.getId(), third);
    EXPECT_FALSE(store->contains(idOf(first)));
    EXPECT_FALSE(store->contains(idOf(second)));
    EXPECT_EQ(store->forgetLostRecords(), 0U);

    std::vector<std::uint8_t> read;
    Digest keyId;
    ASSERT_TRUE(store->readRecord(idOf(third), read, keyId));
    EXPECT_EQ(read, third);

    store->flush();
    const std::unique_ptr<LocalStore> next = open();
    EXPECT_FALSE(next->contains(idOf(first)));
    EXPECT_FALSE(next->contains(idOf(second)));
    EXPECT_TRUE(next->contains(idOf(third)));
}

TEST_F(LocalStoreTest, StartsANewBuildFromTheContentItShipsAndKeepsTheGenerationItAccepted) {
    {
        const std::unique_ptr<LocalStore> store = open();
        // clang-format off
        store->commit([](StoreState& state) {
            state.active = Digest::of(test::TestFiles::bytes("update"));
            state.acceptedGeneration = 9;
        });
        // clang-format on
    }

    const std::unique_ptr<LocalStore> store = open(kAppBuild + 1);
    EXPECT_TRUE(store->getState().active.isZero());
    EXPECT_EQ(store->getState().acceptedGeneration, 9U);
    EXPECT_EQ(store->getState().appBuild, kAppBuild + 1);
}

TEST_F(LocalStoreTest, OpensEmptyForAnotherApp) {
    {
        const std::unique_ptr<LocalStore> store = open();
        store->commit([](StoreState& state) { state.acceptedGeneration = 9; });
    }
    const LocalStore store(std::make_unique<FolderStoreFiles>(folder.getPath()), Manifest::identifyApplication("com.haylen.app.other"), kAppBuild);
    EXPECT_EQ(store.getState().acceptedGeneration, 0U);
}

TEST_F(LocalStoreTest, CollectsDeadRecordsAndMovesTheLiveRecordsOfMostlyDeadSegments) {
    std::vector<std::vector<std::uint8_t>> records;
    for (std::uint64_t seed = 0; seed < 12; ++seed) {
        records.push_back(makeRecord(seed));
    }

    const std::unique_ptr<LocalStore> store = open(kAppBuild, 4 * records[0].size() + 16);
    for (const std::vector<std::uint8_t>& record : records) {
        store->addRecord(key.getId(), record);
    }

    EXPECT_EQ(countSegments(), 3U);
    const Digest manifest = Digest::of(test::TestFiles::bytes("kept"));
    store->commit(manifest, test::TestFiles::bytes("manifest"), [](StoreState&) {});
    store->commit(Digest::of(test::TestFiles::bytes("dropped")), test::TestFiles::bytes("manifest"), [](StoreState&) {});

    // The first segment keeps all of its records, the second one of four and the third none.
    std::unordered_set<Digest, Digest::Hash> live;
    for (const std::size_t index : {0U, 1U, 2U, 3U, 5U}) {
        live.insert(idOf(records[index]));
    }

    const LocalStore::Collection collection = store->collect(retaining({.records = live, .manifests = {manifest}}), std::atomic<bool>(false));

    EXPECT_EQ(collection.removedRecords, 7U);
    EXPECT_EQ(collection.movedRecords, 1U);
    EXPECT_EQ(countSegments(), 2U);
    EXPECT_TRUE(store->readManifest(manifest).has_value());
    EXPECT_FALSE(store->readManifest(Digest::of(test::TestFiles::bytes("dropped"))).has_value());

    const std::unique_ptr<LocalStore> reopened = open();
    std::vector<std::uint8_t> read;
    Digest keyId;
    for (std::size_t index = 0; index < records.size(); ++index) {
        EXPECT_EQ(reopened->readRecord(idOf(records[index]), read, keyId), live.contains(idOf(records[index])));

        if (live.contains(idOf(records[index]))) {
            EXPECT_EQ(read, records[index]);
        }
    }

    EXPECT_FALSE(std::filesystem::exists(folder.getPath() / "journal-0"));
}

TEST_F(LocalStoreTest, MovesNoRecordsWithoutRoomForThem) {
    std::unique_ptr<LocalStore> store;
    const std::vector<std::vector<std::uint8_t>> records = fillSegments(store, LocalStore::kSafetyMargin);
    const std::unordered_set<Digest, Digest::Hash> live = keepSomeRecords(records);
    const LocalStore::Collection collection = store->collect(retaining({.records = live}), std::atomic<bool>(false));

    // The segment without live records goes, while the mostly dead one stays, since moving its record needs room the device lacks.
    EXPECT_EQ(collection.movedRecords, 0U);
    EXPECT_EQ(countSegments(), 2U);
    std::vector<std::uint8_t> read;
    Digest keyId;
    for (const std::vector<std::uint8_t>& record : records) {
        EXPECT_EQ(store->readRecord(idOf(record), read, keyId), live.contains(idOf(record)));
    }
}

// A page whose memory is full lets go of records while a collection moves others. The records that the app needs for the whole run stay readable where they moved to, and a segment whose record left memory stays whole for a later collection.
TEST_F(LocalStoreTest, CollectsOnAPageWhoseMemoryIsFull) {
    std::vector<std::vector<std::uint8_t>> records;
    for (std::uint64_t seed = 0; seed < 12; ++seed) {
        records.push_back(makeRecord(seed));
    }

    auto files = std::make_unique<test::BrowserStoreFiles>(folder.getPath());
    test::BrowserStoreFiles& browser = *files;
    LocalStore store(std::move(files), application, kAppBuild, 4 * records[0].size() + 16);
    for (const std::vector<std::uint8_t>& record : records) {
        store.addRecord(key.getId(), record);
    }

    // The first two segments keep one record of four each, and the third one, which takes the next records, keeps all of its own.
    std::unordered_set<Digest, Digest::Hash> live;
    for (const std::size_t index : {0U, 4U, 8U, 9U, 10U, 11U}) {
        live.insert(idOf(records[index]));
    }

    store.pin({idOf(records[0])});
    browser.dropUnpinnedOnAppend();
    const LocalStore::Collection collection = store.collect(retaining({.records = live}), std::atomic<bool>(false));
    EXPECT_EQ(collection.removedRecords, 6U);
    EXPECT_TRUE(store.contains(idOf(records[0])));
    for (const Digest& id : live) {
        EXPECT_TRUE(store.holds(id));
    }

    // Nothing that stays readable leaves with the memory that a later download takes.
    store.addRecord(key.getId(), makeRecord(20));
    std::vector<std::uint8_t> read;
    Digest keyId;
    ASSERT_TRUE(store.readRecord(idOf(records[0]), read, keyId));
    EXPECT_EQ(read, records[0]);
    store.flush();
    const std::unique_ptr<LocalStore> reopened = open();
    ASSERT_TRUE(reopened->readRecord(idOf(records[4]), read, keyId));
    EXPECT_EQ(read, records[4]);
}

TEST_F(LocalStoreTest, StopsACollectionAndLeavesTheStoreAsItWas) {
    std::unique_ptr<LocalStore> store;
    const std::vector<std::vector<std::uint8_t>> records = fillSegments(store, std::uint64_t{1} << 40);
    const StoreState before = store->getState();

    try {
        static_cast<void>(store->collect(retaining({.records = keepSomeRecords(records)}), std::atomic<bool>(true)));
        FAIL() << "A stopped collection never switches to a new state.";
    } catch (const Error& error) {
        EXPECT_EQ(error.getCode(), Error::Code::UpdateInterrupted);
    }

    EXPECT_EQ(store->getState().journal, before.journal);
    const std::unique_ptr<LocalStore> reopened = open();
    std::vector<std::uint8_t> read;
    Digest keyId;
    for (const std::vector<std::uint8_t>& record : records) {
        ASSERT_TRUE(reopened->readRecord(idOf(record), read, keyId));
        EXPECT_EQ(read, record);
    }
}

// A collection that loses power while it moves a record, or while it writes the state that switches to its journal, leaves every record of the store where the earlier state finds it.
TEST_F(LocalStoreTest, KeepsEveryRecordWhenACollectionLosesPower) {
    for (const bool duringMove : {true, false}) {
        std::filesystem::remove_all(folder.getPath());
        std::filesystem::create_directories(folder.getPath());
        std::vector<std::vector<std::uint8_t>> records;
        for (std::uint64_t seed = 0; seed < 12; ++seed) {
            records.push_back(makeRecord(seed));
        }

        auto files = std::make_unique<test::CrashingStoreFiles>(folder.getPath());
        test::CrashingStoreFiles& crashing = *files;
        LocalStore store(std::move(files), application, kAppBuild, 4 * records[0].size() + 16);
        for (const std::vector<std::uint8_t>& record : records) {
            store.addRecord(key.getId(), record);
        }

        store.commit([](StoreState&) {});
        const StoreState before = store.getState();

        if (duringMove) {
            crashing.crashOnAppend(0);
        } else {
            crashing.crashOnWrite("state-");
        }

        EXPECT_THROW(static_cast<void>(store.collect(retaining({.records = keepSomeRecords(records)}), std::atomic<bool>(false))), Error);
        EXPECT_TRUE(crashing.hasCrashed());

        const std::unique_ptr<LocalStore> reopened = open();
        EXPECT_EQ(reopened->getState().journal, before.journal);
        std::vector<std::uint8_t> read;
        Digest keyId;
        for (const std::vector<std::uint8_t>& record : records) {
            ASSERT_TRUE(reopened->readRecord(idOf(record), read, keyId)) << (duringMove ? "move" : "state");
            EXPECT_EQ(read, record);
        }
    }
}

TEST_F(LocalStoreTest, KeepsTheStartOfARecordWhoseDownloadStopped) {
    const std::unique_ptr<LocalStore> store = open();
    const Digest shard = Digest::of(test::TestFiles::bytes("shard"));
    const PartialRecord partial{.shardId = shard, .recordOffset = 160, .recordSize = 5000, .validator = "\"v1\"", .bytes = test::TestFiles::randomBytes(1000, 4)};
    store->writePartial(partial);

    const std::vector<PartialRecord> listed = store->listPartials();
    ASSERT_EQ(listed.size(), 1U);
    EXPECT_EQ(listed.front().recordOffset, 160U);
    EXPECT_EQ(listed.front().bytes, partial.bytes);
    EXPECT_EQ(listed.front().validator, "\"v1\"");

    store->removePartial(shard, 160);
    EXPECT_TRUE(store->listPartials().empty());
    EXPECT_FALSE(std::filesystem::exists(folder.getPath() / "staging" / (shard.toHex() + "-160.hpart")));
}

// A staged file that the device damaged, or that holds another record than its name says, goes when a downloader lists what it may resume, so its record downloads whole.
TEST_F(LocalStoreTest, RemovesStagedStartsThatAreDamaged) {
    const std::unique_ptr<LocalStore> store = open();
    const Digest shard = Digest::of(test::TestFiles::bytes("shard"));
    const std::filesystem::path staging = folder.getPath() / "staging";
    store->writePartial({.shardId = shard, .recordOffset = 160, .recordSize = 5000, .validator = "\"v1\"", .bytes = test::TestFiles::randomBytes(1000, 4)});
    store->writePartial({.shardId = shard, .recordOffset = 9000, .recordSize = 5000, .validator = "\"v1\"", .bytes = test::TestFiles::randomBytes(1000, 5)});
    store->writePartial({.shardId = shard, .recordOffset = 20000, .recordSize = 5000, .validator = "\"v1\"", .bytes = test::TestFiles::randomBytes(1000, 6)});
    std::filesystem::resize_file(staging / (shard.toHex() + "-160.hpart"), 30);
    std::filesystem::rename(staging / (shard.toHex() + "-9000.hpart"), staging / (shard.toHex() + "-9001.hpart"));

    const std::vector<PartialRecord> listed = store->listPartials();
    ASSERT_EQ(listed.size(), 1U);
    EXPECT_EQ(listed.front().recordOffset, 20000U);
    EXPECT_FALSE(std::filesystem::exists(staging / (shard.toHex() + "-160.hpart")));
    EXPECT_FALSE(std::filesystem::exists(staging / (shard.toHex() + "-9001.hpart")));
    EXPECT_TRUE(std::filesystem::exists(staging / (shard.toHex() + "-20000.hpart")));
}

TEST(PartialRecordTest, RefusesAValidatorThatIsNoStrongEntityTag) {
    PartialRecord partial{.shardId = Digest::of(test::TestFiles::bytes("shard")), .recordOffset = 160, .recordSize = 5000, .validator = "\"v1\"", .bytes = test::TestFiles::randomBytes(1000, 4)};
    EXPECT_EQ(PartialRecord::parse(partial.write()).validator, "\"v1\"");

    for (const std::string validator : {"v1", "W/\"v1\"", "\"v\r\nRange: bytes=0-\"", "\"v 1\"", "\"v\"1\""}) {
        partial.validator = validator;
        EXPECT_THROW(static_cast<void>(PartialRecord::parse(partial.write())), Error) << validator;
    }
}

TEST(StoreFormatTest, ReadsWhatItWritesAndRefusesTornCopies) {
    const StoreState state{.application = Digest::of(test::TestFiles::bytes("app")), .appBuild = 5, .pending = Digest::of(test::TestFiles::bytes("update")), .channel = "beta", .acceptedGeneration = 7, .journal = 2, .sequence = 11};
    std::vector<std::uint8_t> bytes = state.write();
    EXPECT_EQ(StoreState::parse(bytes), state);
    bytes[40] ^= 1U;
    try {
        static_cast<void>(StoreState::parse(bytes));
        FAIL() << "A torn state parses.";
    } catch (const Error& error) {
        EXPECT_STREQ(error.what(), "The content store of the app is damaged or was not made by this version of Haylen.");
    }

    EXPECT_THROW(static_cast<void>(StoreState::parse(std::span(bytes).first(10))), Error);

    const StoreEntry entry{.storedId = Digest::of(test::TestFiles::bytes("record")), .segment = 3, .offset = 16, .size = 500};
    StoreEntry::Bytes written = entry.write();
    ASSERT_TRUE(StoreEntry::parse(written));
    EXPECT_EQ(StoreEntry::parse(written)->offset, 16U);
    written[70] ^= 1U;
    EXPECT_FALSE(StoreEntry::parse(written));
}

} // namespace haylen::content
