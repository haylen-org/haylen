#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/BackgroundHoldProvider.hpp"
#include "haylen/platform/BackgroundHoldsProvider.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/TestApplication.hpp"

namespace haylen::storage {

// The storage writes what the app keeps when it goes to the background on the I/O pool, under a hold of the time in the background of a platform that suspends apps there.
class StoragePluginTest : public ::testing::Test {
  protected:
    // A platform that suspends apps in the background, whose holds the test counts and whose system ends the time of the app when the test says so.
    class Holds final : public platform::BackgroundHoldsProvider {
      public:
        class Hold final : public platform::BackgroundHoldProvider {
          public:
            explicit Hold(Holds& owner) : holds(owner) {}

            void release() noexcept override {
                ++holds.released;
                delete this;
            }

          private:
            Holds& holds;
        };

        [[nodiscard]] platform::BackgroundHoldClient hold(HaylenCallback expired, const platform::BackgroundHoldsClient::Options& options) override {
            expiry = core::ContractCallback(expired);
            if (refuse) {
                throw core::ContractError(HAYLEN_RESULT_FAILED, "The system has no time left for the app in the background.");
            }

            EXPECT_NE(options.owner, 0U);
            reasons.emplace_back(options.reason);
            auto* made = new Hold(*this);
            return made->getClient();
        }

        // Ends the time of the app in the background, as the system does when the time it gave runs out.
        void expire() const {
            const HaylenPlatformBackgroundHoldsExpired expired = platform::BackgroundHoldsClient::Expired::toC({.reason = reasons.back()});
            expiry.invoke(expired.header);
        }

        std::vector<std::string> reasons;
        std::atomic<int> released = 0;
        core::ContractCallback expiry;
        bool refuse = false;
    };

    class HoldsPlugin final : public core::Plugin {
      public:
        explicit HoldsPlugin(Holds& provided) : holds(provided) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.holds");
            definition.setName("Holds");
            definition.provide(platform::BackgroundHoldsClient::kName, holds.getObject());
        }

      private:
        Holds& holds;
    };

    [[nodiscard]] StoragePlugin& getPlugin() {
        return fixture.engine().getService<StoragePlugin>();
    }

    // Keeps the value in the section of the scripts of the app, as `storage.setResumeState` does.
    void keep(std::string_view value) {
        fixture.engine().getClient<ResumeStoreClient>().keep("app", value);
    }

    // Returns the messages of the warnings about the time in the background that the log printed so far, without the time and the level that start every printed line.
    [[nodiscard]] std::vector<std::string> getWarnings() {
        const std::scoped_lock lock(mutex);
        return warnings;
    }

    void goToTheBackground() {
        fixture.engine().handleEvent({.type = platform::Event::Type::Suspended});
    }

    static constexpr std::string_view kLevel = "] [warning] ";

    Holds holds;
    std::mutex mutex;
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener{[this](core::Log::Level level, std::string_view line) {
        const std::size_t start = line.find(kLevel);
        if (level != core::Log::Level::Warning || start == std::string_view::npos) {
            return;
        }

        const std::string_view message = line.substr(start + kLevel.size());
        if (message.starts_with("The system")) {
            const std::scoped_lock lock(mutex);
            warnings.emplace_back(message);
        }
    }};
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Holds", "identifier": "com.haylen.app.holds"})"}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        set.add(std::make_unique<HoldsPlugin>(holds));
    })};
    // clang-format on
};

TEST_F(StoragePluginTest, HoldsTheTimeInTheBackgroundUntilWhatTheAppKeptIsWritten) {
    fixture.frames(1);
    getPlugin().getPreferences().set("volume", 0.5);
    keep(R"({"screen": "shop"})");

    goToTheBackground();
    EXPECT_EQ(holds.reasons, (std::vector<std::string>{"The storage writes the preferences and the resume state of the app and makes its files durable."}));
    EXPECT_FALSE(getPlugin().getPreferences().isDirty());
    ASSERT_TRUE(fixture.frameUntil([this] { return holds.released.load() == 1; }));

    UserStorage& storage = fixture.engine().getStorage();
    EXPECT_TRUE(storage.exists("resume/app.json"));
    EXPECT_NE(storage.readText("preferences.json").find("\"volume\": 0.5"), std::string::npos);
}

// The system may end the time in the background before the writes and the commit of the files that follows them finish, which ends the hold at once and names the writes that wait for the app to run again.
TEST_F(StoragePluginTest, NamesTheWritesThatTheSystemCutShort) {
    fixture.frames(1);
    std::promise<void> opened;
    const std::shared_future<void> gate = opened.get_future().share();
    // clang-format off
    std::ignore = fixture.engine().getStorage().queue([gate] {
        EXPECT_EQ(gate.wait_for(std::chrono::seconds(10)), std::future_status::ready);
        return std::monostate{};
    }, [](const core::JobSystem::Result<std::monostate>&) {}, UserStorage::Durability::Atomic, {});
    // clang-format on
    keep(R"({"screen": "map"})");

    goToTheBackground();
    holds.expire();
    EXPECT_EQ(holds.released.load(), 1);
    EXPECT_EQ(getWarnings(), (std::vector<std::string>{"The system ended the time of the app in the background before the storage wrote the resume state \"app\", the files of the app, which finish when the app runs again."}));

    opened.set_value();
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().getStorage().exists("resume/app.json"); }));
    fixture.frames(1);
    EXPECT_EQ(holds.released.load(), 1);
}

TEST_F(StoragePluginTest, WritesWithoutAHoldThatTheSystemRefuses) {
    fixture.frames(1);
    holds.refuse = true;
    keep(R"({"screen": "shop"})");

    goToTheBackground();
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().getStorage().exists("resume/app.json"); }));
    const std::vector<std::string> logged = getWarnings();
    ASSERT_EQ(logged.size(), 1U);
    EXPECT_TRUE(logged[0].starts_with("The system gave the app no time in the background, so the writes of the storage may halt with it until it comes back.")) << logged[0];
    EXPECT_EQ(holds.released.load(), 0);
}

} // namespace haylen::storage
