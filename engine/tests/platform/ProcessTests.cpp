#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string_view>

#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "platform/Process.hpp"
#include "platform/RuntimePlugin.hpp"
#include "support/MinimalRuntime.hpp"

namespace haylen::platform {

// One process plays apps at a time, so the one engine of the process is the only one that runs.
TEST(PlatformProcessTest, StartsOnceTheProcessBeforeItEnded) {
    const Process::Runtime runtime = test::MinimalRuntime::get();
    std::optional<Process> first;
    first.emplace(runtime);

    EXPECT_EQ(&Process::getCurrent(), &*first);
    EXPECT_THROW(Process second(runtime), std::logic_error);

    first.reset();
    EXPECT_THROW((void)Process::getCurrent(), std::logic_error);

    const Process next(runtime);
    EXPECT_EQ(&Process::getCurrent(), &next);
}

TEST(PlatformProcessTest, RefusesARuntimeWithoutItsSystemTheFoldersOfItsUserDataOrItsDisplays) {
    for (const std::string_view service : {SystemClient::kName, UserDataClient::kName, SystemDisplaysClient::kName}) {
        EXPECT_THROW(Process process(test::MinimalRuntime::get(service)), std::invalid_argument) << service;
    }
}

// The system can tell its theme, its battery and its languages only once the platform runs, so the runtime launches its platform in the platform phase and ends it with the process, and a process that ends before that phase ends nothing.
TEST(PlatformProcessTest, LaunchesThePlatformInItsPhaseAndEndsItWithTheProcess) {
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

} // namespace haylen::platform
