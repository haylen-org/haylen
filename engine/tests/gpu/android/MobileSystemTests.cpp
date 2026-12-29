#include <gtest/gtest.h>

#include "gpu/support/GpuFixture.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

class GpuMobileSystemTest : public test::GpuFixture {};

// Every Android device is a phone, a tablet, a television or another device of that kind, whatever memory its driver offers, so its apps start with what suits such a device on every graphics API.
TEST_P(GpuMobileSystemTest, CountsEveryAndroidDeviceAsMobile) {
    EXPECT_TRUE(device().getCapabilities().mobileGpu);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuMobileSystemTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);

} // namespace haylen::gpu
