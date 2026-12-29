#include <gtest/gtest.h>

#include <atomic>
#include <future>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/ResumeState.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/SchedulerPump.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::storage {

// The asynchronous operations of the storage run on the I/O pool one at a time and answer on the frame thread, so a C++ app saves and loads without waiting for the disk.
class AsyncStorageTest : public ::testing::Test {
  protected:
    // Polls the event loop of the job system, as the frames do, until the flag turns on, and fails the test once the bound of the pump passed, since a poll returns at once when nothing is ready and a durable write takes as long as the disk.
    void pollUntil(const bool& flag) {
        ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&flag] { return flag; }));
    }

    test::TemporaryDirectory directory;
    std::atomic<int> persisted = 0;
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    UserStorage storage{jobs, directory.getPath(), [this] { ++persisted; }};
    const std::thread::id frameThread = std::this_thread::get_id();
};

TEST_F(AsyncStorageTest, SavesAndLoadsFilesAndSlotsWithAnswersOnTheFrameThread) {
    bool written = false;
    bool read = false;
    std::optional<core::Json> profile;
    // clang-format off
    std::ignore = storage.writeJsonAsync("profile.json", {{"name", "Ada"}}, [this, &written, &read](const core::Result<void>& result) {
        EXPECT_TRUE(result.isOk()) << result.getFailure().message;
        EXPECT_EQ(std::this_thread::get_id(), frameThread);
        EXPECT_FALSE(read);
        written = true;
    });
    std::ignore = storage.readJsonAsync("profile.json", [&profile, &read](core::Result<core::Json> result) {
        read = true;
        ASSERT_TRUE(result.isOk()) << result.getFailure().message;
        profile = std::move(result).getValue();
    });
    // clang-format on
    pollUntil(read);
    EXPECT_TRUE(written);
    ASSERT_TRUE(profile.has_value());
    EXPECT_EQ(*profile, (core::Json{{"name", "Ada"}}));

    SaveSlots slots(storage);
    std::optional<SaveSlots::Info> saved;
    std::optional<core::Json> loaded;
    std::vector<SaveSlots::Info> listed;
    bool listedAll = false;
    const int persistedBefore = persisted.load();
    // clang-format off
    std::ignore = slots.writeAsync("hero", {{"level", 3}}, {{"title", "Hero"}}, [&saved](core::Result<SaveSlots::Info> result) {
        ASSERT_TRUE(result.isOk()) << result.getFailure().message;
        saved = std::move(result).getValue();
    });
    std::ignore = slots.readAsync("hero", [&loaded](core::Result<std::optional<core::Json>> result) {
        ASSERT_TRUE(result.isOk()) << result.getFailure().message;
        loaded = std::move(result).getValue();
    });
    std::ignore = slots.listAsync([&listed, &listedAll](core::Result<std::vector<SaveSlots::Info>> result) {
        ASSERT_TRUE(result.isOk()) << result.getFailure().message;
        listed = std::move(result).getValue();
        listedAll = true;
    });
    // clang-format on
    pollUntil(listedAll);
    ASSERT_TRUE(saved.has_value());
    EXPECT_EQ(loaded, (core::Json{{"level", 3}}));
    ASSERT_EQ(listed.size(), 1U);
    EXPECT_EQ(listed[0].summary, (core::Json{{"title", "Hero"}}));

    // A durable operation commits the user storage on the I/O pool before it answers.
    EXPECT_EQ(persisted.load(), persistedBefore + 1);
}

// The preferences and the resume state copy what they write when the call is made, so what the app changes afterwards never reaches the write that is under way.
TEST_F(AsyncStorageTest, WritesWhatThePreferencesAndTheResumeStateHeldAtTheCall) {
    Preferences preferences(storage);
    ResumeState resume(storage, "resume/app.json");
    preferences.set("audio.volume", 0.5);
    resume.set({{"screen", "shop"}});

    bool saved = false;
    std::ignore = preferences.saveAsync([](const core::Result<void>& result) { EXPECT_TRUE(result.isOk()) << result.getFailure().message; });
    // clang-format off
    std::ignore = resume.saveAsync([&saved](const core::Result<void>& result) {
        EXPECT_TRUE(result.isOk()) << result.getFailure().message;
        saved = true;
    });
    // clang-format on
    EXPECT_FALSE(preferences.isDirty());
    preferences.set("audio.volume", 0.25);
    resume.set({{"screen", "map"}});
    pollUntil(saved);

    Preferences stored(storage);
    stored.load();
    EXPECT_EQ(stored.get("audio.volume"), 0.5);
    ResumeState next(storage, "resume/app.json");
    next.load();
    ASSERT_TRUE(next.getRestored().has_value());
    EXPECT_EQ(next.getRestored()->value, (core::Json{{"screen", "shop"}}));
}

