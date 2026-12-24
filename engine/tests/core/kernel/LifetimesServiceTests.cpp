#include <gtest/gtest.h>

#include <exception>
#include <memory>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {

// The owners of the process, whose registrations leave nothing behind in an owner that outlives them.
class LifetimesServiceTest : public ::testing::Test {
  protected:
    // Counts how many times the callback that holds it was released, which happens when its last copy goes.
    class Witness final {
      public:
        explicit Witness(int& counter) noexcept : releases(counter) {}
        Witness(const Witness&) = delete;
        Witness& operator=(const Witness&) = delete;
        ~Witness() {
            ++releases;
        }

      private:
        int& releases;
    };

    [[nodiscard]] static ContractCallback makeCallback(int& releases) {
        auto witness = std::make_shared<Witness>(releases);
        return ContractCallback(ContractCallback::make<LifetimesClient::Ended>([witness](const LifetimesClient::Ended&) {}));
    }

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

TEST_F(LifetimesServiceTest, ReleasesACallbackOnceWhicheverEndsFirst) {
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    int releases = 0;

    // A registration that ends before its owner releases its callback at once.
    std::shared_ptr<ContractCallback> early = LifetimesService::releaseOnEnd(lifetimes.toLifetime(owner), makeCallback(releases));
    EXPECT_TRUE(early->isPresent());
    early.reset();
    EXPECT_EQ(releases, 1);

    // The end of the owner releases the callback of a registration that still holds it, and the registration releases nothing more.
    const std::shared_ptr<ContractCallback> late = LifetimesService::releaseOnEnd(lifetimes.toLifetime(owner), makeCallback(releases));
    lifetimes.end(owner);
    EXPECT_EQ(releases, 2);
    EXPECT_FALSE(late->isPresent());
}

TEST_F(LifetimesServiceTest, ReleasesACallbackForAnOwnerThatNeverEndsOnlyWithItsHolder) {
    int releases = 0;
    std::shared_ptr<ContractCallback> held = LifetimesService::releaseOnEnd({}, makeCallback(releases));
    EXPECT_EQ(releases, 0);

    held.reset();
    EXPECT_EQ(releases, 1);
}

} // namespace haylen::core
