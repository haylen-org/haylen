#include <gtest/gtest.h>

#include <array>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/gpu/Devices.hpp"
#include "runtime/GraphicsApiOrder.hpp"

namespace haylen::platform {

// The command line overrides the APIs of `haylen.json`, and both only move the APIs of the build to the front of the order of the platform.
TEST(GraphicsApiOrderTest, PutsTheCommandLineBeforeTheAppAndThePlatform) {
    const std::array<gpu::Api, 2> configured{gpu::Api::OpenGl, gpu::Api::Vulkan};
    EXPECT_EQ(GraphicsApiOrder::resolve("", configured), gpu::Devices::order(configured));
    const std::array<gpu::Api, 1> metal{gpu::Api::Metal};
    EXPECT_EQ(GraphicsApiOrder::resolve("metal", configured), gpu::Devices::order(metal));
    EXPECT_EQ(GraphicsApiOrder::resolve("", {}), gpu::Devices::getApis());
}

TEST(GraphicsApiOrderTest, RefusesANameThatIsNotAGraphicsApi) {
    try {
        static_cast<void>(GraphicsApiOrder::resolve("glide", {}));
        ADD_FAILURE() << "An unknown graphics API was taken.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The graphics API \"glide\" of \"--graphics-api\" is unknown. It is \"metal\", \"direct3D12\", \"direct3D11\", \"vulkan\", \"openGl\", \"openGlEs\", \"webGpu\", \"webGl2\" or \"port\".");
    }

    EXPECT_THROW(static_cast<void>(GraphicsApiOrder::resolve("none", {})), std::invalid_argument);
}

} // namespace haylen::platform
