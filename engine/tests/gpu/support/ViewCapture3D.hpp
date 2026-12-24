#pragma once

#include <chrono>
#include <memory>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::test {

// Draws a view of a world of 3D into a render target in the frames of a running app and reads the target back, with the clips of its models held at one moment.
class ViewCapture3D final {
  public:
    ViewCapture3D() = delete;

    // How long the frames of a view, or the read of its target, may take before a test gives up on them.
    static constexpr std::chrono::milliseconds kTimeout = std::chrono::seconds(10);

    // Draws the world through the camera into the target in the frames of the count and in none after them, so the frames that wait for a read add no work to the GPU, and plays frames until the engine completed the last of them, since a device that compiles pipelines in the background shows a view only once they compiled. The target, the world and the camera outlive the app, whose scene draws them. Fails the running test when the frames take longer than the timeout.
    static void draw(EngineFixture& fixture, const graphics::RenderTarget& target, const std::shared_ptr<graphics3d::RenderWorld3D>& world, const graphics3d::Camera3D& camera, int frames, std::chrono::milliseconds timeout = kTimeout);

    // Reads the target as the last frame left it, or fails the running test and returns one transparent pixel.
    [[nodiscard]] static graphics::Image read(EngineFixture& fixture, const graphics::RenderTarget& target, std::chrono::milliseconds timeout = kTimeout);

    // Reads the light of a target of floats as the last frame left it, or fails the running test and returns no light.
    [[nodiscard]] static graphics::Device::TargetLight readLight(EngineFixture& fixture, const graphics::RenderTarget& target, std::chrono::milliseconds timeout = kTimeout);

    // Holds the clip at the time in seconds on the animator that the copy of a model has at its root, so every graphics API draws the same pose.
    static void holdClip(EngineFixture& fixture, const nodes3d::Node3D& root, const animation3d::Clip3D& clip, float time);
};

} // namespace haylen::test
