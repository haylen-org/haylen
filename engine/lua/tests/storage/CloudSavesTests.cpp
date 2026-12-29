#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendProvider.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::lua::storage {

// Scripts push, pull, list and remove their save slots in the save backends that plugins add, with promises that settle on the frame thread.
class CloudSavesTest : public ::testing::Test {
  protected:
    // A backend that keeps the bytes of each slot in memory and answers at once.
    class MemoryBackend final : public haylen::storage::SaveBackendProvider {
      public:
        void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view, HaylenCallback done) override {
            stored.insert_or_assign(std::string(slot), std::vector<std::byte>(bytes.begin(), bytes.end()));
            core::ContractCallback(done).invoke(haylen::storage::SaveBackendClient::Done::toC({}).header);
        }

        void downloadSlot(std::string_view slot, HaylenCallback done) override {
            const auto found = stored.find(slot);
            const haylen::storage::SaveBackendClient::Downloaded downloaded{.found = found != stored.end(), .bytes = found != stored.end() ? std::span<const std::byte>(found->second) : std::span<const std::byte>(), .version = {}, .code = {}, .message = {}, .next = nullptr};
            core::ContractCallback(done).invoke(haylen::storage::SaveBackendClient::Downloaded::toC(downloaded).header);
        }

        void removeSlot(std::string_view slot, HaylenCallback done) override {
            stored.erase(std::string(slot));
            core::ContractCallback(done).invoke(haylen::storage::SaveBackendClient::Done::toC({}).header);
        }

        void listSlots(HaylenCallback done) override {
            std::vector<core::Variant> names;
            for (const auto& [slot, bytes] : stored) {
                names.push_back(core::Variant::fromString(slot));
            }

            const haylen::storage::SaveBackendClient::Listed listed{.slots = core::Variant::fromList(std::move(names)), .code = {}, .message = {}, .next = nullptr};
            core::ContractCallback(done).invoke(haylen::storage::SaveBackendClient::Listed::toC(listed).header);
        }

        std::map<std::string, std::vector<std::byte>, std::less<>> stored;
    };

    void SetUp() override {
        std::ignore = fixture.engine().getClient<haylen::storage::SaveBackendsClient>().add("test.cloud", backend.getClient(), test::Owners::make(fixture.engine()));
        fixture.runLua("storage = require('haylen.storage') async = require('async')");
    }

    MemoryBackend backend;
    test::LuaFixture fixture;
};

TEST_F(CloudSavesTest, PushesPullsListsAndRemovesSlotsWithPromises) {
    // clang-format off
    fixture.runLua(R"(
        storage.writeSlot('island', {day = 4}, {summary = {place = 'Beach'}})
        async.spawn(function()
            storage.pushSlotAsync('test.cloud', 'island'):await()
            local slots = storage.listRemoteSlotsAsync('test.cloud'):await()
            storage.removeSlot('island')
            local pulled = storage.pullSlotAsync('test.cloud', 'island'):await()
            local missing = storage.pullSlotAsync('test.cloud', 'village'):await()
            storage.removeRemoteSlotAsync('test.cloud', 'island'):await()
            result = #slots .. ' ' .. slots[1].slot .. ' ' .. slots[1].summary.place .. ' ' .. pulled.state .. ' ' .. tostring(missing.cloud) .. ' ' .. storage.readSlot('island').day
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return result") != "nil"; }));
    EXPECT_EQ(fixture.lua("return result"), "1 island Beach replaced nil 4");
    EXPECT_TRUE(backend.stored.empty());
}

// A script reads both copies of a conflict, merges them and settles it with the merged data.
TEST_F(CloudSavesTest, SettlesAConflictWithTheDataThatTheScriptMerged) {
    // clang-format off
    fixture.runLua(R"(
        storage.writeSlot('island', {wood = 4, day = 2}, {summary = {day = 2}})
        async.spawn(function()
            storage.pushSlotAsync('test.cloud', 'island'):await()
            storage.removeSlot('island')
            storage.writeSlot('island', {wood = 1, day = 5}, {summary = {day = 5}})
            local conflict = storage.pushSlotAsync('test.cloud', 'island'):await()
            local device, cloud = storage.readSlot('island'), storage.readRemoteSlotAsync('test.cloud', 'island'):await()
            local merged = {wood = math.max(device.wood, cloud.wood), day = math.max(device.day, cloud.day)}
            local settled = storage.resolveSlotAsync('test.cloud', 'island', conflict, {data = merged, summary = {day = merged.day}}):await()
            local slot = storage.readSlot('island')
            result = table.concat({conflict.state, conflict.device.summary.day, conflict.cloud.summary.day, settled.state, slot.wood, slot.day, settled.cloud.summary.day}, ' ')
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return result") != "nil"; }));
    EXPECT_EQ(fixture.lua("return result"), "conflict 5 2 replaced 4 5 5");
}

TEST_F(CloudSavesTest, RejectsWhatTheDeviceOrTheAppDoesNotHave) {
    // clang-format off
    fixture.runLua(R"(
        storage.pushSlotAsync('test.cloud', 'nobody'):catch(function(failure) result = tostring(failure) end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return result") != "nil"; }));
    EXPECT_NE(fixture.lua("return result").find("The device holds no save slot \"nobody\" to push."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.listRemoteSlotsAsync('test.missing')").find("No save backend is named \"test.missing\". Add the plugin that adds it to the app."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.resolveSlotAsync('test.cloud', 'island', {state = 'conflict'}, 'keep')").find("The conflict to settle is the answer of \"storage.pushSlotAsync\""), std::string::npos);
    EXPECT_NE(fixture.lua("storage.resolveSlotAsync('test.cloud', 'island', {device = {id = 'a'}, cloud = {id = 'b'}}, 'newest')").find("The choice of a conflict must be \"keep\""), std::string::npos);
    EXPECT_NE(fixture.lua("storage.pullSlotAsync('test.cloud', 'island', {when = 1})").find("Unknown option \"when\"."), std::string::npos);
}

} // namespace haylen::lua::storage
