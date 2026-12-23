#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::test {

// Shows one glTF file alone, framed whole in the light of a studio, in a real engine on the device of one graphics API. A model with clips holds the pose of the middle of its first one, so every graphics API draws the same moment.
class SampleView3D final {
  public:
    // The app of the view reads its assets from the content folder of the package. Throws `std::runtime_error` for a graphics API that cannot start on this machine.
    SampleView3D(gpu::Api api, std::shared_ptr<const io::Package> samples);

    // Loads the file and places its model in the view. Throws the error of the engine for a file that does not load.
    void place(const std::string& file);

    // Draws the view as it is, which shows only the clear color before a model is in it.
    [[nodiscard]] graphics::Image draw();

    // Writes the placed model into the bytes of a GLB file, or throws `std::runtime_error` with the reason that the engine gives.
    [[nodiscard]] std::vector<std::uint8_t> write();

  private:
    static constexpr int kSize = 512;
    // The bounds of the frames of the largest models in a build without optimization, whose pipelines compile on a software rasterizer, and of the files that hold their textures as PNG images.
    static constexpr std::chrono::milliseconds kDrawTimeout = std::chrono::minutes(2);
    static constexpr std::chrono::milliseconds kWriteTimeout = std::chrono::minutes(5);

    // The direction from a model to the camera, a little above its front and to its right.
    static constexpr math::Vec3 kDirection{0.4F, 0.3F, 1.0F};
    static constexpr float kFieldOfView = 0.7F;
    static constexpr float kMargin = 1.05F;

    void holdFirstClip(const std::string& clip, float duration);
    void frame(const math::Box3D& bounds);
    [[nodiscard]] static lighting3d::Environment3D makeStudio();

    std::unique_ptr<OffscreenSurface> surface;
    std::unique_ptr<EngineFixture> fixture;
    graphics::RenderTarget target;
    graphics3d::Camera3D camera;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<graphics3d::RenderWorld3D> scene = std::make_shared<graphics3d::RenderWorld3D>();
    nodes3d::Node3D root;
};

} // namespace haylen::test
