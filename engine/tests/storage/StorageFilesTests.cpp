#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/storage/FileCodecClient.hpp"
#include "haylen/storage/FileCodecProvider.hpp"
#include "haylen/storage/FilesClient.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/ContractFailure.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/PluginPackage.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestApplication.hpp"

namespace haylen::storage {

// Plugins and language runtimes keep files and save slots through the contract, and a plugin encodes everything that the storage writes, such as one that encrypts the saves.
class StorageFilesTest : public ::testing::Test {
  protected:
    // Turns every bit of a file around behind a mark, returns the files without the mark as they are, refuses a file that somebody changed and reads nothing while the system keeps its key.
    class Codec final : public core::Plugin, public FileCodecProvider {
      public:
        explicit Codec(std::shared_ptr<const std::atomic<bool>> systemKeepsKey = std::make_shared<std::atomic<bool>>(false)) : keyless(std::move(systemKeepsKey)) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.codec");
            definition.provide(FileCodecClient::kName, FileCodecProvider::getObject());
        }

        void encode(std::string_view, std::span<const std::byte> bytes, HaylenSink output) override {
            write(std::as_bytes(std::span(kMark)), output);
            write(turn(bytes), output);
        }

        void decode(std::string_view, std::span<const std::byte> bytes, HaylenSink output) override {
            if (*keyless) {
                throw core::ContractError(HAYLEN_RESULT_FAILED, "The system keeps the key until the person unlocks the device.");
            }

            if (std::ranges::equal(bytes, std::as_bytes(std::span(kChanged)))) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "Somebody changed the file.");
            }

            const bool marked = bytes.size() >= kMark.size() && std::ranges::equal(bytes.first(kMark.size()), std::as_bytes(std::span(kMark)));
            if (!marked) {
                write(bytes, output);
                return;
            }

            write(turn(bytes.subspan(kMark.size())), output);
        }

        static constexpr std::string_view kChanged = "changed";

      private:
        static constexpr std::string_view kMark = "turned:";

        [[nodiscard]] static std::vector<std::byte> turn(std::span<const std::byte> bytes) {
            std::vector<std::byte> turned(bytes.size());
            std::ranges::transform(bytes, turned.begin(), [](std::byte value) { return ~value; });
            return turned;
        }

        static void write(std::span<const std::byte> bytes, HaylenSink output) {
            const HaylenStorageFileCodecChunk chunk = FileCodecClient::Chunk::toC({.bytes = bytes});
            output.write(output.user, &chunk);
        }

        std::shared_ptr<const std::atomic<bool>> keyless;
    };

    [[nodiscard]] static std::string readRaw(test::EngineFixture& fixture, std::string_view path) {
        std::ifstream stream(fixture.engine().getStorage().getRoot() / path, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    static constexpr std::string_view kManifest = R"({"name": "Files", "identifier": "com.haylen.app.files"})";
};

TEST_F(StorageFilesTest, APluginKeepsFilesAndSlots) {
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}});
    fixture.frames(1);
    const auto files = fixture.engine().getClient<FilesClient>();
    const auto slots = fixture.engine().getClient<SaveSlotsClient>();
    std::vector<std::string> answers;
    const auto hearFile = [&answers] { return core::ContractCallback::make<FilesClient::Content>([&answers](const FilesClient::Content& content) { answers.push_back(content.found ? std::string(reinterpret_cast<const char*>(content.bytes.data()), content.bytes.size()) : "missing"); }); };

    files.write("replays/last.bin", std::as_bytes(std::span(std::string_view("jump"))), {.durable = true}, {});
    files.read("replays/last.bin", 0, hearFile());
    files.read("replays/first.bin", 0, hearFile());
    ASSERT_TRUE(fixture.frameUntil([&answers] { return answers.size() == 2; }));
    EXPECT_EQ(answers, (std::vector<std::string>{"jump", "missing"}));

    slots.write({.slot = "hero", .data = R"({"level":3})", .summary = R"({"title":"Hero"})"}, {});
    std::string loaded;
    std::vector<std::string> listed;
    slots.read("hero", 0, core::ContractCallback::make<SaveSlotsClient::Loaded>([&loaded](const SaveSlotsClient::Loaded& answer) { loaded = answer.data; }));
    // clang-format off
    slots.list(0, core::ContractCallback::make<SaveSlotsClient::Listing>([&listed](const SaveSlotsClient::Listing& answer) {
        for (const HaylenStorageSaveSlotsInfo& item : answer.slots) {
            const SaveSlotsClient::Info info = SaveSlotsClient::Info::fromC(item);
            listed.push_back(std::string(info.slot) + " " + std::string(info.summary));
        }
    }));
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&listed] { return !listed.empty(); }));
    EXPECT_EQ(loaded, R"({"level":3})");
    EXPECT_EQ(listed, std::vector<std::string>{R"(hero {"title":"Hero"})"});

    // The end of the owner drops an answer, while a path outside the storage fails at once.
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    files.read("replays/last.bin", owner, hearFile());
    lifetimes.end(owner);
    files.read("replays/first.bin", 0, hearFile());
    ASSERT_TRUE(fixture.frameUntil([&answers] { return answers.size() == 3; }));
    EXPECT_EQ(answers.back(), "missing");
    EXPECT_THROW(files.read("../other/save.bin", 0, hearFile()), core::ContractError);
    EXPECT_THROW(slots.write({.slot = "hero", .data = "{"}, {}), core::ContractError);
}

