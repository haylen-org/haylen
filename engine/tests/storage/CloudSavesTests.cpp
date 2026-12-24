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
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/storage/CloudSaves.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendProvider.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::storage {

// A plugin adds a store of save slots outside the device to `haylen.storage.SaveBackends`, and the app pushes, pulls, lists and removes its slots there through `CloudSaves`.
class CloudSavesTest : public ::testing::Test {
  protected:
    // A backend that keeps the bytes of each slot in memory and answers at once, or holds its answers while `holding` is on, as a backend that waits for the network does.
    class MemoryBackend final : public SaveBackendProvider {
      public:
        void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, HaylenCallback done) override {
            stored.insert_or_assign(std::string(slot), std::vector<std::byte>(bytes.begin(), bytes.end()));
            answer(core::ContractCallback(done), SaveBackendClient::Done::toC({}).header);
        }

        void downloadSlot(std::string_view slot, HaylenCallback done) override {
            const auto found = stored.find(slot);
            if (found == stored.end()) {
                answer(core::ContractCallback(done), SaveBackendClient::Downloaded::toC({}).header);
                return;
            }

            answer(core::ContractCallback(done), SaveBackendClient::Downloaded::toC({.found = true, .bytes = found->second, .code = {}, .message = {}, .next = nullptr}).header);
        }

        void removeSlot(std::string_view slot, HaylenCallback done) override {
            if (stored.erase(std::string(slot)) == 0) {
                core::ContractCallback(done).invoke(SaveBackendClient::Done::toC({.code = "notFound", .message = "The slot is not in the cloud.", .next = nullptr}).header);
                return;
            }

            answer(core::ContractCallback(done), SaveBackendClient::Done::toC({}).header);
        }

        void listSlots(HaylenCallback done) override {
            std::vector<core::Variant> names;
            for (const auto& [slot, bytes] : stored) {
                names.push_back(core::Variant::fromString(slot));
            }

            const SaveBackendClient::Listed listed{.slots = core::Variant::fromList(std::move(names)), .code = {}, .message = {}, .next = nullptr};
            core::ContractCallback(done).invoke(SaveBackendClient::Listed::toC(listed).header);
        }

        std::map<std::string, std::vector<std::byte>, std::less<>> stored;
        bool holding = false;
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
    getSlots().write("hero", {{"level", 3}});
    Outcome<void> pushed;
    getCloudSaves().push("test.cloud", "hero", collect(pushed));
    playUntilAnswered(pushed);
    EXPECT_TRUE(pushed->isOk());
    EXPECT_TRUE(backend.stored.contains("hero"));

    Outcome<std::vector<std::string>> listed;
    getCloudSaves().listRemote("test.cloud", collect(listed));
    playUntilAnswered(listed);
    ASSERT_TRUE(listed->isOk());
    EXPECT_EQ(listed->getValue(), std::vector<std::string>{"hero"});

    // The device loses the slot and pulls it back by the policy that replaces it.
    ASSERT_TRUE(getSlots().remove("hero"));
    Outcome<bool> pulled;
    getCloudSaves().pull("test.cloud", "hero", SaveSlots::ImportPolicy::Replace, collect(pulled));
    playUntilAnswered(pulled);
    ASSERT_TRUE(pulled->isOk());
    EXPECT_TRUE(pulled->getValue());
    EXPECT_EQ(getSlots().read("hero"), (core::Json{{"level", 3}}));

    // A slot that the backend lacks leaves the device as it is.
    Outcome<bool> missing;
    getCloudSaves().pull("test.cloud", "village", SaveSlots::ImportPolicy::Replace, collect(missing));
    playUntilAnswered(missing);
    ASSERT_TRUE(missing->isOk());
    EXPECT_FALSE(missing->getValue());

    Outcome<void> removed;
    getCloudSaves().removeRemote("test.cloud", "hero", collect(removed));
    playUntilAnswered(removed);
    EXPECT_TRUE(removed->isOk());
    EXPECT_TRUE(backend.stored.empty());
    EXPECT_TRUE(getSlots().read("hero").has_value());
}

TEST_F(CloudSavesTest, AnswersTheFailuresOfTheSlotAndOfTheBackendWithTheirCodeAndSentence) {
    Outcome<void> pushed;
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

    Outcome<std::vector<std::string>> unknown;
    EXPECT_THROW(getCloudSaves().listRemote("test.missing", collect(unknown)), std::invalid_argument);
    EXPECT_FALSE(unknown.has_value());
}

// A backend that leaves before it answers fails the operation, and its late answer reaches nothing.
TEST_F(CloudSavesTest, FailsTheOperationsOfABackendThatLeftBeforeItAnswered) {
    getSlots().write("hero", {{"level", 1}});
    backend.holding = true;
    Outcome<void> pushed;
    getCloudSaves().push("test.cloud", "hero", collect(pushed));
    ASSERT_TRUE(fixture.frameUntil([this] { return !backend.held.empty(); }));
    EXPECT_FALSE(pushed.has_value());

    lifetimes.end(owner);
    playUntilAnswered(pushed);
    ASSERT_FALSE(pushed->isOk());
    EXPECT_EQ(pushed->getFailure().message, "The save backend \"test.cloud\" was removed before it answered.");

    pushed.reset();
    backend.held.front().invoke(SaveBackendClient::Done::toC({}).header);
    EXPECT_FALSE(pushed.has_value());
}

} // namespace haylen::storage
