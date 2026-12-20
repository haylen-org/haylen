#include <gtest/gtest.h>

#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "platform/BackgroundHoldsService.hpp"

namespace haylen::platform {

// The holds of the time in the background on a system whose one task the test begins, ends and expires.
class BackgroundHoldsServiceTest : public ::testing::Test {
  protected:
    // An expiry that keeps the reasons it heard, whose token lives as long as the provider keeps the expiry.
    struct Expiry {
        std::shared_ptr<int> token = std::make_shared<int>(0);
        std::weak_ptr<int> kept = token;
        std::vector<std::string> reasons;

        [[nodiscard]] HaylenCallback make() {
            // clang-format off
            return core::ContractCallback::make<BackgroundHoldsClient::Expired>([this, held = std::exchange(token, {})](const BackgroundHoldsClient::Expired& expired) {
                ++*held;
                reasons.emplace_back(expired.reason);
            });
            // clang-format on
        }

        [[nodiscard]] bool isKept() const {
            return !kept.expired();
        }
    };

    [[nodiscard]] BackgroundHoldClient hold(Expiry& expiry, HaylenOwner owner, std::string_view reason = "Writes of the storage") {
        return service.getClient().hold(expiry.make(), {.owner = owner, .reason = reason});
    }

    [[nodiscard]] HaylenResult refuse(Expiry& expiry, HaylenOwner owner, std::string_view reason) {
        try {
            const BackgroundHoldClient made = hold(expiry, owner, reason);
            made.release();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    core::LifetimesService lifetimes{[](std::exception_ptr) {}};
    int begun = 0;
    int ended = 0;
    bool refusing = false;
    std::function<void()> systemExpiry;
    // clang-format off
    BackgroundHoldsService service{{
        .lifetimes = [this]() -> core::LifetimesService& { return lifetimes; },
        .begin = [this](std::function<void()> expired) {
            if (refusing) {
                return false;
            }

            ++begun;
            systemExpiry = std::move(expired);
            return true;
        },
        .end = [this] { ++ended; }}};
    // clang-format on
};

TEST_F(BackgroundHoldsServiceTest, HoldsShareOneTaskThatEndsWithTheLastHold) {
    const HaylenOwner owner = lifetimes.create({});
    Expiry first;
    Expiry second;
    const BackgroundHoldClient firstHold = hold(first, owner);
    const BackgroundHoldClient secondHold = hold(second, owner);
    EXPECT_EQ(begun, 1);

    firstHold.release();
    EXPECT_EQ(ended, 0);
    EXPECT_FALSE(first.isKept());

    secondHold.release();
    EXPECT_EQ(ended, 1);
    EXPECT_FALSE(second.isKept());
    lifetimes.end(owner);
    EXPECT_EQ(ended, 1);
}

TEST_F(BackgroundHoldsServiceTest, TheEndOfTheOwnerEndsTheHold) {
    const HaylenOwner owner = lifetimes.create({});
    Expiry expiry;
    const BackgroundHoldClient made = hold(expiry, owner);

    lifetimes.end(owner);
    EXPECT_EQ(ended, 1);

    made.release();
    EXPECT_EQ(ended, 1);
    EXPECT_FALSE(expiry.isKept());
}

TEST_F(BackgroundHoldsServiceTest, TheSystemExpiresEveryHoldOnceAndEndsTheTask) {
    const HaylenOwner owner = lifetimes.create({});
    Expiry released;
    Expiry lasting;
    const BackgroundHoldClient releasedHold = hold(released, owner, "Writes of the storage");
    const BackgroundHoldClient lastingHold = hold(lasting, owner, "Upload of the photos");
    releasedHold.release();

    ASSERT_TRUE(systemExpiry);
    systemExpiry();
    EXPECT_TRUE(released.reasons.empty());
    EXPECT_FALSE(released.isKept());
    EXPECT_EQ(lasting.reasons, std::vector<std::string>{"Upload of the photos"});
    EXPECT_EQ(ended, 1);

    lastingHold.release();
    EXPECT_FALSE(lasting.isKept());
    lifetimes.end(owner);
    EXPECT_EQ(ended, 1);
    EXPECT_EQ(lasting.reasons.size(), 1U);
}

TEST_F(BackgroundHoldsServiceTest, AHoldThatItsExpiryReleasesEndsOnce) {
    const HaylenOwner owner = lifetimes.create({});
    BackgroundHoldClient made;
    int runs = 0;
    // clang-format off
    const HaylenCallback expired = core::ContractCallback::make<BackgroundHoldsClient::Expired>([&](const BackgroundHoldsClient::Expired&) {
        ++runs;
        made.release();
    });
    // clang-format on
    made = service.getClient().hold(expired, {.owner = owner, .reason = "Writes of the storage"});

    ASSERT_TRUE(systemExpiry);
    systemExpiry();
    EXPECT_EQ(runs, 1);
    EXPECT_EQ(ended, 1);
}

TEST_F(BackgroundHoldsServiceTest, AHoldThatAWorkerReleasesKeepsItsExpiryUntilItsOwnerEnds) {
    const HaylenOwner owner = lifetimes.create({});
    Expiry expiry;
    const BackgroundHoldClient made = hold(expiry, owner);

    std::thread worker([made] { made.release(); });
    worker.join();
    EXPECT_EQ(ended, 1);
    EXPECT_TRUE(expiry.isKept());

    lifetimes.end(owner);
    EXPECT_FALSE(expiry.isKept());
}

TEST_F(BackgroundHoldsServiceTest, AnOwnerThatOutlivesItsHoldsKeepsNothingOfThem) {
    const HaylenOwner owner = lifetimes.create({});
    for (int index = 0; index < 64; ++index) {
        Expiry expiry;
        const BackgroundHoldClient made = hold(expiry, owner);
        made.release();
        EXPECT_FALSE(expiry.isKept());
    }

    Expiry released;
    const BackgroundHoldClient releasedHold = hold(released, owner);
    std::thread worker([releasedHold] { releasedHold.release(); });
    worker.join();
    EXPECT_TRUE(released.isKept());

    Expiry next;
    const BackgroundHoldClient nextHold = hold(next, owner);
    EXPECT_FALSE(released.isKept());

    nextHold.release();
    EXPECT_FALSE(next.isKept());
    EXPECT_EQ(begun, 66);
    EXPECT_EQ(ended, 66);
}

TEST_F(BackgroundHoldsServiceTest, RefusedHoldsReleaseTheirExpiry) {
    const HaylenOwner owner = lifetimes.create({});
    const HaylenOwner gone = lifetimes.create({});
    lifetimes.end(gone);
    Expiry withoutOwner;
    Expiry withoutReason;
    Expiry ofAnEndedOwner;
    Expiry withoutTime;

    EXPECT_EQ(refuse(withoutOwner, 0, "Writes of the storage"), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse(withoutReason, owner, ""), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse(ofAnEndedOwner, gone, "Writes of the storage"), HAYLEN_RESULT_STALE);
    refusing = true;
    EXPECT_EQ(refuse(withoutTime, owner, "Writes of the storage"), HAYLEN_RESULT_FAILED);

    for (const Expiry* expiry : {&withoutOwner, &withoutReason, &ofAnEndedOwner, &withoutTime}) {
        EXPECT_FALSE(expiry->isKept());
    }

    EXPECT_EQ(begun, 0);
}

} // namespace haylen::platform
