#include <gtest/gtest.h>

#include <exception>
#include <memory>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Connection.hpp"

namespace haylen::core {

// The owners of the process, whose registrations leave nothing behind in an owner that outlives them.
class LifetimesServiceTest : public ::testing::Test {
  protected:
    LifetimesService lifetimes{[](const std::exception_ptr& failure) { std::rethrow_exception(failure); }};
};

TEST_F(LifetimesServiceTest, AnEndActionThatDisconnectsLeavesItsOwnerAtOnce) {
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    auto token = std::make_shared<int>(0);
    const std::weak_ptr<int> watched = token;
    int calls = 0;
    Connection connection = lifetimes.toLifetime(owner).onEnd([token, &calls] { ++calls; });
    token.reset();
    EXPECT_FALSE(watched.expired());

    connection.disconnect();
    EXPECT_TRUE(watched.expired());

    lifetimes.end(owner);
    EXPECT_EQ(calls, 0);
}

} // namespace haylen::core
