#include <gtest/gtest.h>

#include <stdexcept>

#include "haylen/plugins/TextPlugin.hpp"

namespace haylen::text {

TEST(TextPluginTest, RequiresAStartedEngine) {
    haylen::plugins::TextPlugin plugin;
    EXPECT_THROW((void)plugin.getRegistry(), std::logic_error);
}

} // namespace haylen::text
