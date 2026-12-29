#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/storage/CloudSaves.hpp"
#include "haylen/storage/CloudSavesClient.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendProvider.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "support/ContractFailure.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::storage {

// A plugin adds a store of save slots outside the device to `haylen.storage.SaveBackends`, and the app pushes, pulls, lists and removes its slots there through `CloudSaves`.
class CloudSavesTest : public ::testing::Test {
  protected:
    // A backend that keeps the bytes of each slot in memory and answers at once, or holds its answers while `holding` is on, as a backend that waits for the network does. It refuses to list with a code alone while `refusing` is on.
    class MemoryBackend final : public SaveBackendProvider {
      public:
        void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view, HaylenCallback done) override {
            stored.insert_or_assign(std::string(slot), std::vector<std::byte>(bytes.begin(), bytes.end()));
            answer(core::ContractCallback(done), SaveBackendClient::Done::toC({}).header);
        }

        void downloadSlot(std::string_view slot, HaylenCallback done) override {
            const auto found = stored.find(slot);
            if (found == stored.end()) {
                answer(core::ContractCallback(done), SaveBackendClient::Downloaded::toC({}).header);
                return;
            }

            answer(core::ContractCallback(done), SaveBackendClient::Downloaded::toC({.found = true, .bytes = found->second, .version = {}, .code = {}, .message = {}, .next = nullptr}).header);
        }

        void removeSlot(std::string_view slot, HaylenCallback done) override {
            if (stored.erase(std::string(slot)) == 0) {
                core::ContractCallback(done).invoke(SaveBackendClient::Done::toC({.code = "notFound", .message = "The slot is not in the cloud.", .next = nullptr}).header);
                return;
            }

            answer(core::ContractCallback(done), SaveBackendClient::Done::toC({}).header);
        }

        void listSlots(HaylenCallback done) override {
            if (refusing) {
                core::ContractCallback(done).invoke(SaveBackendClient::Listed::toC({.slots = {}, .code = "networkOffline", .message = {}, .next = nullptr}).header);
                return;
            }

            std::vector<core::Variant> names;
            for (const auto& [slot, bytes] : stored) {
                names.push_back(core::Variant::fromString(slot));
            }

            const SaveBackendClient::Listed listed{.slots = core::Variant::fromList(std::move(names)), .code = {}, .message = {}, .next = nullptr};
            core::ContractCallback(done).invoke(SaveBackendClient::Listed::toC(listed).header);
        }

        std::map<std::string, std::vector<std::byte>, std::less<>> stored;
        bool holding = false;
        bool refusing = false;
        std::vector<core::ContractCallback> held;

      private:
        void answer(core::ContractCallback done, const HaylenStruct& arguments) {
            if (holding) {
                held.push_back(std::move(done));
                return;
            }

            done.invoke(arguments);
        }
    };

    // What an operation answered, which stays empty until then.
    template <typename T> using Outcome = std::optional<core::Result<T>>;

    void SetUp() override {
        fixture.frames(1);
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
        owner = lifetimes.create({});
        std::ignore = fixture.engine().getClient<SaveBackendsClient>().add("test.cloud", backend.getClient(), owner);
    }

    [[nodiscard]] CloudSaves& getCloudSaves() {
        return fixture.engine().getService<StoragePlugin>().getCloudSaves();
    }

    [[nodiscard]] SaveSlots& getSlots() {
        return fixture.engine().getService<StoragePlugin>().getSaveSlots();
    }

    // Returns the answer of an operation, which keeps what it answered in the outcome.
    template <typename T> [[nodiscard]] static UserStorage::Done<T> collect(std::optional<core::Result<T>>& outcome) {
        return [&outcome](core::Result<T> result) { outcome.emplace(std::move(result)); };
    }

    template <typename T> void playUntilAnswered(const std::optional<core::Result<T>>& outcome) {
        ASSERT_TRUE(fixture.frameUntil([&outcome] { return outcome.has_value(); }));
    }

    MemoryBackend backend;
    test::EngineFixture fixture;
    core::LifetimesClient lifetimes;
    HaylenOwner owner = 0;
};

