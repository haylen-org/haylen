#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoPiece.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The transform gizmo of an editor in a 3D world, for editors inside an app and for tools: a `graphics::Gizmo` seen through a camera, whose pieces draw as meshes of a render world through the 3D renderer. Each piece draws twice in an unlit look that no light changes: once among the surfaces of the world, where what lies in front of it hides it, and once faded in the overlay queue, so the part that hides still shows through. The meshes take the layers of the gizmo, cast no shadow and are not pickable, so the raycasts of the world never meet them. The camera must outlive each call that takes it.
class Gizmo3D final {
  public:
    // The opacity of the pieces where the surfaces of the world hide them.
    static constexpr float kHiddenOpacity = 0.3F;

    // The share of the tube of a ring over its radius to which the meshes of rings round, and the most meshes of rings of different tubes that the gizmo keeps.
    static constexpr float kTubeStep = 1.0e-3F;
    static constexpr std::size_t kMaxRingMeshes = 4;

    // Throws as `graphics::Gizmo::Options::check` does.
    Gizmo3D(graphics::Device& device, const graphics::Gizmo::Options& options);
    ~Gizmo3D();

    Gizmo3D(const Gizmo3D&) = delete;
    Gizmo3D& operator=(const Gizmo3D&) = delete;

    // The view of a camera over a destination, such as the visible area of the screen in design units, which the gizmo and its handles see through.
    [[nodiscard]] static graphics::GizmoView getView(const Camera3D& camera, const math::Rect2D& destination);

    [[nodiscard]] graphics::Gizmo& getGizmo() noexcept {
        return gizmo;
    }
    [[nodiscard]] const graphics::Gizmo& getGizmo() const noexcept {
        return gizmo;
    }

    // Follows the input of a frame through the camera over the destination and draws the result, as `graphics::Gizmo::update` and `draw` do, and returns whether a handle changed what it changes.
    bool update(const Camera3D& camera, const math::Rect2D& destination, const graphics::Gizmo::Input& input, float deltaTime);

    // Lays the gizmo out through the camera over the destination and places its pieces in its world, or hides them while the gizmo is hidden.
    void draw(const Camera3D& camera, const math::Rect2D& destination);

    // The world that the gizmo draws into, or none, which takes its meshes out of the world it drew into before.
    [[nodiscard]] const std::shared_ptr<RenderWorld3D>& getWorld() const noexcept {
        return world;
    }
    void setWorld(std::shared_ptr<RenderWorld3D> value);

    // Whether the gizmo draws, which a hidden gizmo does not, while its target keeps its transform.
    [[nodiscard]] bool isVisible() const noexcept {
        return visible;
    }
    void setVisible(bool value);

    // The layers of the meshes of the gizmo, which the cameras that show it share.
    [[nodiscard]] std::uint32_t getLayers() const noexcept {
        return layers;
    }
    void setLayers(std::uint32_t value);

  private:
    // The two instances of a piece, among the surfaces of the world and in the overlay queue, with what they last showed.
    struct Slot {
        MeshInstance3D surface{};
        MeshInstance3D overlay{};
        graphics::GizmoPiece::Shape shape = graphics::GizmoPiece::Shape::Line;
        float tube = 0.0F;
        math::Mat4 transform = math::Mat4::identity();
        math::Color color = math::Color::white();
        bool shown = true;
    };

    // A mesh of a ring and the rounded share of its tube.
    struct RingMesh {
        float tube = 0.0F;
        Mesh3D mesh{};
    };

    // Places the pieces that the gizmo laid out in its world, or hides them while the gizmo is hidden.
    void placePieces();

    // Makes the meshes of the unit shapes and the two materials the first time the gizmo draws.
    void prepare();
    [[nodiscard]] const Mesh3D& getMesh(const graphics::GizmoPiece& piece);
    void place(std::size_t index, const graphics::GizmoPiece& piece);
    void hideFrom(std::size_t index);
    void removeInstances();

    graphics::Device& device;
    graphics::Gizmo gizmo;
    std::shared_ptr<RenderWorld3D> world;
    std::vector<Slot> slots;
    std::array<Mesh3D, 5> meshes{};
    std::vector<RingMesh> rings;
    Material3D surfaceMaterial{};
    Material3D overlayMaterial{};
    std::uint32_t layers = 0xFFFFFFFFU;
    bool visible = true;
};

} // namespace haylen::graphics3d
