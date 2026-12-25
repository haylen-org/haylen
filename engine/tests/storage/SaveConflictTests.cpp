#include <gtest/gtest.h>

#include <cstddef>
#include <exception>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/storage/CloudSaves.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendProvider.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/SchedulerPump.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::storage {

// A phone and a tablet of one player share a slot through a save backend, whether it compares and stores in one step or not, and no progress goes without the player choosing so.
class SaveConflictTest : public ::testing::TestWithParam<bool> {
  protected:
    // A backend in memory, which another device may reach a moment before an upload and whose answer may get lost on the way.
    class Cloud final : public SaveBackendProvider {
      public:
        explicit Cloud(bool comparing) : compares(comparing) {}

        void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done) override {
            if (const std::function<void()> other = std::exchange(beforeUpload, nullptr)) {
                other();
            }

            if (compares && expected != nameOf(slot)) {
                core::ContractCallback(done).invoke(SaveBackendClient::Done::toC({.code = "conflict", .message = "Another device stored the slot.", .next = nullptr}).header);
                return;
            }

            store(slot, bytes);
            const std::string_view code = std::exchange(losesAnswer, false) ? "networkOffline" : "";
            core::ContractCallback(done).invoke(SaveBackendClient::Done::toC({.code = code, .message = {}, .next = nullptr}).header);
        }

        void downloadSlot(std::string_view slot, HaylenCallback done) override {
            const auto found = stored.find(slot);
            const bool holds = found != stored.end();
            const std::string version = compares ? nameOf(slot) : std::string();
            const std::span<const std::byte> bytes = holds ? std::span<const std::byte>(found->second) : std::span<const std::byte>();
            core::ContractCallback(done).invoke(SaveBackendClient::Downloaded::toC({.found = holds, .bytes = bytes, .version = version, .code = {}, .message = {}, .next = nullptr}).header);
        }

        void removeSlot(std::string_view slot, HaylenCallback done) override {
            stored.erase(std::string(slot));
            core::ContractCallback(done).invoke(SaveBackendClient::Done::toC({}).header);
        }

        void listSlots(HaylenCallback done) override {
            core::ContractCallback(done).invoke(SaveBackendClient::Listed::toC({}).header);
        }

        void store(std::string_view slot, std::span<const std::byte> bytes) {
            stored.insert_or_assign(std::string(slot), std::vector<std::byte>(bytes.begin(), bytes.end()));
            ++uploads;
        }

        std::function<void()> beforeUpload;
        bool losesAnswer = false;
        int uploads = 0;

      private:
        [[nodiscard]] std::string nameOf(std::string_view slot) const {
            return stored.contains(slot) ? "content-" + std::to_string(uploads) : std::string();
        }

