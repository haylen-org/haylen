#include "haylen/core/Result.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::core {

class ResultTest : public ::testing::Test {
  protected:
    // An error of a context that knows its code and what it is about.
    class OfflineError final : public std::runtime_error, public FailureSource {
      public:
        using std::runtime_error::runtime_error;

        [[nodiscard]] Failure getFailure() const override {
            return {.code = "maps.offline", .message = what(), .data = {{"region", "coast"}}};
        }
    };

    template <typename Error> [[nodiscard]] static Failure fail(Error error) {
        return Result<int>::attempt([&error]() -> int { throw error; }).getFailure();
    }
};

// Work answers its value, also one that only moves, work without a value answers that it finished, and reading the side that a result does not hold is refused.
TEST_F(ResultTest, WorkAnswersItsValue) {
    Result<std::unique_ptr<int>> made = Result<std::unique_ptr<int>>::attempt([] { return std::make_unique<int>(7); });
    ASSERT_TRUE(made.isOk());
    EXPECT_EQ(*std::move(made).getValue(), 7);
    EXPECT_THROW(static_cast<void>(made.getFailure()), std::logic_error);
    EXPECT_TRUE(Result<void>::attempt([] {}).isOk());
    EXPECT_FALSE(Result<void>::attempt([] { throw std::runtime_error("The disk is full."); }).isOk());
}

// The code of an exception reaches the failure, so whoever waits tells a refused call from a broken one without reading its sentence.
TEST_F(ResultTest, AFailureKeepsTheCodeOfItsException) {
    EXPECT_EQ(fail(ContractError(HAYLEN_RESULT_DENIED, "No player is signed in.")).code, "denied");
    EXPECT_EQ(fail(ContractError(HAYLEN_RESULT_FAILED, "No player is signed in.", "saves.signedOut")).code, "saves.signedOut");
    EXPECT_EQ(fail(std::bad_alloc()).code, "outOfMemory");
    EXPECT_EQ(fail(std::runtime_error("The disk is full.")).code, Failure::kFailed);
    EXPECT_EQ(fail(7).code, Failure::kFailed);

    const Failure offline = fail(OfflineError("The map needs a network."));
    EXPECT_EQ(offline.code, "maps.offline");
    EXPECT_EQ(offline.message, "The map needs a network.");
    EXPECT_EQ(offline.data["region"], "coast");
}

} // namespace haylen::core