TEST_F(CloudSavesTest, PushesPullsListsAndRemovesTheSlotsOfTheDevice) {
    getSlots().write("hero", {{"level", 3}}, {{"place", "Forge"}});
    Outcome<CloudSaves::Synced> pushed;
    getCloudSaves().push("test.cloud", "hero", collect(pushed));
    playUntilAnswered(pushed);
    EXPECT_TRUE(pushed->isOk());
    EXPECT_TRUE(backend.stored.contains("hero"));

    // A slot of the cloud tells what a load menu shows, and one that the app cannot read is damaged.
    backend.stored["broken"] = {std::byte{'{'}};
    Outcome<std::vector<SaveSlots::Info>> listed;
    getCloudSaves().listRemote("test.cloud", collect(listed));
    playUntilAnswered(listed);
    ASSERT_TRUE(listed->isOk());
    ASSERT_EQ(listed->getValue().size(), 2U);
    EXPECT_EQ(listed->getValue()[0].slot, "broken");
    EXPECT_TRUE(listed->getValue()[0].damaged);
    EXPECT_EQ(listed->getValue()[1].slot, "hero");
    EXPECT_EQ(listed->getValue()[1].summary, (core::Json{{"place", "Forge"}}));
    EXPECT_EQ(listed->getValue()[1].id, getSlots().getInfo("hero")->id);
    backend.stored.erase("broken");

    // The device loses the slot and pulls it back.
    ASSERT_TRUE(getSlots().remove("hero"));
    Outcome<CloudSaves::Synced> pulled;
    getCloudSaves().pull("test.cloud", "hero", collect(pulled));
    playUntilAnswered(pulled);
    ASSERT_TRUE(pulled->isOk());
    EXPECT_EQ(pulled->getValue().state, SaveSlots::SyncState::Replaced);
    EXPECT_EQ(getSlots().read("hero"), (core::Json{{"level", 3}}));

    // A slot that the backend lacks leaves the device as it is.
    Outcome<CloudSaves::Synced> missing;
    getCloudSaves().pull("test.cloud", "village", collect(missing));
    playUntilAnswered(missing);
    ASSERT_TRUE(missing->isOk());
    EXPECT_FALSE(missing->getValue().cloud.has_value());

    Outcome<void> removed;
    getCloudSaves().removeRemote("test.cloud", "hero", collect(removed));
    playUntilAnswered(removed);
    EXPECT_TRUE(removed->isOk());
    EXPECT_TRUE(backend.stored.empty());
    EXPECT_TRUE(getSlots().read("hero").has_value());
}

// A plugin of any language moves the slots of the app and settles their conflicts through the service of the contract, in the backends that other plugins added.
TEST_F(CloudSavesTest, APluginMovesTheSlotsThroughTheContract) {
    getSlots().write("hero", {{"level", 3}});
    const auto cloud = fixture.engine().getClient<CloudSavesClient>();
    std::vector<std::string> answers;
    CloudSavesClient::Resolution merge{.slot = "hero", .choice = CloudSavesClient::Choice::Merge, .data = R"({"level":9})"};
    std::string device;
    std::string copy;
    // clang-format off
    const auto hearSynced = [&] {
        return core::ContractCallback::make<CloudSavesClient::Synced>([&](const CloudSavesClient::Synced& synced) {
            answers.emplace_back(core::EnumNames<SaveSlotsClient::SyncState>::name(synced.state));
            device = synced.device.id;
            copy = synced.cloud.id;
        });
    };
    // clang-format on
    const auto hearDone = [&answers] { return core::ContractCallback::make<SaveBackendClient::Done>([&answers](const SaveBackendClient::Done& done) { answers.push_back("done " + std::string(done.code)); }); };
    const auto waitFor = [&](std::size_t count) { return fixture.frameUntil([&answers, count] { return answers.size() == count; }); };

    cloud.push("test.cloud", "hero", 0, hearSynced());
    ASSERT_TRUE(waitFor(1));
    // clang-format off
    cloud.list("test.cloud", 0, core::ContractCallback::make<CloudSavesClient::Listing>([&answers](const CloudSavesClient::Listing& listing) {
        for (const HaylenStorageSaveSlotsInfo& slot : listing.slots) {
            answers.emplace_back(core::ContractValues::fromC(slot.slot));
        }
    }));
    // clang-format on
    ASSERT_TRUE(waitFor(2));

    ASSERT_TRUE(getSlots().remove("hero"));
    cloud.pull("test.cloud", "hero", 0, hearSynced());
    ASSERT_TRUE(waitFor(3));
    EXPECT_EQ(getSlots().read("hero"), (core::Json{{"level", 3}}));

    // A slot that starts over knows nothing of the one in the cloud.
    ASSERT_TRUE(getSlots().remove("hero"));
    getSlots().write("hero", {{"level", 1}});
    cloud.push("test.cloud", "hero", 0, hearSynced());
    ASSERT_TRUE(waitFor(4));
    merge.device = device;
    merge.cloud = copy;
    cloud.resolve("test.cloud", merge, hearSynced());
    ASSERT_TRUE(waitFor(5));
    EXPECT_EQ(getSlots().read("hero"), (core::Json{{"level", 9}}));
    cloud.readRemote("test.cloud", "hero", 0, core::ContractCallback::make<SaveSlotsClient::Loaded>([&answers](const SaveSlotsClient::Loaded& loaded) { answers.emplace_back(loaded.data); }));
    ASSERT_TRUE(waitFor(6));

    cloud.remove("test.cloud", "hero", 0, hearDone());
    ASSERT_TRUE(waitFor(7));
    cloud.remove("test.cloud", "hero", 0, hearDone());
    ASSERT_TRUE(waitFor(8));
    EXPECT_EQ(answers, (std::vector<std::string>{"stored", "hero", "replaced", "conflict", "replaced", R"({"level":9})", "done ", "done notFound"}));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { cloud.push("test.missing", "hero", 0, hearSynced()); }), "notFound");
}