// The engine queues a write of the preferences as the app goes to the background, and a save that the app makes at once afterwards holds newer values than that write.
TEST_F(AsyncStorageTest, AQueuedWriteOfThePreferencesNeverReplacesALaterSave) {
    Preferences preferences(storage);
    std::promise<void> release;
    // clang-format off
    std::ignore = storage.queue([held = release.get_future()]() mutable {
        held.wait();
    }, [](const core::Result<void>&) {}, UserStorage::Durability::Atomic, {});
    // clang-format on
    preferences.set("audio.volume", 0.5);
    std::ignore = preferences.saveAsync([](const core::Result<void>& result) { EXPECT_TRUE(result.isOk()) << result.getFailure().message; });
    preferences.set("audio.volume", 0.25);
    preferences.save();
    release.set_value();
    EXPECT_EQ(storage.drain(), nullptr);

    Preferences stored(storage);
    stored.load();
    EXPECT_EQ(stored.get("audio.volume"), 0.25);
}

TEST_F(AsyncStorageTest, RefusesWhatItCannotWriteAtOnceAndAnswersFailuresWithTheirSentence) {
    SaveSlots slots(storage);
    EXPECT_THROW(std::ignore = storage.writeJsonAsync("bad.json", std::numeric_limits<double>::infinity(), [](const core::Result<void>&) { ADD_FAILURE(); }), std::invalid_argument);
    EXPECT_THROW(std::ignore = slots.writeAsync("hero", std::numeric_limits<double>::quiet_NaN(), core::Json::object(), [](const core::Result<SaveSlots::Info>&) { ADD_FAILURE(); }), std::invalid_argument);

    std::string failure;
    bool answered = false;
    // clang-format off
    std::ignore = storage.readTextAsync("missing.txt", [&failure, &answered](const core::Result<std::string>& result) {
        ASSERT_FALSE(result.isOk());
        failure = result.getFailure().code + ": " + result.getFailure().message;
        answered = true;
    });
    // clang-format on
    pollUntil(answered);
    EXPECT_TRUE(failure.starts_with("notFound: ")) << failure;
    EXPECT_NE(failure.find("missing.txt"), std::string::npos) << failure;
}

// A scene that saves as it leaves ends before the write runs, which still reaches the disk, while an answer that would reach an ended owner never does.
TEST_F(AsyncStorageTest, KeepsTheWritesOfAnOwnerThatEndedAndDropsTheirAnswers) {
    core::LifetimeSource owner;
    bool answered = false;
    std::promise<void> release;
    // clang-format off
    std::ignore = storage.queue([held = release.get_future()]() mutable {
        held.wait();
    }, [](const core::Result<void>&) {}, UserStorage::Durability::Atomic, {});
    // clang-format on
    Preferences preferences(storage);
    preferences.set("audio.volume", 0.5);
    std::ignore = storage.writeTextAsync("left.txt", "x", [&answered](const core::Result<void>&) { answered = true; }, owner.getLifetime());
    std::ignore = preferences.saveAsync([&answered](const core::Result<void>&) { answered = true; }, owner.getLifetime());
    owner.end();
    release.set_value();

    bool later = false;
    std::ignore = storage.writeTextAsync("kept.txt", "y", [&later](const core::Result<void>&) { later = true; });
    pollUntil(later);
    EXPECT_FALSE(answered);
    EXPECT_EQ(storage.readText("left.txt"), "x");
    EXPECT_TRUE(storage.exists("preferences.json"));
    EXPECT_EQ(storage.readText("kept.txt"), "y");
    EXPECT_EQ(storage.drain(), nullptr);
}

} // namespace haylen::storage
