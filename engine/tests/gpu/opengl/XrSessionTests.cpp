#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/opengl/Gl.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/xr/RuntimeImages.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::gpu::opengl {

// Draws an XR session of the test runtime through the 3D renderer of a real engine into the textures that the runtime owns, as a runtime of a headset hands them out: both eyes land in their halves of the image, each from its own place, and the textures stay with their owner once the session lets them go.
class GpuXrSessionTest : public ::testing::TestWithParam<Device::Api> {
  public:
    // The flavours of OpenGL among the APIs that the GPU tests run on, whose devices draw into the textures of another owner.
    [[nodiscard]] static std::vector<Device::Api> getFlavours() {
        std::vector<Device::Api> flavours = test::GpuFixture::getTestedApis();
        std::erase_if(flavours, [](Device::Api api) { return api != Device::Api::OpenGl && api != Device::Api::OpenGlEs; });
        return flavours;
    }

  protected:
    static constexpr int kWidth = 2048;
    static constexpr int kHeight = 1024;

    void SetUp() override {
        errors = std::make_unique<test::LoggedErrors>();

        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<Device> {
            return test::GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        try {
            fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        } catch (const std::runtime_error& error) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << core::EnumNames<Device::Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
            }

            GTEST_SKIP() << "The device of \"" << core::EnumNames<Device::Api>::name(GetParam()) << "\" cannot start on this machine: " << error.what();
        }

        ASSERT_TRUE(fixture->readShaders3D());
        ASSERT_TRUE(surface->getSurface().has_value());
        gl.load(*surface->getSurface()->gl, GetParam());
        gl.genTextures(static_cast<Gl::Sizei>(textures.size()), textures.data());
        makeTexture(textures[0], Gl::kSrgb8Alpha8);
        makeTexture(textures[1], Gl::kDepthComponent32f);
    }

    // The world and the engine with its device go before the textures, which the test owns as a runtime does, and the surface they draw into.
    void TearDown() override {
        world.reset();
        const bool started = fixture != nullptr;
        fixture.reset();
        if (started) {
            gl.deleteTextures(static_cast<Gl::Sizei>(textures.size()), textures.data());
        }

        surface.reset();
        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    void makeTexture(Gl::Uint name, Gl::Enum format) {
        gl.bindTexture(Gl::kTexture2d, name);
        gl.texStorage2D(Gl::kTexture2d, 1, format, kWidth, kHeight);
        gl.bindTexture(Gl::kTexture2d, 0);
    }

    // Reads a pixel of the color texture through a framebuffer of the test, once the engine drew its last frame.
    [[nodiscard]] std::array<std::uint8_t, 4> readPixel(int x, int y) {
        Gl::Uint framebuffer = 0;
        gl.genFramebuffers(1, &framebuffer);
        gl.bindFramebuffer(Gl::kReadFramebuffer, framebuffer);
        gl.framebufferTexture2D(Gl::kReadFramebuffer, Gl::kColorAttachment0, Gl::kTexture2d, textures[0], 0);
        EXPECT_EQ(gl.checkFramebufferStatus(Gl::kReadFramebuffer), Gl::kFramebufferComplete);
        std::array<std::uint8_t, 4> pixel{};
        gl.pixelStorei(Gl::kPackAlignment, 1);
        gl.readPixels(x, y, 1, 1, Gl::kRgba, Gl::kUnsignedByte, pixel.data());
        gl.bindFramebuffer(Gl::kReadFramebuffer, 0);
        gl.deleteFramebuffers(1, &framebuffer);
        EXPECT_EQ(gl.getError(), Gl::kNoError);
        return pixel;
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    Gl gl;
    std::array<Gl::Uint, 2> textures{};
    std::shared_ptr<graphics3d::RenderWorld3D> world = std::make_shared<graphics3d::RenderWorld3D>();
};

// A red square 2 centimeters wide stands half a meter in front of the middle of the eyes. The left eye sees it right of the middle of its half and the right eye left of the middle of its half, about 32 pixels from it, and the image keeps both views once the session ended and gave its images back.
TEST_P(GpuXrSessionTest, DrawsEachEyeIntoItsHalfOfTheImageOfTheRuntime) {
    core::Engine& engine = fixture->engine();
    test::TestXrRuntime runtime;
    runtime.grant(xr::Session::Mode::ImmersiveVr);
    runtime.image = {.api = GetParam() == Device::Api::OpenGl ? platform::GpuApi::OpenGl : platform::GpuApi::OpenGlEs, .color = textures[0], .depth = textures[1]};
    static_cast<void>(engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), 0));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    graphics3d::MeshData3D data;
    data.positions = {{-0.01F, -0.01F, 0.0F}, {0.01F, -0.01F, 0.0F}, {0.01F, 0.01F, 0.0F}, {-0.01F, 0.01F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D square = graphics3d::Mesh3D::create(engine.getGraphics(), data);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}});
    static_cast<void>(world->add({.mesh = square, .materials = {red}, .transform = math::Mat4::compose({0.0F, 0.0F, -0.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));

    // The views of the test runtime move along x with each frame, so the camera moves the other way and the eyes stay 3.2 centimeters each side of the origin.
    graphics3d::Camera3D camera;
    camera.clearColor = math::Color::black();
    camera.post.toneMapping = "none";
    // clang-format off
    engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &session, &camera, &runtime](core::Engine& drawing) {
        camera.position = {-static_cast<float>(runtime.begins), -1.6F, 0.0F};
        drawing.getService<graphics3d::Graphics3DPlugin>().getRenderer().renderSession(world, *session, camera);
    }));
    // clang-format on
    fixture->frames(3);
    ASSERT_EQ(engine.getError(), nullptr);

    provided->report(xr::Session::State::Ended);
    fixture->frames(static_cast<int>(xr::RuntimeImages::kKeptFrames) + 2);
    ASSERT_EQ(engine.getError(), nullptr);

    const int middle = kHeight / 2;
    EXPECT_EQ(readPixel(512 + 32, middle), (std::array<std::uint8_t, 4>{255, 0, 0, 255}));
    EXPECT_EQ(readPixel(512 - 32, middle), (std::array<std::uint8_t, 4>{0, 0, 0, 255}));
    EXPECT_EQ(readPixel(1024 + 512 - 32, middle), (std::array<std::uint8_t, 4>{255, 0, 0, 255}));
    EXPECT_EQ(readPixel(1024 + 512 + 32, middle), (std::array<std::uint8_t, 4>{0, 0, 0, 255}));
}

INSTANTIATE_TEST_SUITE_P(Flavours, GpuXrSessionTest, ::testing::ValuesIn(GpuXrSessionTest::getFlavours()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuXrSessionTest);

} // namespace haylen::gpu::opengl
