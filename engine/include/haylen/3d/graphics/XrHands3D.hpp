#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The hands that the runtime or an extension of an XR session tracks, drawn in a 3D world as a sphere for each joint of the hand skeleton of XR, of the radius of the joint, and a bone between each two joints that a bone joins. The tips of the thumb and of the index finger take the active color as the hand pinches. A hand shows while it is tracked and the session runs. The meshes are unlit, cast no shadow, take the layers of the options and are not pickable, so the raycasts of the world never meet them. The camera places the space of the session in the world, as `Renderer3D::renderSession` does.
class XrHands3D final {
  public:
    struct Options {
        bool joints = true;
        bool bones = true;
        std::uint32_t layers = 0xFFFFFFFFU;
        math::Color color{.r = 0.85F, .g = 0.87F, .b = 0.9F, .a = 1.0F};
        math::Color activeColor{.r = 0.33F, .g = 0.67F, .b = 1.0F, .a = 1.0F};

        // Throws `std::invalid_argument` for a color that is not finite.
        void check() const;
    };

    // The radius of a joint whose runtime reports none, in meters.
    static constexpr float kJointRadius = 0.008F;

    // The share of the radius of the smaller of its two joints that a bone takes.
    static constexpr float kBoneShare = 0.5F;

    // Throws `std::invalid_argument` without a world, or as `Options::check` does.
    XrHands3D(graphics::Device& device, std::shared_ptr<RenderWorld3D> world, const Options& options);
    ~XrHands3D();

    XrHands3D(const XrHands3D&) = delete;
    XrHands3D& operator=(const XrHands3D&) = delete;

    // Places the joints and the bones of the hands of the frame of the session, and hides a hand that is not tracked, or both while the session does not run.
    void update(const xr::Session& session, const Camera3D& camera);

    [[nodiscard]] const std::shared_ptr<RenderWorld3D>& getWorld() const noexcept {
        return world;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Takes the options from the next update on. Throws as `Options::check` does.
    void setOptions(const Options& value);

  private:
    // The instances of one hand, which stay while the hands stay.
    struct Model {
        std::array<MeshInstance3D, xr::Hand::kJoints> joints{};
        std::array<MeshInstance3D, xr::Hand::kBones.size()> bones{};
    };

    void prepare();
    void place(Model& model, const xr::Hand& hand, const Camera3D& camera);
    void hide(const Model& model);
    void removeInstance(MeshInstance3D instance);
    [[nodiscard]] static float getRadius(const xr::TrackingClient::Joint& joint) noexcept;

    graphics::Device& device;
    std::shared_ptr<RenderWorld3D> world;
    Options options;
    Mesh3D jointMesh{};
    Mesh3D boneMesh{};
    Material3D material{};
    std::array<Model, 2> models{};
    bool prepared = false;
};

} // namespace haylen::graphics3d