TEST_F(CloudSavesTest, AnswersTheFailuresOfTheSlotAndOfTheBackendWithTheirCodeAndSentence) {
    Outcome<CloudSaves::Synced> pushed;
    getCloudSaves().push("test.cloud", "nobody", collect(pushed));
    playUntilAnswered(pushed);
    ASSERT_FALSE(pushed->isOk());
    EXPECT_EQ(pushed->getFailure().message, "The device holds no save slot \"nobody\" to push.");

    Outcome<void> removed;
    getCloudSaves().removeRemote("test.cloud", "nobody", collect(removed));
    playUntilAnswered(removed);
    ASSERT_FALSE(removed->isOk());
    EXPECT_EQ(removed->getFailure().code, "notFound");
    EXPECT_EQ(removed->getFailure().message, "The save backend \"test.cloud\" could not remove the save slot \"nobody\". The slot is not in the cloud.");

    // A backend that gives no sentence leaves its code in the one that the person reads.
    backend.refusing = true;
    Outcome<std::vector<SaveSlots::Info>> listed;
    getCloudSaves().listRemote("test.cloud", collect(listed));
    playUntilAnswered(listed);
    ASSERT_FALSE(listed->isOk());
    EXPECT_EQ(listed->getFailure().code, "networkOffline");
    EXPECT_EQ(listed->getFailure().message, "The save backend \"test.cloud\" could not list its save slots. A plugin failed with the code \"networkOffline\" and gave no reason.");

    Outcome<std::vector<SaveSlots::Info>> unknown;
    EXPECT_THROW(getCloudSaves().listRemote("test.missing", collect(unknown)), std::invalid_argument);
    EXPECT_FALSE(unknown.has_value());
}

// A backend that leaves before it answers fails the operation, and its late answer reaches nothing.
TEST_F(CloudSavesTest, FailsTheOperationsOfABackendThatLeftBeforeItAnswered) {
    getSlots().write("hero", {{"level", 1}});
    backend.holding = true;
    Outcome<CloudSaves::Synced> pushed;
    getCloudSaves().push("test.cloud", "hero", collect(pushed));
    ASSERT_TRUE(fixture.frameUntil([this] { return !backend.held.empty(); }));
    EXPECT_FALSE(pushed.has_value());

    lifetimes.end(owner);
    playUntilAnswered(pushed);
    ASSERT_FALSE(pushed->isOk());
    EXPECT_EQ(pushed->getFailure().message, "The save backend \"test.cloud\" was removed before it answered.");

    pushed.reset();
    backend.held.front().invoke(SaveBackendClient::Downloaded::toC({}).header);
    EXPECT_FALSE(pushed.has_value());
}

} // namespace haylen::storage
