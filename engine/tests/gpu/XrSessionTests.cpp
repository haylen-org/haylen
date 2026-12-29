#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageOwner.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/RuntimeImages.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/DrawingScene.hpp"
#include "support/Owners.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::gpu {

// Draws an XR session of the test runtime through the 3D renderer of a real engine into images that the test makes with the graphics API of each device, as the runtime of a headset hands them out: both eyes side by side in one image, or each in a layer of its own, with their depth.
class GpuXrSessionTest : public test::Renderer3DFixture {
  protected:
    static constexpr int kEye = 1024;

    // The views that the test draws after the session, each finished on the GPU before the next opens, since a device lets go of what a frame used in the first frame it opens after that frame finished.
    static constexpr int kSettleFrames = 2;

    // The colors of both eyes, four bytes a pixel, in the order of rows of the graphics API.
    struct Eyes {
        std::vector<std::uint8_t> left{};
        std::vector<std::uint8_t> right{};
        std::size_t stereoViews = 0;
    };

    void SetUp() override {
        test::Renderer3DFixture::SetUp();
        if (!IsSkipped() && !HasFatalFailure() && !getDevice().getCapabilities().externalImages) {
            GTEST_SKIP() << "The device draws into no images of other owners.";
        }
    }

    [[nodiscard]] Device& getDevice() {
        return fixture->engine().getGraphics().getGpu();
    }

    // Opens a session whose eyes draw into images of the test, draws the world through it in the frames of the count, ends it and reads the images once the engine let them go. The images stay with the test, which releases them at the end.
    [[nodiscard]] Eyes drawSession(bool layered, int frames) {
        const test::ImageOwner::Layout layout{.width = layered ? kEye : 2 * kEye, .height = kEye, .layers = layered ? 2 : 1};
        const std::unique_ptr<test::ImageOwner> color = test::ImageOwner::make(getDevice(), *surface, layout);
        const std::unique_ptr<test::ImageOwner> depth = test::ImageOwner::make(getDevice(), *surface, {.width = layout.width, .height = layout.height, .layers = layout.layers, .depth = true});

        core::Engine& engine = fixture->engine();
        test::TestXrRuntime runtime;
        runtime.grant(xr::Session::Mode::ImmersiveVr);
        runtime.layered = layered;
        runtime.image = {.api = GetParam(), .color = color->describe().handle, .depth = depth->describe().handle, .colorFormat = xr::SessionClient::ColorFormat::Rgba8};
        const xr::RuntimesClient runtimes = engine.getClient<xr::RuntimesClient>();
        const HaylenHandle added = runtimes.add(runtime.getClient(), test::Owners::make(engine));
        std::shared_ptr<xr::Session> session;
        engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
        test::TestXrRuntime::Session* provided = runtime.getSession();
        if (provided != nullptr) {
            provided->report(xr::Session::State::Ready);
        }

        if (session == nullptr) {
            ADD_FAILURE() << "The test runtime opened no session.";
            runtimes.remove(added);
            return {};
        }

        provided->report(xr::Session::State::Focused);

        // The views of the test runtime move along x with each frame, so the camera moves the other way and the eyes stay each on its side of the origin.
        // clang-format off
        const auto scene = std::make_shared<test::DrawingScene>([this, &session, &runtime](core::Engine& drawing) {
            camera.position = {-static_cast<float>(runtime.begins), -1.6F, 0.0F};
            drawing.getService<graphics3d::Renderer3D>().renderSession(world, *session, camera);
        }, frames);
        // clang-format on
        engine.getService<core::SceneManager>().replace(scene);
        EXPECT_TRUE(fixture->frameUntil([&engine, &scene] { return scene->hasDrawnItsFrames(engine); })) << "The session never drew its frames.";

        Eyes eyes;
        eyes.stereoViews = engine.getService<graphics3d::Renderer3D>().getStats().stereoViews;
        provided->report(xr::Session::State::Ended);
        fixture->frames(static_cast<int>(xr::RuntimeImages::kKeptFrames) + 2);
        EXPECT_EQ(engine.getError(), nullptr);

        const std::vector<std::uint8_t> first = color->read(0);
        eyes.left = layered ? first : takeHalf(first, 0);
        eyes.right = layered ? color->read(1) : takeHalf(first, 1);

        camera.position = {0.0F, 0.0F, 4.0F};
        for (int frame = 0; frame < kSettleFrames; ++frame) {
            static_cast<void>(readScene(1));
        }

        EXPECT_TRUE(color->release());
        EXPECT_TRUE(depth->release());
        session.reset();
        runtimes.remove(added);
        return eyes;
    }

