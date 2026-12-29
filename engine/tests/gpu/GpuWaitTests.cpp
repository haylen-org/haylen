#include "gpu/GpuWait.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string_view>

namespace haylen::gpu {

class GpuWaitTest : public testing::Test {
  protected:
    // How long the wait asks for work that never ends.
    [[nodiscard]] static std::chrono::milliseconds getLimit(const GpuWait& wait) {
        std::chrono::milliseconds waited{0};
        // clang-format off
        const bool finished = wait.until([&waited](std::chrono::milliseconds slice) {
            waited += slice;
            return false;
        });
        // clang-format on
        EXPECT_FALSE(finished);
        return waited;
    }
};

// A processor that draws shares its time with everything else that the machine runs, so only a GPU counts as gone after the short limit.
TEST_F(GpuWaitTest, WaitsLongerForAProcessorThatDraws) {
    EXPECT_EQ(getLimit(GpuWait()), Device::kSilenceLimit);
    for (const std::string_view adapter : {"Adreno (TM) 610", "Apple M4", "NVIDIA GeForce RTX 3060", "Intel(R) UHD Graphics 620", ""}) {
        EXPECT_EQ(getLimit(GpuWait(adapter)), Device::kSilenceLimit) << adapter;
    }

    for (const std::string_view adapter : {"llvmpipe (LLVM 22.1.2, 256 bits)", "SwiftShader Device (LLVM 16.0.0)", "Android Emulator OpenGL ES Translator (Google SwiftShader)", "Microsoft Basic Render Driver"}) {
        EXPECT_EQ(getLimit(GpuWait(adapter)), Device::kProcessorSilenceLimit) << adapter;
    }
}

TEST_F(GpuWaitTest, EndsOnceTheWorkFinished) {
    int slices = 0;
    EXPECT_TRUE(GpuWait().until([&slices](std::chrono::milliseconds) { return ++slices == 3; }));
    EXPECT_EQ(slices, 3);
}

} // namespace haylen::gpu
