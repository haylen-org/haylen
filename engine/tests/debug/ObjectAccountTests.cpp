#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <thread>
#include <vector>

#include "haylen/debug/ObjectAccount.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedCount.hpp"
#include "haylen/debug/TrackedObject.hpp"

namespace haylen::debug {

class ObjectAccountTest : public ::testing::Test {
  protected:
    using Entries = std::vector<ObjectAccount::Entry>;

    // A counter lives as long as the process, since the registry of the counters keeps it.
    [[nodiscard]] static ObjectCounter& getCounter() {
        static ObjectCounter& counter = *new ObjectCounter("AccountedObject", ObjectCounter::Kind::Native);
        return counter;
    }

    std::shared_ptr<ObjectAccount> account = std::make_shared<ObjectAccount>();
};

TEST_F(ObjectAccountTest, CountsWhatItsScopeMadeUntilItIsDestroyed) {
    std::optional<TrackedObject> object;
    {
        const ObjectAccount::Scope scope(account);
        object.emplace(getCounter());
    }

    const TrackedObject outside(getCounter());
    object->setBytes(64);
    EXPECT_EQ(account->getEntries(), (Entries{{.name = "AccountedObject", .count = 1, .bytes = 64}}));

    object.reset();
    EXPECT_TRUE(account->getEntries().empty());
}

TEST_F(ObjectAccountTest, GivesTheAccountAroundAScopeBack) {
    const auto inner = std::make_shared<ObjectAccount>();
    const ObjectAccount::Scope outerScope(account);
    {
        const ObjectAccount::Scope innerScope(inner);
        EXPECT_EQ(ObjectAccount::getCurrent(), inner);
    }

    EXPECT_EQ(ObjectAccount::getCurrent(), account);
}

TEST_F(ObjectAccountTest, FollowsACountThatChanges) {
    std::optional<TrackedCount> count;
    {
        const ObjectAccount::Scope scope(account);
        count.emplace(getCounter());
    }

    count->set(5);
    count->set(2);
    EXPECT_EQ(account->getEntries(), (Entries{{.name = "AccountedObject", .count = 2, .bytes = 0}}));
    count.reset();
    EXPECT_TRUE(account->getEntries().empty());
}

TEST_F(ObjectAccountTest, TakesOutAnObjectThatAnotherThreadDestroys) {
    std::unique_ptr<TrackedObject> object;
    {
        const ObjectAccount::Scope scope(account);
        object = std::make_unique<TrackedObject>(getCounter());
    }

    std::thread([moved = std::move(object)]() mutable { moved.reset(); }).join();
    EXPECT_TRUE(account->getEntries().empty());
}

} // namespace haylen::debug