    [[nodiscard]] static std::vector<std::uint8_t> takeHalf(const std::vector<std::uint8_t>& pixels, int half) {
        constexpr std::size_t kRow = static_cast<std::size_t>(kEye) * 4U;
        std::vector<std::uint8_t> taken;
        taken.reserve(kRow * kEye);
        for (std::size_t row = 0; row < static_cast<std::size_t>(kEye); ++row) {
            const auto start = pixels.begin() + static_cast<std::ptrdiff_t>(row * 2U * kRow + static_cast<std::size_t>(half) * kRow);
            taken.insert(taken.end(), start, start + static_cast<std::ptrdiff_t>(kRow));
        }

        return taken;
    }

    // The color of a pixel of the middle row of an eye.
    [[nodiscard]] static math::Color getMiddle(const std::vector<std::uint8_t>& eye, int x) {
        const std::size_t start = (static_cast<std::size_t>(kEye / 2) * static_cast<std::size_t>(kEye) + static_cast<std::size_t>(x)) * 4U;
        return {.r = static_cast<float>(eye.at(start)) / 255.0F, .g = static_cast<float>(eye.at(start + 1)) / 255.0F, .b = static_cast<float>(eye.at(start + 2)) / 255.0F, .a = static_cast<float>(eye.at(start + 3)) / 255.0F};
    }

    // How many pixels of two eyes differ in a channel by more than the tolerance in 255ths.
    [[nodiscard]] static int countDiffering(const std::vector<std::uint8_t>& first, const std::vector<std::uint8_t>& second, int tolerance) {
        int differing = 0;
        for (std::size_t pixel = 0; pixel + 3 < std::min(first.size(), second.size()); pixel += 4) {
            int largest = 0;
            for (std::size_t channel = 0; channel < 4; ++channel) {
                largest = std::max(largest, std::abs(static_cast<int>(first[pixel + channel]) - static_cast<int>(second[pixel + channel])));
            }

            differing += largest > tolerance ? 1 : 0;
        }

        return differing;
    }

    void addSurface(const graphics3d::Mesh3D& mesh, const graphics3d::Material3D::Options& material, math::Vec3 position, math::Quat rotation = math::Quat::identity()) {
        static_cast<void>(world->add({.mesh = mesh, .materials = {graphics3d::Material3D::create(material)}, .transform = placedAt(position, rotation), .castsShadows = true}));
    }

    // A room with something for each effect of the camera: a polished floor that reflects, boxes that shade the corners and cast the shadows of the sun, a box that glows past the bloom, a pane of tinted glass before them and a lamp.
    void buildRoom() {
        const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
        addSurface(makeQuad(8.0F), {.baseColor = {.r = 0.5F, .g = 0.55F, .b = 0.6F, .a = 1.0F}, .metallic = 0.5F, .roughness = 0.2F}, {0.0F, -1.0F, -3.0F}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F));
        addSurface(box, {.baseColor = {.r = 0.8F, .g = 0.4F, .b = 0.2F, .a = 1.0F}, .roughness = 0.6F}, {-0.8F, -0.5F, -3.0F});
        addSurface(box, {.baseColor = {.r = 0.3F, .g = 0.6F, .b = 0.4F, .a = 1.0F}, .roughness = 0.6F}, {0.3F, -0.5F, -4.0F});
        addSurface(box, {.baseColor = math::Color::black(), .emissiveColor = {.r = 1.0F, .g = 0.8F, .b = 0.4F, .a = 1.0F}, .emissiveStrength = 6.0F}, {1.4F, -0.5F, -3.5F});
        addSurface(makeQuad(1.0F), {.baseColor = {.r = 0.2F, .g = 0.4F, .b = 0.9F, .a = 0.4F}, .alphaMode = graphics3d::Material3D::AlphaMode::Blend}, {0.0F, 0.0F, -2.0F});
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {-0.4F, -1.0F, -0.3F}, .castsShadows = castsShadows()}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 3.0F, .position = {0.0F, 1.0F, -2.5F}, .range = 6.0F}));
    }
};

