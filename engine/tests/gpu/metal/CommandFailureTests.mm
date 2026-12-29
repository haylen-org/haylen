#include <gtest/gtest.h>

#include "gpu/metal/CommandFailure.hpp"

namespace haylen::gpu::metal {

// The work that failed left its images and buffers undefined, so the device goes with every error but the one of work that the system refused to start, also with one that a later system adds.
TEST(MetalCommandFailureTest, LosesTheDeviceWithEveryErrorButTheRefusalOfWorkInTheBackground) {
    constexpr NSInteger kLaterCode = 1000;
    for (const MTLCommandBufferError documented : {MTLCommandBufferErrorInternal, MTLCommandBufferErrorTimeout, MTLCommandBufferErrorPageFault, MTLCommandBufferErrorAccessRevoked, MTLCommandBufferErrorOutOfMemory, MTLCommandBufferErrorInvalidResource, MTLCommandBufferErrorMemoryless, MTLCommandBufferErrorStackOverflow}) {
        const auto code = static_cast<NSInteger>(documented);
        const CommandFailure::Entry& failure = CommandFailure::find(code);
        EXPECT_EQ(failure.code, code);
        EXPECT_TRUE(failure.loses) << failure.reason;
    }

    EXPECT_FALSE(CommandFailure::find(MTLCommandBufferErrorNotPermitted).loses);
    EXPECT_TRUE(CommandFailure::find(kLaterCode).loses);
}

} // namespace haylen::gpu::metal