        bool compares;
        std::map<std::string, std::vector<std::byte>, std::less<>> stored;
    };

    struct Device {
        Device(core::JobSystem& system, const CloudSaves::Backends& stores) : storage(system, directory.getPath()), slots(storage), cloud(system, storage, slots, stores) {}

        test::TemporaryDirectory directory;
        UserStorage storage;
        SaveSlots slots;
        CloudSaves cloud;
    };

    void SetUp() override {
        backends.start(lifetimes.getClient());
        static_cast<void>(backends.add("test.cloud", cloud.getClient(), lifetimes.create({})));
    }

    // Runs a call of the cloud saves until it answers.
    template <typename T> [[nodiscard]] core::Result<T> wait(const std::function<void(UserStorage::Done<T>)>& call) {
        std::optional<core::Result<T>> outcome;
        call([&outcome](core::Result<T> result) { outcome.emplace(std::move(result)); });
        if (!test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&outcome] { return outcome.has_value(); })) {
            return core::Failure{.message = "The call did not answer."};
        }

        return std::move(*outcome);
    }

    [[nodiscard]] core::Result<CloudSaves::Synced> push(Device& device) {
        return wait<CloudSaves::Synced>([&device](UserStorage::Done<CloudSaves::Synced> done) { device.cloud.push("test.cloud", "hero", std::move(done)); });
    }

    [[nodiscard]] core::Result<CloudSaves::Synced> pull(Device& device) {
        return wait<CloudSaves::Synced>([&device](UserStorage::Done<CloudSaves::Synced> done) { device.cloud.pull("test.cloud", "hero", std::move(done)); });
    }

    // Settles the conflict that the answer told by the choice of the player, whose merged data holds level 9.
    [[nodiscard]] core::Result<CloudSaves::Synced> resolve(Device& device, const CloudSaves::Synced& seen, CloudSaves::Choice choice) {
        const CloudSaves::Resolution resolution{.device = seen.device->id, .cloud = seen.cloud->id, .choice = choice, .data = {{"level", 9}}};
        return wait<CloudSaves::Synced>([&](UserStorage::Done<CloudSaves::Synced> done) { device.cloud.resolve("test.cloud", "hero", resolution, std::move(done)); });
    }

    // The name of the state of an answer, or the code and the sentence of its failure.
    [[nodiscard]] static std::string tell(const core::Result<CloudSaves::Synced>& answer) {
        return answer.isOk() ? std::string(core::EnumNames<SaveSlots::SyncState>::name(answer.getValue().state)) : answer.getFailure().code + ": " + answer.getFailure().message;
    }

    static void save(Device& device, int level) {
        static_cast<void>(device.slots.write("hero", {{"level", level}}));
    }

    [[nodiscard]] static int levelOf(Device& device) {
        const std::optional<core::Json> data = device.slots.read("hero");
        return data ? data->at("level").get<int>() : 0;
    }

    [[nodiscard]] int levelInCloud(Device& reader) {
        const auto read = wait<std::optional<SaveSlots::Stored>>([&reader](UserStorage::Done<std::optional<SaveSlots::Stored>> done) { reader.cloud.readRemote("test.cloud", "hero", std::move(done)); });
        return read.isOk() && read.getValue() ? read.getValue()->data.at("level").get<int>() : 0;
    }

    // Leaves one level on both devices and in the cloud, then plays level 2 on the phone, which pushes it, and level 3 on the tablet, which knows nothing of it.
    void playApart() {
        save(phone, 1);
        ASSERT_EQ(tell(push(phone)), "stored");
        ASSERT_EQ(tell(pull(tablet)), "replaced");
        save(phone, 2);
        save(tablet, 3);
        ASSERT_EQ(tell(push(phone)), "stored");
    }

    // Takes the slot off both devices and out of the cloud.
    void clear() {
        phone.slots.remove("hero");
        tablet.slots.remove("hero");
        static_cast<void>(wait<void>([this](UserStorage::Done<void> done) { phone.cloud.removeRemote("test.cloud", "hero", std::move(done)); }));
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    core::LifetimesService lifetimes{[](const std::exception_ptr& failure) { std::rethrow_exception(failure); }};
    Cloud cloud{GetParam()};
    CloudSaves::Backends backends{"save backend", "cloud.saves", SaveBackendsClient::kName};
    Device phone{jobs, backends};
    Device tablet{jobs, backends};
};

TEST_P(SaveConflictTest, MovesTheSlotOfTheDeviceThatPlayedLastWithoutAsking) {
    save(phone, 1);
    EXPECT_EQ(tell(push(phone)), "stored");
    EXPECT_EQ(tell(push(phone)), "unchanged");
    EXPECT_EQ(tell(pull(tablet)), "replaced");
    save(tablet, 2);
    save(tablet, 3);
    EXPECT_EQ(tell(push(tablet)), "stored");

    // The phone did not play since, so there is nothing to choose, and a pull takes what the tablet played.
    EXPECT_EQ(tell(push(phone)), "behind");
    EXPECT_EQ(levelInCloud(phone), 3);
    EXPECT_EQ(tell(pull(phone)), "replaced");
    EXPECT_EQ(levelOf(phone), 3);
    EXPECT_EQ(tell(pull(phone)), "unchanged");
}