// A red square 2 centimeters wide stands half a meter in front of the middle of the eyes. The left eye sees it right of the middle of its half and the right eye left of the middle of its half, about 31 pixels from it, and the image keeps both views once the session ended and gave its images back.
TEST_P(GpuXrSessionTest, DrawsEachEyeIntoItsHalfOfTheImageOfTheRuntime) {
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    addSurface(makeQuad(0.02F), {.model = graphics3d::Material3D::Model::Unlit, .baseColor = red}, {0.0F, 0.0F, -0.5F});
    const Eyes eyes = drawSession(false, 3);
    ASSERT_FALSE(eyes.left.empty());

    constexpr int kMiddle = kEye / 2;
    EXPECT_EQ(getMiddle(eyes.left, kMiddle + 32), red);
    EXPECT_EQ(getMiddle(eyes.left, kMiddle - 32), math::Color::black());
    EXPECT_EQ(getMiddle(eyes.right, kMiddle - 32), red);
    EXPECT_EQ(getMiddle(eyes.right, kMiddle + 32), math::Color::black());
}

// The eyes draw in one pass of two views on a device whose passes of two views tell the faces of the surfaces, and in a pass each on every other one. The eyes that draw in one pass show what they show in a pass each, with every effect of the camera at work. A surface that takes no tone mapping, which stands hidden behind a box, makes the eyes draw apart and changes no pixel, since the view takes no curve.
TEST_P(GpuXrSessionTest, DrawsBothEyesTogetherAsInAPassForEach) {
    const Device::Capabilities& capabilities = getDevice().getCapabilities();
    const bool merges = capabilities.multiview && capabilities.multiviewFaces && capabilities.depthLayers;

    // clang-format off
    const auto draw = [this](bool apart) {
        restartEngine();
        buildRoom();
        if (apart) {
            addSurface(makeQuad(0.1F), {.model = graphics3d::Material3D::Model::Unlit, .toneMapped = false}, {-0.8F, -0.5F, -3.8F});
        }

        camera.antialiasing = "fxaa";
        camera.effects = {"ambientOcclusion", "screenReflections"};
        camera.post.effects = {{"bloom"}};
        return drawSession(true, 4);
    };
    // clang-format on
    const Eyes together = draw(false);
    const Eyes apart = draw(true);
    ASSERT_EQ(together.stereoViews, merges ? 1U : 0U);
    ASSERT_EQ(apart.stereoViews, 0U);
    ASSERT_EQ(together.left.size(), apart.left.size());

    // The two eyes stand apart, so an eye that took the picture of the other one differs in far more pixels than the edges that the two programs may round to another pixel.
    constexpr int kTolerance = 3;
    constexpr int kAllowed = kEye * kEye / 200;
    EXPECT_GT(countDiffering(together.left, together.right, kTolerance), 4 * kAllowed);
    EXPECT_LE(countDiffering(together.left, apart.left, kTolerance), kAllowed);
    EXPECT_LE(countDiffering(together.right, apart.right, kTolerance), kAllowed);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuXrSessionTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuXrSessionTest);

} // namespace haylen::gpu
