#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>

#include "platform/Process.hpp"
#include "support/MinimalServices.hpp"

namespace haylen::platform {

// One process plays apps at a time, so the one engine of the process is the only one that runs.
TEST(PlatformProcessTest, StartsOnceTheProcessBeforeItEnded) {
    const Process::Runtime runtime{.name = "tests", .capabilities = {}, .createServices = &test::MinimalServices::create};
    std::optional<Process> first;
    first.emplace(runtime);

    EXPECT_EQ(&Process::getCurrent(), &*first);
    EXPECT_THROW(Process second(runtime), std::logic_error);

    first.reset();
    EXPECT_THROW((void)Process::getCurrent(), std::logic_error);

    const Process next(runtime);
    EXPECT_EQ(&Process::getCurrent(), &next);
}

} // namespace haylen::platform
