#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "3d/graphics/BehaviorComponent3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/ModelNodes3D.hpp"
#include "3d/graphics/PointerSpace3D.hpp"
#include "3d/graphics/PointerTarget3D.hpp"
#include "3d/graphics/WorldPointers3D.hpp"
#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "nodes/PointerClock.hpp"
#include "nodes/PointerContacts.hpp"

namespace haylen::graphics3d {

// The pointers over the nodes of a tree with `pointer3d` components, a part of the render world of the tree that shows nothing. It turns the pointers that the world hands it into the events of the component nearest above the node that each one meets, drags and pinches the nodes through the rays of the pointers, and tells the behavior graphs of models what the person clicks and hovers.
class NodePointers3D final : public RenderWorld3D::Part, public nodes::PointerContacts<NodePointers3D, PointerSpace3D> {
  public:
    // What the pointers of every tree share: the parts of the 3D graphics, null or empty once its plugin stopped, and the time.
    struct Shared {
        std::shared_ptr<const MeshComponent3D> meshes{};
        std::shared_ptr<BehaviorComponent3D> behaviors{};
        std::shared_ptr<WorldPointers3D> screen{};
        ModelCopies3D* copies = nullptr;
        std::weak_ptr<const nodes::ComponentType> type{};
        std::shared_ptr<nodes::PointerClock> clock = std::make_shared<nodes::PointerClock>();
    };

    NodePointers3D(std::shared_ptr<Shared> services, const nodes3d::NodeTree3D& owner) noexcept : PointerContacts(services->clock), shared(std::move(services)), tree(&owner) {}

    // The world that holds the part, which its pool hands it, and whether a component of the tree hears pointers, without which the views of the world cast none.
    void setWorld(const std::shared_ptr<RenderWorld3D>& value) noexcept {
        world = value;
    }
    void setHearing(bool value) noexcept {
        hearing = value;
    }

    // Lets go of the tree, which ends before the part may.
    void detach() noexcept;

    void prepare(RenderWorld3D&) override {}
    void see(const RenderWorld3D::View& view) override;
    [[nodiscard]] Cover getCover(MeshInstance3D instance, bool pressing) const override;
    [[nodiscard]] bool coversHidden() const override;
    [[nodiscard]] bool takesPointers(MeshInstance3D instance) const override;
    bool handlePointer(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit) override;
    [[nodiscard]] bool isUsingPointer(const ui::PointerEvent& event) const override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& holder) noexcept override;

  private:
    friend class nodes::PointerContacts<NodePointers3D, PointerSpace3D>;

    // The share of the distance to what it grabbed that an aim without a place on the screen travels for a drag.
    static constexpr float kAimSlopShare = 0.02F;

    // The node of the tree that shows an instance of the world, or nothing for one of something else.
    [[nodiscard]] std::optional<nodes3d::Node3D> findNode(MeshInstance3D instance) const;
    [[nodiscard]] Target findTarget(const nodes3d::Node3D& node) const;
    [[nodiscard]] Spot findSpot(const RenderWorld3D::Hit& hit, bool pressing) const;

    // Whether the model that placed the node lets the person do the action with it, by the marks that its behavior graph changes or by those of its file.
    [[nodiscard]] bool allows(const nodes3d::Node3D& node, ModelNodes3D::Action action) const;

    [[nodiscard]] static bool hasAimTravelled(const Press& press, const math::Ray3D& ray) noexcept;
    [[nodiscard]] static Path makePath(const Press& press);

    // The travel of the ray of a drag since its press, in steps, or nothing where the ray misses the axis or the plane.
    [[nodiscard]] static std::optional<math::Vec3> measure(const Press& press, const math::Ray3D& ray);
    static void place(const nodes3d::Node3D& node, math::Vec3 position);

    // The normal of the plane of a pinch, which faces both fingers, where a finger meets that plane, and the turn of the way between the fingers around it.
    [[nodiscard]] static math::Vec3 facePinch(const Press& press, const math::Ray3D& other) noexcept;
    [[nodiscard]] static std::optional<math::Vec3> cast(const math::Ray3D& ray, math::Vec3 normal, math::Vec3 through) noexcept;
    [[nodiscard]] static float getTurn(math::Vec3 from, math::Vec3 to, math::Vec3 normal) noexcept;
    static void describeAim(Pointer3D::Event& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit);

    // How far the origin of the world moved since the start, and the move of an event that waited behind a listener that moved it.
    [[nodiscard]] math::DVec3 getShift() const noexcept {
        return shifted;
    }
    void catchUp(Pointer3D::Event& event, const math::DVec3& stood) const noexcept;

    void feedHover(Contact& contact) const;
    void feedClick(const Contact& contact, const Spot& spot, math::Vec3 point) const;
    [[nodiscard]] static std::int32_t getController(const ui::PointerEvent& event) noexcept;

    std::shared_ptr<Shared> shared;
    const nodes3d::NodeTree3D* tree;
    std::weak_ptr<RenderWorld3D> world;
    math::DVec3 shifted{};
    bool hearing = false;
};

} // namespace haylen::graphics3d
