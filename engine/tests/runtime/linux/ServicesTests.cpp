#include "runtime/linux/Services.hpp"

#include <gtest/gtest.h>

#include <memory>

#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/platform/NativeViewMakersClient.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/linux/Accessibility.hpp"
#include "runtime/sdl/linux/Desktop.hpp"

namespace haylen::platform::linux {

// An app with a window starts its process with these services before it opens anything, so they start and stop without a display.
TEST(ServicesTest, StartsAProcessWithTheServicesOfLinuxAndEndsItAgain) {
    const auto accessibility = std::make_shared<Accessibility>();
    const auto desktop = std::make_shared<platform::sdl::linux::Desktop>();
    // clang-format off
    const auto provide = [&](RuntimePlugin& runtime) {
        Services::provide(runtime, accessibility, desktop);
    };
    // clang-format on
    Process process({.name = "sdl", .provide = provide, .openBundledPackage = &Services::openBundledPackage});

    ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Early));
    ASSERT_TRUE(process.getEmbedding().launch(core::EmbeddingClient::Phase::Platform));
    EXPECT_TRUE(process.getKernel().provides(SystemClient::kName));
    EXPECT_TRUE(process.getKernel().provides(NativeViewMakersClient::kName));
}

} // namespace haylen::platform::linux
