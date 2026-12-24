#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ImageLayout3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Layer.hpp"
#include "haylen/xr/RuntimeImages.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The views of the XR sessions that `Renderer3D::renderSession` draws: the camera of each eye, which shows the image of the camera of its view behind the world, hides the world behind the room by the depth of the view and takes the ambient light of the room where the runtime publishes them, the group camera that spans them, the render targets over the images of the runtime, and the layers that the runtime of a session does not compose, which it draws into the views itself as unlit surfaces of a world of its own, each layer in a view of its own after the world and the layers before it, without the depth of the world, as a runtime composes them.
class SessionViews3D final {
  public:
    // The most views of one frame of a session.
    static constexpr std::size_t kMaxViews = 4;

    // The angle in radians that each segment of the surface of a curved layer spans.
    static constexpr float kSegmentAngle = 0.05F;

    SessionViews3D(graphics::Device& value, graphics::FrameComposer& frames) noexcept : device(value), composer(frames), images(value) {}

    // Takes the depths of the session into new images, since those that held them went with their GPU device.
    void forget() noexcept {
        depthImages = {};
    }

    void render(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, const Camera3D& camera, const Renderer3D::SessionOptions& options, std::uint64_t frame);

    // Lets go of the render targets over images that no frame named for a while, such as those of a session that ended, and of the images of the layers that left their session.
    void endFrame(std::uint64_t frame) noexcept;

  private:
    // The texture of the depth of a view and the revision of the depth that its pixels hold.
    struct DepthImage {
        graphics::Texture texture{};
        std::uint64_t revision = 0;
    };

    // A layer that the views draw: the layer, the shape that its meshes were made for, and its instances, one for both eyes, whose material gives each eye its half of a stereo layout, or one for each face of a cube.
    struct DrawnLayer {
        std::weak_ptr<xr::Layer> layer;
        xr::Layer::Shape shape{};
        float far = 0.0F;
        std::vector<MeshInstance3D> instances;
    };

    void placeEyes(const xr::Session& session, const Camera3D& camera, const Renderer3D::SessionOptions& options);
    void showCameraImage(Camera3D& eye, const xr::Session::Camera& image);
    void showDepth(Camera3D& eye, const xr::Session::Depth& depth);
    void followLight(const xr::Session& session, const RenderWorld3D& world, const Camera3D& camera);

    [[nodiscard]] static float getYaw(const math::Quat& rotation) noexcept;
    void placeGroup(const Camera3D& camera);
    std::optional<std::size_t> drawImage(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, std::size_t first, const Renderer3D::SessionOptions& options, std::uint64_t frame);
    void mirror(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const Renderer3D::SessionOptions& options);
    void dropLayers() noexcept;
    void followLayers(const xr::Session& session, const Camera3D& camera);
    void buildLayer(DrawnLayer& entry, const xr::Layer& layer, float far);
    void placeLayer(const DrawnLayer& entry, std::size_t index, const xr::Session& session, const Camera3D& camera);
    void drawLayers(Renderer3D& renderer, const Camera3D& eye, int order);

    [[nodiscard]] static float getFarDistance(const Camera3D& camera) noexcept;

    [[nodiscard]] static MeshData3D makeMesh(const xr::Layer::Shape& shape, float far, std::size_t face);
    [[nodiscard]] static bool isLayerPair(const xr::Session::Target& first, const xr::Session::Target& second) noexcept;
    [[nodiscard]] static bool isFar(const xr::Layer::Shape& shape) noexcept;
    [[nodiscard]] static bool isSameShape(const xr::Layer::Shape& first, const xr::Layer::Shape& second) noexcept;
    [[nodiscard]] static std::uint32_t getLayerBit(std::size_t layer) noexcept;
    [[nodiscard]] static ImageLayout3D getImageLayout(xr::Layer::Layout layout) noexcept;

    graphics::Device& device;
    graphics::FrameComposer& composer;
    xr::RuntimeImages images;
    std::array<Camera3D, kMaxViews> eyes{};
    std::array<DepthImage, kMaxViews> depthImages{};
    std::vector<std::uint16_t> halves;
    std::array<const Camera3D*, kMaxViews> drawn{};
    Camera3D group{};
    Camera3D mirrored{};
    Camera3D layerEye{};
    math::Vec3 head{};
    std::size_t viewCount = 0;
    std::shared_ptr<RenderWorld3D> layerWorld;
    std::optional<lighting3d::Environment3D> estimate;
    std::vector<DrawnLayer> layers;
};

} // namespace haylen::graphics3d
