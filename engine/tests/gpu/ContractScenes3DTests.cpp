#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "ScenePlugin.h"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Device.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// A plugin of C draws a world of a mesh and a model of its own under a light of its own into a render target through the contract, on the device of each graphics API.
class GpuContractScenes3DTest : public ::testing::TestWithParam<gpu::Api> {
  protected:
    // A green triangle at (0, 0, 0), (1, 0, 0) and (0, 1, 0) that faces positive `z`, with its positions and normals in the text.
    static constexpr std::string_view kTriangle = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],"materials":[{"pbrMetallicRoughness":{"baseColorFactor":[0,1,0,1],"metallicFactor":0}}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1},"material":0}]}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":0,"byteOffset":36,"componentType":5126,"count":3,"type":"VEC3"}],"bufferViews":[{"buffer":0,"byteLength":72,"byteStride":12}],"buffers":[{"byteLength":72,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/"}]})";

    // The middle of the square and a point inside the triangle, where the test puts them.
    static constexpr std::uint32_t kSquare = 4;
    static constexpr std::uint32_t kTriangleSide = 12;
    static constexpr std::uint32_t kRow = 8;
    static constexpr std::uint8_t kLit = 100;
    static constexpr std::uint8_t kDark = 8;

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
            fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice, .appPlugins = {{.id = "c-scene", .entry = &haylen_plugin_c_scene}}});
        } catch (const std::runtime_error& failure) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << failure.what();
            }

            GTEST_SKIP() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\" cannot start on this machine: " << failure.what();
        }

        ASSERT_TRUE(fixture->readShaders3D());
        object = fixture->engine().findObject(core::Names::intern(TEST_SCENE_SERVICE));
    }

    void TearDown() override {
        fixture.reset();
        surface.reset();
        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    [[nodiscard]] const TestSceneTable& getScene() const {
        return *static_cast<const TestSceneTable*>(object.table);
    }

    // Draws the view until a frame shows it whole and reads its pixels back into the plugin.
    void capture() {
        // clang-format off
        const auto scene = std::make_shared<test::DrawingScene>([this](core::Engine&) {
            EXPECT_EQ(getScene().render(object.self, &error), HAYLEN_RESULT_OK);
        }, 1);
        // clang-format on
        fixture->engine().getService<core::SceneManager>().replace(scene);
        ASSERT_TRUE(fixture->frameUntil([&] { return scene->hasDrawnItsFrames(fixture->engine()); })) << "The view never drew whole.";

        const std::uint32_t reads = getScene().getReads(object.self);
        ASSERT_EQ(getScene().read(object.self, &error), HAYLEN_RESULT_OK);
        ASSERT_TRUE(fixture->frameUntil([&] { return getScene().getReads(object.self) == reads + 1; })) << "The pixels never came back.";
    }

    // The red, green or blue of a pixel in the row of the test, by its place in the color.
    [[nodiscard]] std::uint8_t getChannel(std::uint32_t x, std::uint32_t channel) const {
        return static_cast<std::uint8_t>(getScene().getPixel(object.self, x, kRow) >> (channel * 8U));
    }

    void expectDark() const {
        for (const std::uint32_t x : {kSquare, kTriangleSide}) {
            for (std::uint32_t channel = 0; channel < 3; ++channel) {
                EXPECT_LT(getChannel(x, channel), kDark) << "The channel " << channel << " of the pixel " << x;
            }
        }
    }

    static void fail(void*, HaylenString message, HaylenString) {
        ADD_FAILURE() << std::string(message.data, message.size);
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    HaylenObject object{};
    HaylenError error{.user = nullptr, .write = &fail};
};

// The view is dark before the square and the model move into it, shows each in its own color under the light, and is dark again once the light goes.
TEST_P(GpuContractScenes3DTest, APluginDrawsAMeshAndAModelUnderItsLight) {
    ASSERT_EQ(getScene().decodeModel(object.self, kTriangle.data(), kTriangle.size(), &error), HAYLEN_RESULT_OK);
    ASSERT_TRUE(fixture->frameUntil([&] { return getScene().hasModel(object.self); }));
    capture();
    expectDark();

    ASSERT_EQ(getScene().move(object.self, {-0.5F, 0.0F, 0.0F}, {0.25F, -0.25F, 0.0F}, &error), HAYLEN_RESULT_OK);
    capture();
    EXPECT_GT(getChannel(kSquare, 0), kLit);
    EXPECT_LT(getChannel(kSquare, 1), kLit);
    EXPECT_GT(getChannel(kTriangleSide, 1), kLit);
    EXPECT_LT(getChannel(kTriangleSide, 0), kLit);

    ASSERT_EQ(getScene().setLit(object.self, false, &error), HAYLEN_RESULT_OK);
    capture();
    expectDark();
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuContractScenes3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuContractScenes3DTest);

} // namespace haylen::graphics3d
