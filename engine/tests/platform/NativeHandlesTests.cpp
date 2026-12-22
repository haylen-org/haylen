#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "haylen/platform/NativeHandlesClient.hpp"
#include "platform/NativeHandlesService.hpp"

namespace haylen::platform {

// The handles of the window that a platform hands the engine parts of plugins through the contract.
class NativeHandlesTest : public ::testing::Test {
  protected:
    std::string canvas = "#haylen-canvas";
    int window = 0;
};

TEST_F(NativeHandlesTest, HandsTheHandlesOfTheWindowThroughTheContract) {
    // clang-format off
    NativeHandlesService service([this] {
        return NativeHandlesClient::Handles{.system = NativeHandlesClient::System::Web, .window = reinterpret_cast<std::uint64_t>(&window), .canvas = canvas, .frameOnMain = true};
    });
    // clang-format on
    const NativeHandlesClient::Handles handles = service.getClient().get();

    EXPECT_EQ(handles.system, NativeHandlesClient::System::Web);
    EXPECT_EQ(handles.window, reinterpret_cast<std::uint64_t>(&window));
    EXPECT_EQ(handles.canvas, "#haylen-canvas");
    EXPECT_TRUE(handles.frameOnMain);
    EXPECT_EQ(handles.activity, 0U);
}

TEST_F(NativeHandlesTest, APlatformWithoutAWindowOfTheSystemHandsNone) {
    const NativeHandlesClient client;
    const NativeHandlesClient::Handles handles = client.get();

    EXPECT_FALSE(client.isPresent());
    EXPECT_EQ(handles.system, NativeHandlesClient::System::None);
    EXPECT_EQ(handles.window, 0U);
}

} // namespace haylen::platform
