#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/SystemObserver.hpp"
#include "support/MinimalRuntime.hpp"

namespace haylen::platform {

class PlatformProcessTest : public testing::Test {
  protected:
    // Writes when it observes and stops into the log of the test, after its name.
    class RecordingObserver final : public SystemObserver {
      public:
        RecordingObserver(std::string label, std::vector<std::string>& entries) : name(std::move(label)), log(entries) {}

        void observe() override {
            log.push_back("observe " + name);
        }

        void stop() override {
            log.push_back("stop " + name);
        }

      private:
        std::string name;
        std::vector<std::string>& log;
    };
};

// One process plays apps at a time, so the one engine of the process is the only one that runs.
TEST_F(PlatformProcessTest, StartsOnceTheProcessBeforeItEnded) {
    const Process::Runtime runtime = test::MinimalRuntime::get();
    std::optional<Process> first;
    first.emplace(runtime);

    EXPECT_EQ(&Process::getCurrent(), &*first);
    EXPECT_THROW(Process second(runtime), std::logic_error);

    first.reset();
    EXPECT_THROW(static_cast<void>(Process::getCurrent()), std::logic_error);

    const Process next(runtime);
    EXPECT_EQ(&Process::getCurrent(), &next);
}

TEST_F(PlatformProcessTest, RefusesARuntimeWithoutItsSystemTheFoldersOfItsUserDataOrItsDisplays) {
    for (const std::string_view service : {SystemClient::kName, UserDataClient::kName, SystemDisplaysClient::kName}) {
        EXPECT_THROW(Process process(test::MinimalRuntime::get(service)), std::invalid_argument) << service;
    }
}

// The system can tell its theme, its battery and its languages only once the platform runs, so the runtime launches its platform in the platform phase and ends it with the process, and a process that ends before that phase ends nothing.
TEST_F(PlatformProcessTest, LaunchesThePlatformInItsPhaseAndEndsItWithTheProcess) {
    int launched = 0;
    int ended = 0;
    const RuntimePlugin::Phases phases{.launch = [&launched] { ++launched; }, .end = [&ended] { ++ended; }};
    {
        Process process(test::MinimalRuntime::get({}, phases));
        ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Early));
        EXPECT_EQ(launched, 0);

        ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Platform));
        EXPECT_EQ(launched, 1);
        EXPECT_EQ(ended, 0);
    }
    EXPECT_EQ(ended, 1);

    {
        Process process(test::MinimalRuntime::get({}, phases));
        ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Early));
    }
    EXPECT_EQ(launched, 1);
    EXPECT_EQ(ended, 1);
}

// Each observer of the system hears the system from the platform phase until the process ends, in the order the runtime added them, and stops after the work of the end of the process.
TEST_F(PlatformProcessTest, ObservesTheSystemFromThePlatformPhaseUntilTheProcessEnds) {
    std::vector<std::string> log;
    const RuntimePlugin::Phases phases{.launch = [&log] { log.emplace_back("launch"); }, .end = [&log] { log.emplace_back("end"); }};
    // clang-format off
    const test::MinimalRuntime::Configure configure = [&log](RuntimePlugin& runtime) {
        runtime.addObserver(std::make_unique<RecordingObserver>("battery", log));
        runtime.addObserver(std::make_unique<RecordingObserver>("theme", log));
    };
    // clang-format on
    {
        Process process(test::MinimalRuntime::get({}, phases, configure));
        ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Early));
        EXPECT_TRUE(log.empty());

        ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Platform));
        EXPECT_EQ(log, (std::vector<std::string>{"observe battery", "observe theme", "launch"}));
    }
    EXPECT_EQ(log, (std::vector<std::string>{"observe battery", "observe theme", "launch", "end", "stop theme", "stop battery"}));

    // A process that ends before the platform phase never observed, so it stops nothing.
    log.clear();
    {
        Process process(test::MinimalRuntime::get({}, phases, configure));
        ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Early));
    }
    EXPECT_TRUE(log.empty());
}

} // namespace haylen::platform
