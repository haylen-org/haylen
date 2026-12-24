#pragma once

#include <gtest/gtest.h>

#include <memory>
#include <string_view>
#include <vector>

#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::test {

// Draws a world of 3D with the renderer of a real engine on the device of each graphics API, through a capture into a render target that a test reads back. The view keeps its light in half floats with one sample on black, from 4 meters in front of the origin and without a curve of tone mapping, so every device draws the same pixels and a test reads the light as the surfaces sent it.
class Renderer3DFixture : public ::testing::TestWithParam<gpu::Api> {
  protected:
    static constexpr int kSize = 64;

    // Whether the lights of 3D cast shadows on the device, which a driver of the table of driver issues keeps from them.
    static constexpr std::string_view kNoShadows = "The device breaks the comparisons of the shadow maps of 3D where a draw also reads their depths, which the capability \"depthReadsBesideComparisons\" tells, so its lights cast no shadows and its transmissive surfaces show no light behind them.";

    // Starts the engine of the test, unless a suite already gave the test the engine and the surface of the test before it.
    void SetUp() override;
    void TearDown() override;

    [[nodiscard]] bool castsShadows() const;

    // Whether the device samples the depth image of 3D views, which the G-buffer keeps for the surfaces that read it, such as the transmissive ones.
    [[nodiscard]] bool samplesViewDepth();

    // Draws the next image of a sequence on a fresh engine, whose views count their frames, and with them the jitter and the noise of their effects, from the first, whatever frames the read of the image before drew while it waited.
    void restartEngine();

    void useSize(int side);

    // Gives the view a target of half floats that takes its linear light, above 1 too, for the cases that compute the light they expect, in place of the target of 8 bits that holds its colors of sRGB.
    void useLight();

    // A square of the side that faces the camera, with normals and texture coordinates that grow to the right and down.
    [[nodiscard]] graphics3d::Mesh3D makeQuad(float side);

    [[nodiscard]] static math::Mat4 placedAt(math::Vec3 position, math::Quat rotation = math::Quat::identity(), float scale = 1.0F);

    // Draws the world through the camera into the target in the frames of the count, as `ViewCapture3D::draw` does.
    void drawFrames(int frames);

    // Reads the target as the view drew it in its frame of the count, from 1 for its first frame.
    [[nodiscard]] graphics::Image readScene(int frame);

    // Reads a render target as the last frame left it.
    [[nodiscard]] graphics::Image readTarget(const graphics::RenderTarget& source);

    // Reads the light of the target of `useLight` as the view drew it in its frame of the count, as `readScene` reads its image.
    [[nodiscard]] graphics::Device::TargetLight readLight(int frame);

    // Reads the light of the target of `useLight` as the last frame left it.
    [[nodiscard]] graphics::Device::TargetLight readTargetLight();

    // The plugins of the contract that the engine of the test takes, which a test names before its engine starts.
    std::vector<core::AppPlugins::Entry> appPlugins;
    std::unique_ptr<LoggedErrors> errors;
    std::unique_ptr<OffscreenSurface> surface;
    std::unique_ptr<EngineFixture> fixture;
    graphics::RenderTarget target;
    graphics3d::Camera3D camera;
    std::shared_ptr<graphics3d::RenderWorld3D> world = std::make_shared<graphics3d::RenderWorld3D>();

  private:
    void startEngine();
};

} // namespace haylen::test
