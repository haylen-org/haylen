#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/HeldCallback.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {

// The callback of a plugin that a registration keeps, whose release frees what the callback holds.
class HeldCallbackTest : public ::testing::Test {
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

    [[nodiscard]] std::shared_ptr<HeldCallback> hold(const Lifetime& lifetime, std::function<void()> body = [] {}) {
        auto witness = std::make_shared<Witness>(releases);
        return std::make_shared<HeldCallback>(lifetime, ContractCallback(ContractCallback::make<LifetimesClient::Ended>([witness, body = std::move(body)](const LifetimesClient::Ended&) { body(); })));
    }

    int releases = 0;
    LifetimeSource owner;
};

TEST_F(HeldCallbackTest, IsReleasedOnceWhicheverEndsFirst) {
    std::shared_ptr<HeldCallback> early = hold(owner.getLifetime());
    EXPECT_TRUE(early->isPresent());
    early.reset();
    EXPECT_EQ(releases, 1);

    const std::shared_ptr<HeldCallback> late = hold(owner.getLifetime());
    owner.end();
    EXPECT_EQ(releases, 2);
    EXPECT_FALSE(late->isPresent());
}

TEST_F(HeldCallbackTest, IsReleasedOnlyWithItsHolderForAnOwnerThatNeverEnds) {
    std::shared_ptr<HeldCallback> held = hold({});
    EXPECT_EQ(releases, 0);

    held.reset();
    EXPECT_EQ(releases, 1);
}

// A listener that ends its owner, such as the last step of a tutorial, still reads what it holds until it returns.
TEST_F(HeldCallbackTest, IsReleasedOnlyOnceTheCallThatEndedItsOwnerReturned) {
    int releasedInside = -1;
    // clang-format off
    const std::shared_ptr<HeldCallback> held = hold(owner.getLifetime(), [&] {
        owner.end();
        releasedInside = releases;
    });
    // clang-format on
    held->invoke(LifetimesClient::Ended::toC({}).header);
    EXPECT_EQ(releasedInside, 0);
    EXPECT_EQ(releases, 1);
    EXPECT_FALSE(held->isPresent());
}

} // namespace haylen::core