// A plugin that shares a save hands on the bytes of its slot, and bytes that were cut short on the way leave the slot of the device as it was.
TEST_F(StorageFilesTest, APluginExportsAndImportsASlotAsBytes) {
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}});
    fixture.frames(1);
    const auto slots = fixture.engine().getClient<SaveSlotsClient>();
    SaveSlots& saves = fixture.engine().getService<StoragePlugin>().getSaveSlots();
    saves.write("hero", {{"level", 3}});

    std::vector<std::byte> bytes;
    slots.exportSlot("hero", 0, core::ContractCallback::make<SaveSlotsClient::Exported>([&bytes](const SaveSlotsClient::Exported& answer) { bytes.assign(answer.bytes.begin(), answer.bytes.end()); }));
    ASSERT_TRUE(fixture.frameUntil([&bytes] { return !bytes.empty(); }));

    std::vector<std::string> answers;
    const auto hearImport = [&answers] { return core::ContractCallback::make<SaveSlotsClient::Imported>([&answers](const SaveSlotsClient::Imported& answer) { answers.push_back(answer.code.empty() ? std::string(core::EnumNames<SaveSlotsClient::SyncState>::name(answer.state)) : std::string(answer.code)); }); };
    slots.importSlot("friend", bytes, SaveSlotsClient::ImportPolicy::Replace, 0, hearImport());
    slots.importSlot("friend", std::span(bytes).first(bytes.size() / 2), SaveSlotsClient::ImportPolicy::Replace, 0, hearImport());
    ASSERT_TRUE(fixture.frameUntil([&answers] { return answers.size() == 2; }));
    EXPECT_EQ(answers, (std::vector<std::string>{"replaced", "failed"}));
    EXPECT_EQ(saves.read("friend"), (core::Json{{"level", 3}}));
}

TEST_F(StorageFilesTest, ACodecEncodesWhatTheStorageWritesAndReadsTheFilesOfBefore) {
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}}, std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) { set.add(std::make_unique<Codec>()); }));
    fixture.frames(1);
    UserStorage& storage = fixture.engine().getStorage();
    storage.writeText("notes.txt", "secret plan");
    EXPECT_EQ(storage.readText("notes.txt"), "secret plan");
    EXPECT_EQ(readRaw(fixture, "notes.txt").find("secret"), std::string::npos);

    std::ofstream(storage.getRoot() / "old.txt", std::ios::binary) << "from before";
    EXPECT_EQ(storage.readText("old.txt"), "from before");
    EXPECT_EQ(fixture.engine().getPackage().readAssetText("storage://notes.txt"), "secret plan");
}

// A slot whose file somebody changed is a damaged one, so its backup takes its place and the other slots and the next write go on.
TEST_F(StorageFilesTest, ASlotThatTheCodecRefusesReadsItsBackup) {
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}}, std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) { set.add(std::make_unique<Codec>()); }));
    fixture.frames(1);
    SaveSlots& saves = fixture.engine().getService<StoragePlugin>().getSaveSlots();
    const std::filesystem::path folder = fixture.engine().getStorage().getRoot() / "saves";
    saves.write("hero", {{"level", 1}});
    saves.write("hero", {{"level", 2}});
    std::ofstream(folder / "hero.json", std::ios::binary | std::ios::trunc) << Codec::kChanged;
    EXPECT_EQ(saves.read("hero"), (core::Json{{"level", 1}}));

    std::ofstream(folder / "hero.backup.json", std::ios::binary | std::ios::trunc) << Codec::kChanged;
    const std::vector<SaveSlots::Info> listed = saves.list();
    ASSERT_EQ(listed.size(), 1U);
    EXPECT_TRUE(listed.front().damaged);

    saves.write("hero", {{"level", 3}});
    EXPECT_EQ(saves.read("hero"), (core::Json{{"level", 3}}));
}