TEST_P(SaveConflictTest, KeepsBothCopiesUntilThePlayerChoseAndThenGoesOnOnBothDevices) {
    const std::vector<std::pair<CloudSaves::Choice, int>> choices{{CloudSaves::Choice::Keep, 3}, {CloudSaves::Choice::Replace, 2}, {CloudSaves::Choice::Merge, 9}};
    for (const auto& [choice, level] : choices) {
        SCOPED_TRACE(level);
        playApart();
        const core::Result<CloudSaves::Synced> conflict = push(tablet);
        ASSERT_EQ(tell(conflict), "conflict");
        ASSERT_EQ(tell(pull(tablet)), "conflict");
        EXPECT_EQ(levelOf(tablet), 3);
        EXPECT_EQ(levelInCloud(tablet), 2);

        EXPECT_EQ(tell(resolve(tablet, conflict.getValue(), choice)), choice == CloudSaves::Choice::Keep ? "stored" : "replaced");
        EXPECT_EQ(levelOf(tablet), level);
        EXPECT_EQ(levelInCloud(tablet), level);

        // The phone takes the choice without another question, and what it plays next reaches the tablet the same way.
        EXPECT_EQ(tell(pull(phone)), "replaced");
        EXPECT_EQ(levelOf(phone), level);
        save(phone, 20);
        EXPECT_EQ(tell(push(phone)), "stored");
        EXPECT_EQ(tell(pull(tablet)), "replaced");
        EXPECT_EQ(levelOf(tablet), 20);
    }
}

TEST_P(SaveConflictTest, AsksAgainWhenACopyChangedWhileThePlayerChose) {
    playApart();
    const core::Result<CloudSaves::Synced> seen = push(tablet);
    ASSERT_EQ(tell(seen), "conflict");
    save(phone, 4);
    ASSERT_EQ(tell(push(phone)), "stored");

    const core::Result<CloudSaves::Synced> again = resolve(tablet, seen.getValue(), CloudSaves::Choice::Keep);
    ASSERT_EQ(tell(again), "conflict");
    EXPECT_EQ(levelInCloud(tablet), 4);
    EXPECT_EQ(levelOf(tablet), 3);
    EXPECT_EQ(tell(resolve(tablet, again.getValue(), CloudSaves::Choice::Keep)), "stored");
    EXPECT_EQ(levelInCloud(tablet), 3);
}

// Another device stores its copy between the comparison and the upload.
TEST_P(SaveConflictTest, LosesNoProgressToAnUploadOfAnotherDeviceInBetween) {
    save(phone, 1);
    ASSERT_EQ(tell(push(phone)), "stored");
    ASSERT_EQ(tell(pull(tablet)), "replaced");
    save(phone, 2);
    save(tablet, 3);
    const std::optional<std::string> fromPhone = phone.slots.exportSlot("hero");
    ASSERT_TRUE(fromPhone.has_value());
    cloud.beforeUpload = [&] { cloud.store("hero", std::as_bytes(std::span(*fromPhone))); };

    // A backend that compares in one step refuses the upload, and one that cannot loses its copy of the phone, whose own slot tells the conflict with its next push.
    EXPECT_EQ(tell(push(tablet)), GetParam() ? "conflict" : "stored");
    EXPECT_EQ(levelInCloud(tablet), GetParam() ? 2 : 3);
    EXPECT_EQ(tell(push(phone)), GetParam() ? "unchanged" : "conflict");
    EXPECT_EQ(levelOf(phone), 2);
}

// The upload reached the backend and its answer did not reach the device, which meets its own copy later.
TEST_P(SaveConflictTest, NeverMeetsItsOwnCopyAsOneOfAnotherDevice) {
    save(phone, 1);
    cloud.losesAnswer = true;
    EXPECT_TRUE(tell(push(phone)).starts_with("networkOffline: "));
    save(phone, 2);
    EXPECT_EQ(tell(push(phone)), "stored");
    EXPECT_EQ(levelInCloud(phone), 2);
}

TEST_P(SaveConflictTest, LeavesACopyOfANewerVersionOfTheAppInTheCloud) {
    playApart();
    const core::Result<CloudSaves::Synced> seen = push(tablet);
    ASSERT_EQ(tell(seen), "conflict");
    phone.slots.setVersion(2);
    save(phone, 5);
    ASSERT_EQ(tell(push(phone)), "stored");
    const int uploads = cloud.uploads;

    for (const core::Result<CloudSaves::Synced>& refused : {push(tablet), pull(tablet), resolve(tablet, seen.getValue(), CloudSaves::Choice::Keep)}) {
        ASSERT_FALSE(refused.isOk());
        EXPECT_EQ(refused.getFailure().code, SaveSlots::NewerVersionError::kCode);
    }

    EXPECT_EQ(cloud.uploads, uploads);
    EXPECT_EQ(levelOf(tablet), 3);
    EXPECT_EQ(levelInCloud(phone), 5);
}

