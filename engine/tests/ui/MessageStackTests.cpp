#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/ui/MessageStack.hpp"

namespace haylen::ui {

TEST(MessageStackTest, ShowsEveryMessageWithALimitOfZero) {
    MessageStack stack;
    const std::array<std::uint64_t, 3> keys{stack.createKey(), stack.createKey(), stack.createKey()};
    std::optional<MessageStack::Placement> last;
    for (int frame = 0; frame < 2; ++frame) {
        stack.beginFrame();
        for (const std::uint64_t key : keys) {
            last = stack.place({.key = key, .position = MessageStack::Position::Top, .extent = 30.0F, .since = static_cast<double>(key), .shown = true, .limit = 0});
        }
    }

    ASSERT_TRUE(last.has_value());
    EXPECT_EQ(last->offset, 60.0F);
}

} // namespace haylen::ui