// A codec without its key says nothing about the file, so no save is written over until the key is back.
TEST_F(StorageFilesTest, ASlotThatTheCodecCannotReadNowStaysAsItIs) {
    const auto keyless = std::make_shared<std::atomic<bool>>(false);
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}}, std::make_unique<test::TestApplication>(nullptr, [keyless](core::PluginSet& set) { set.add(std::make_unique<Codec>(keyless)); }));
    fixture.frames(1);
    SaveSlots& saves = fixture.engine().getService<StoragePlugin>().getSaveSlots();
    saves.write("hero", {{"level", 1}});
    saves.write("hero", {{"level", 2}});
    *keyless = true;
    EXPECT_THROW(static_cast<void>(saves.read("hero")), core::ContractError);
    EXPECT_THROW(static_cast<void>(saves.list()), core::ContractError);
    EXPECT_THROW(static_cast<void>(saves.write("hero", {{"level", 0}})), core::ContractError);

    *keyless = false;
    EXPECT_EQ(saves.read("hero"), (core::Json{{"level", 2}}));
}

// An app that starts before the codec has its key goes on with defaults, and what the person chose in earlier runs survives its saves.
TEST_F(StorageFilesTest, PreferencesThatTheCodecCannotReadNowAreNotReplaced) {
    const test::TemporaryDirectory directory;
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    UserStorage storage(jobs, directory.getPath());
    const auto keyless = std::make_shared<std::atomic<bool>>(false);
    Codec codec(keyless);
    storage.setCodec(codec.getClient());
    Preferences chosen(storage);
    chosen.set("audio.music", 0.5);
    chosen.set("name", "Ana");
    chosen.set("tips", {{"seen", 3}});
    chosen.set("window", {{"width", 800}, {"height", 600}});
    chosen.save();

    *keyless = true;
    Preferences started(storage);
    EXPECT_THROW(started.load(), core::ContractError);
    started.set("audio.effects", 0.25);
    started.remove("tips");
    started.set("window", {{"width", 1024}});
    EXPECT_THROW(started.save(), core::ContractError);

    *keyless = false;
    started.save();
    Preferences later(storage);
    later.load();
    EXPECT_EQ(later.getValues(), (core::Json{{"audio", {{"music", 0.5}, {"effects", 0.25}}}, {"name", "Ana"}, {"window", {{"width", 1024}}}}));
}

TEST_F(StorageFilesTest, AnAddressReadsAFileOfTheStorageAsAnAsset) {
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}});
    fixture.frames(1);
    const io::Package& package = fixture.engine().getPackage();
    fixture.engine().getStorage().writeText("replays/last.txt", "jump");
    EXPECT_EQ(package.readAssetText("storage://replays/last.txt"), "jump");
    EXPECT_EQ(package.listAssets("storage://replays"), std::vector<std::string>{"storage://replays/last.txt"});
    EXPECT_FALSE(package.assetExists("storage://replays/first.txt"));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(package.readAssetText("storage://replays/first.txt")); }), "notFound");

    // An address never leaves the storage.
    for (const std::string_view address : {"storage://../other/save.txt", "storage://replays/../../save.txt", "storage:///etc/hosts", "storage://C:/save.txt", "storage://replays%2F..%2Fsave.txt", "storage://replays%5clast.txt"}) {
        EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(package.readAssetText(address)); }), "invalid") << address;
    }

    // The scheme belongs to the storage, whose name a plugin that asks for it reads.
    io::MemoryPackage files{"other-storage", {}};
    test::PluginPackage other{files};
    try {
        fixture.engine().getClient<io::FileSystemsClient>().add("storage", "other-storage", other.getClient(), test::Owners::make(fixture.engine()));
        FAIL() << "A plugin took the scheme of the storage.";
    } catch (const core::ContractError& error) {
        EXPECT_NE(std::string(error.what()).find("\"haylen.storage\""), std::string::npos) << error.what();
    }
}

TEST_F(StorageFilesTest, AnAddressFollowsNoLinkOutOfTheStorage) {
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}});
    fixture.frames(1);
    const io::Package& package = fixture.engine().getPackage();
    const test::TemporaryDirectory outside;
    outside.write("diary.txt", "private");
    UserStorage& storage = fixture.engine().getStorage();
    storage.writeText("notes.txt", "mine");
    std::error_code error;
    std::filesystem::create_symlink(outside.getPath() / "diary.txt", storage.getRoot() / "diary.txt", error);
    if (error) {
        GTEST_SKIP() << "The system lets this account make no symbolic link.";
    }

    EXPECT_FALSE(package.assetExists("storage://diary.txt"));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(package.readAssetText("storage://diary.txt")); }), "invalid");
    EXPECT_EQ(package.listAssets("storage://"), std::vector<std::string>{"storage://notes.txt"});
}

} // namespace haylen::storage
