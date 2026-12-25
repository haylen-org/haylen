#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

#include "PicturesPlugin.h"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/gpu/Device.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics {

// A plugin of C paints a texture, draws it into a render target and reads both back through the contract on the device of each graphics API.
class GpuContractTexturesTest : public ::testing::TestWithParam<gpu::Api> {
  protected:
    static constexpr std::uint32_t kGold = 0xFF20C0F0U;
    static constexpr std::uint32_t kBlue = 0xFFC08040U;
    static constexpr std::uint32_t kGreen = 0xFF00FF00U;

    void SetUp() override {
        if (GetParam() == gpu::Api::None) {
            FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
        }

        errors = std::make_unique<test::LoggedErrors>();
        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<gpu::Device> {
            return test::GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        try {
            fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice, .appPlugins = {{.id = "c-pictures", .entry = &haylen_plugin_c_pictures}}});
        } catch (const std::runtime_error& failure) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << failure.what();
            }

            GTEST_SKIP() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\" cannot start on this machine: " << failure.what();
        }
    }

    void TearDown() override {
        fixture.reset();
        surface.reset();
        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    static void fail(void*, HaylenString message, HaylenString) {
        ADD_FAILURE() << std::string(message.data, message.size);
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    HaylenError error{.user = nullptr, .write = &fail};
};

TEST_P(GpuContractTexturesTest, APluginReadsTheRegionsThatItPainted) {
    fixture->frames(1);
    const HaylenObject object = fixture->engine().findObject(core::Names::intern(TEST_PICTURES_SERVICE));
    const auto& pictures = *static_cast<const TestPicturesTable*>(object.table);
    ASSERT_EQ(pictures.paint(object.self, 0, 0, TEST_PICTURE_SIDE, TEST_PICTURE_SIDE, kBlue, &error), HAYLEN_RESULT_OK);
    fixture->frames(1);

    // The second region reaches the texture alone, in a frame after the one that filled it.
    ASSERT_EQ(pictures.paint(object.self, 1, 2, 2, 1, kGold, &error), HAYLEN_RESULT_OK);
    ASSERT_EQ(pictures.read(object.self, &error), HAYLEN_RESULT_OK);
    ASSERT_TRUE(fixture->frameUntil([&] { return pictures.getReads(object.self) == 1; }));
    for (std::uint32_t y = 0; y < TEST_PICTURE_SIDE; ++y) {
        for (std::uint32_t x = 0; x < TEST_PICTURE_SIDE; ++x) {
            const bool painted = y == 2 && (x == 1 || x == 2);
            EXPECT_EQ(pictures.getPixel(object.self, x, y), painted ? kGold : kBlue) << "The pixel " << x << ", " << y;
        }
    }
}

// The plugin draws its picture and a mesh into a render target, over a canvas that starts transparent, and reads the pixels that the canvas left.
TEST_P(GpuContractTexturesTest, APluginDrawsItsTextureAndAMeshIntoATarget) {
    fixture->frames(1);
    const HaylenObject object = fixture->engine().findObject(core::Names::intern(TEST_PICTURES_SERVICE));
    const auto& pictures = *static_cast<const TestPicturesTable*>(object.table);
    ASSERT_EQ(pictures.paint(object.self, 0, 0, TEST_PICTURE_SIDE, TEST_PICTURE_SIDE, kBlue, &error), HAYLEN_RESULT_OK);
    ASSERT_EQ(pictures.paint(object.self, 0, 3, 1, 1, kGold, &error), HAYLEN_RESULT_OK);
    static_cast<void>(test::FrameRenderer::renderOnce(*fixture, [&](core::Engine&) { ASSERT_EQ(pictures.drawTarget(object.self, &error), HAYLEN_RESULT_OK); }));

    ASSERT_EQ(pictures.readTarget(object.self, &error), HAYLEN_RESULT_OK);
    ASSERT_TRUE(fixture->frameUntil([&] { return pictures.getReads(object.self) == 1; }));
    EXPECT_EQ(pictures.getPixel(object.self, 0, 0), kBlue);
    EXPECT_EQ(pictures.getPixel(object.self, 0, 3), kGold);
    EXPECT_EQ(pictures.getPixel(object.self, 3, 1), kGreen);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuContractTexturesTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuContractTexturesTest);

} // namespace haylen::graphics
