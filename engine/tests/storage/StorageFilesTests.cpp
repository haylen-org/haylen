#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/storage/FileCodecClient.hpp"
#include "haylen/storage/FileCodecProvider.hpp"
#include "haylen/storage/FilesClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::storage {

// Plugins and language runtimes keep files and save slots through the contract, and a plugin encodes everything that the storage writes, such as one that encrypts the saves.
class FilesServiceTest : public ::testing::Test {
  protected:
    // Turns every bit of a file around behind a mark, and returns the files without the mark as they are.
    class Codec final : public core::Plugin, public FileCodecProvider {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.codec");
            definition.provide(FileCodecClient::kName, FileCodecProvider::getObject());
        }

        void encode(std::string_view, std::span<const std::byte> bytes, HaylenSink output) override {
            write(std::as_bytes(std::span(kMark)), output);
            write(turn(bytes), output);
        }

        void decode(std::string_view, std::span<const std::byte> bytes, HaylenSink output) override {
            const bool marked = bytes.size() >= kMark.size() && std::ranges::equal(bytes.first(kMark.size()), std::as_bytes(std::span(kMark)));
            if (!marked) {
                write(bytes, output);
                return;
            }

            write(turn(bytes.subspan(kMark.size())), output);
        }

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
    };

    [[nodiscard]] static std::string readRaw(test::EngineFixture& fixture, std::string_view path) {
        std::ifstream stream(fixture.engine().getStorage().getRoot() / path, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    static constexpr std::string_view kManifest = R"({"name": "Files", "identifier": "com.haylen.app.files"})";
};

TEST_F(FilesServiceTest, APluginKeepsFilesAndSlots) {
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

TEST_F(FilesServiceTest, ACodecEncodesWhatTheStorageWritesAndReadsTheFilesOfBefore) {
    test::EngineFixture fixture({{"haylen.json", std::string(kManifest)}}, std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) { set.add(std::make_unique<Codec>()); }));
    fixture.frames(1);
    UserStorage& storage = fixture.engine().getStorage();
    storage.writeText("notes.txt", "secret plan");
    EXPECT_EQ(storage.readText("notes.txt"), "secret plan");
    EXPECT_EQ(readRaw(fixture, "notes.txt").find("secret"), std::string::npos);

    std::ofstream(storage.getRoot() / "old.txt", std::ios::binary) << "from before";
    EXPECT_EQ(storage.readText("old.txt"), "from before");
}

} // namespace haylen::storage
