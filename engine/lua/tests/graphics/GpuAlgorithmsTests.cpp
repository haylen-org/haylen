#include <gtest/gtest.h>

#include <string>

#include "gpu/NullDevice.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics {

// Scripts sort, sum, reduce, compact and count the numbers of their buffers, which the null device records as the dispatches of the frame.
class GpuAlgorithmsTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            graphics = require('haylen.graphics')
            function numbers(count)
                return graphics.newBuffer(4 * count, {usage = {'storage'}, update = 'dynamic'})
            end
            keys, values, results = numbers(64), numbers(64), numbers(65)
        )");
        // clang-format on
    }

    test::LuaFixture fixture;
};

TEST_F(GpuAlgorithmsTest, RunsEveryAlgorithmWithItsOptionsInTheFrame) {
    // clang-format off
    fixture.runLua(R"(
        graphics.sortBuffer(keys, {values = values, count = 60, type = 'float', descending = true})
        graphics.sortBuffer(keys, {method = 'bitonic', type = 'int'})
        graphics.sortBuffer(keys, {method = 'counting', keyCount = 64, starts = results})
        graphics.scanBuffer(keys, {target = values, inclusive = true})
        graphics.reduceBuffer(keys, results, {operation = 'maximum', offset = 8})
        graphics.compactBuffer(keys, values, {counter = results, counterOffset = 4})
        graphics.histogramBuffer(keys, results, {minimum = -1, maximum = 1, bins = 16})
    )");
    // clang-format on
    fixture.frames(1);

    EXPECT_GT(fixture.device().getGpu().getLastFrame().dispatches, 7);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(GpuAlgorithmsTest, SaysWhichBufferOrOptionDoesNotFit) {
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.sortBuffer, keys, {values = numbers(8)}))").find("The buffer of the \"values\" holds 8 numbers of 32 bits, and the algorithm needs 64."), std::string::npos);
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.scanBuffer, graphics.newBuffer(64, {usage = {'vertex'}, update = 'dynamic'})))").find("An algorithm takes a buffer with the \"storage\" usage for the \"numbers\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.reduceBuffer, keys, keys))").find("An algorithm takes a buffer of its own for each of its options"), std::string::npos);
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.sortBuffer, keys, {method = 'counting'}))").find("up to a \"keyCount\""), std::string::npos);
}

} // namespace haylen::lua::graphics
