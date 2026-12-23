#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <utility>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/InplaceFunction.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::core {

// An inplace function keeps its callable inside itself, moves it along when it moves and destroys it, with what it holds, when it resets or ends.
TEST(InplaceFunctionTest, KeepsMovesAndDestroysItsCallableWithoutAllocating) {
    auto held = std::make_shared<int>(20);
    const std::weak_ptr<int> watched = held;

    std::size_t allocated = 0;
    int result = 0;
    {
        const test::AllocationTracker tracker;
        InplaceFunction<int(int)> first([sentinel = std::move(held)](int value) { return *sentinel + value; });
        InplaceFunction<int(int)> second(std::move(first));
        EXPECT_TRUE(first.isEmpty());
        result = second(2);

        InplaceFunction<int(int)> third;
        third = std::move(second);
        EXPECT_FALSE(watched.expired());
        third.reset();
        EXPECT_TRUE(third.isEmpty());
        allocated = tracker.getTotal();
    }

    EXPECT_EQ(result, 22);
    EXPECT_TRUE(watched.expired());
    EXPECT_EQ(allocated, 0U);
    EXPECT_FALSE((InplaceFunction<void()>::kFits<std::array<std::byte, InplaceFunction<void()>::kCapacity + 1>>));
}

TEST(FunctionRefTest, CallsTheCallableItRefersTo) {
    int calls = 0;
    auto count = [&calls](int step) { calls += step; };
    const FunctionRef<void(int)> reference(count);
    reference(2);
    reference(3);
    EXPECT_EQ(calls, 5);

    const auto doubled = [](int value) { return value * 2; };
    const FunctionRef<int(int)> constant(doubled);
    EXPECT_EQ(constant(21), 42);
}

} // namespace haylen::core