// A game that moves its slots itself settles a conflict with the policy of the import, and the other device follows without asking.
TEST_P(SaveConflictTest, SettlesAConflictOfSlotsThatTheAppMovesItself) {
    save(phone, 2);
    save(tablet, 3);
    const std::string fromPhone = phone.slots.exportSlot("hero").value_or("");
    EXPECT_EQ(tablet.slots.importSlot("hero", fromPhone), SaveSlots::SyncState::Conflict);
    EXPECT_EQ(tablet.slots.importSlot("hero", fromPhone, SaveSlots::ImportPolicy::Keep), SaveSlots::SyncState::Unchanged);
    EXPECT_EQ(levelOf(tablet), 3);
    EXPECT_EQ(phone.slots.importSlot("hero", tablet.slots.exportSlot("hero").value_or("")), SaveSlots::SyncState::Replaced);
    EXPECT_EQ(levelOf(phone), 3);
}

// The player answers the question on both devices before they meet again and keeps another save on each, by the slots that the app moves itself and by a backend.
TEST_P(SaveConflictTest, AsksAgainWhenThePlayerChoseDifferentlyOnBothDevices) {
    using Policy = SaveSlots::ImportPolicy;
    for (const Policy policy : {Policy::Keep, Policy::Replace}) {
        const int onPhone = policy == Policy::Keep ? 2 : 3;
        const int onTablet = policy == Policy::Keep ? 3 : 2;
        for (const bool throughBackend : {false, true}) {
            SCOPED_TRACE(std::string(core::EnumNames<Policy>::name(policy)) + (throughBackend ? " through the backend" : " through imports"));
            playApart();
            const std::string fromPhone = phone.slots.exportSlot("hero").value_or("");
            const std::string fromTablet = tablet.slots.exportSlot("hero").value_or("");
            static_cast<void>(phone.slots.importSlot("hero", fromTablet, policy));
            if (throughBackend) {
                const core::Result<CloudSaves::Synced> conflict = push(tablet);
                ASSERT_EQ(tell(conflict), "conflict");
                ASSERT_TRUE(resolve(tablet, conflict.getValue(), policy == Policy::Keep ? CloudSaves::Choice::Keep : CloudSaves::Choice::Replace).isOk());
                EXPECT_EQ(tell(push(phone)), "conflict");
                EXPECT_EQ(tell(pull(phone)), "conflict");
                EXPECT_EQ(levelInCloud(phone), onTablet);
            } else {
                static_cast<void>(tablet.slots.importSlot("hero", fromPhone, policy));
                EXPECT_EQ(phone.slots.importSlot("hero", tablet.slots.exportSlot("hero").value_or("")), SaveSlots::SyncState::Conflict);
                EXPECT_EQ(tablet.slots.importSlot("hero", phone.slots.exportSlot("hero").value_or("")), SaveSlots::SyncState::Conflict);
            }

            EXPECT_EQ(levelOf(phone), onPhone);
            EXPECT_EQ(levelOf(tablet), onTablet);
            clear();
        }
    }
}

// The backend took the choice and the device stopped before its own write, so it finds the choice with its next pull.
TEST_P(SaveConflictTest, TakesTheChoiceThatReachedTheBackendBeforeTheDeviceStopped) {
    playApart();
    const core::Result<CloudSaves::Synced> conflict = push(tablet);
    ASSERT_EQ(tell(conflict), "conflict");
    cloud.losesAnswer = true;
    ASSERT_TRUE(tell(resolve(tablet, conflict.getValue(), CloudSaves::Choice::Keep)).starts_with("networkOffline: "));

    EXPECT_EQ(tell(pull(tablet)), "replaced");
    EXPECT_EQ(levelOf(tablet), 3);
    EXPECT_EQ(tell(pull(phone)), "replaced");
    EXPECT_EQ(levelOf(phone), 3);
}

INSTANTIATE_TEST_SUITE_P(Backends, SaveConflictTest, ::testing::Bool(), [](const auto& test) { return test.param ? "ThatCompareInOneStep" : "ThatOnlyStore"; });

} // namespace haylen::storage
