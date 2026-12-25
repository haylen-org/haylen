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
#include "3d/graphics/PointerTarget3D.hpp"
#include "3d/graphics/WorldPointers3D.hpp"
#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/input/PressSeries.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::graphics3d {

// The pointers over the nodes of a tree with `pointer3d` components, a part of the render world of the tree that shows nothing. It turns the pointers that the world hands it into the events of the component nearest above the node that each one meets, drags and pinches the nodes, and tells the behavior graphs of models what the person clicks and hovers. An event reaches the listeners once the state of every pointer is up to date, so a listener may remove the node, cancel the pointer or cast another one.
class NodePointers3D final : public RenderWorld3D::Part {
  public:
    // What the pointers of every tree share: the parts of the 3D graphics, null or empty once its plugin stopped, the time and the frame, the settings of the gestures and the pixels in a point of the screen.
    struct Shared {
        std::shared_ptr<const MeshComponent3D> meshes{};
        std::shared_ptr<BehaviorComponent3D> behaviors{};
        std::shared_ptr<WorldPointers3D> screen{};
        ModelCopies3D* copies = nullptr;
        std::weak_ptr<const nodes::ComponentType> type{};
        std::vector<std::weak_ptr<NodePointers3D>> trees{};
        double seconds = 0.0;
        std::uint64_t frame = 0;
        float longPressDuration = 0.0F;
        input::PressSeries pressSeries{};
        float pixelsPerPoint = 1.0F;
    };

    NodePointers3D(std::shared_ptr<Shared> services, const nodes3d::NodeTree3D& owner) noexcept : shared(std::move(services)), tree(&owner) {}

    // The world that holds the part, which its pool hands it, and whether a component of the tree hears pointers, without which the views of the world cast none.
    void setWorld(const std::shared_ptr<RenderWorld3D>& value) noexcept {
        world = value;
    }
    void setHearing(bool value) noexcept {
        hearing = value;
    }

    // Lets go of the tree, which ends before the part may.
    void detach() noexcept;

    // Tells the long presses of the frame and ends the pointers of the components that went off.
    void update();

    // Ends the presses on a component as cancelled.
    void cancel(const PointerTarget3D& target);

    [[nodiscard]] bool isHovered(const PointerTarget3D& target) const noexcept;
    [[nodiscard]] bool isPressed(const PointerTarget3D& target) const noexcept;
    [[nodiscard]] bool isDragging(const PointerTarget3D& target) const noexcept;

    // Whether a press waits for its long press, which only the time brings.
    [[nodiscard]] bool isWaiting() const noexcept;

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
    using Target = std::shared_ptr<PointerTarget3D>;
    using Kind = Pointer3D::Kind;

    // How far the mouse moves in points of the screen before a press drags instead of clicking, which a hand holds stiller than a finger, and the share of the distance to what it grabbed that an aim without a place on the screen travels for it.
    static constexpr float kMouseSlopPoints = 4.0F;
    static constexpr float kAimSlopShare = 0.02F;

    // The component that hears a pointer and the node of its subtree that the ray met.
    struct Spot {
        Target target{};
        nodes3d::Node3D node{};
    };

    // A drag: the axis or the normal of its plane, with the basis of the steps on that plane, where the node stood, and how far it went.
    struct Drag {
        Pointer3D::Drag constraint = Pointer3D::Drag::None;
        math::Vec3 axis{};
        math::Vec3 first{};
        math::Vec3 second{};
        math::Vec3 origin{};
        math::Vec3 travel{};
    };

    // A press: what it pressed, where and when it started, whether the cameras and the gameplay leave it alone, whether it travelled past the slop, brought its long press, took part in a pinch, after which it drags nothing, and ended before the person let go.
    struct Press {
        Target target{};
        nodes3d::Node3D node{};
        ui::PointerEvent start{};
        math::Ray3D ray{};
        math::Vec3 grab{};
        double seconds = 0.0;
        bool used = false;
        bool travelled = false;
        bool held = false;
        bool pinched = false;
        bool ended = false;
        std::optional<Drag> drag{};
    };

    // A pointer by its last event: the component and the node that it hovers over, whether a behavior graph knows that it does, the last point that it met and its press.
    struct Contact {
        ui::PointerEvent event{};
        math::Ray3D ray{};
        Target over{};
        nodes3d::Node3D node{};
        bool fed = false;
        math::Vec3 point{};
        std::optional<Press> press{};
    };

    // The least share of the span that a pinch started with that its fingers scale and turn by. Closer ones, such as those that meet in one point, have no span to scale by and no direction to turn from.
    static constexpr float kLeastSpan = 0.02F;

    // Two fingers on one component by the ids of their pointers, on the plane through the place of the second one that faces the person.
    struct Pinch {
        std::uint64_t first = 0;
        std::uint64_t second = 0;
        Target target{};
        math::Vec3 middle{};
        math::Vec3 normal{};
        math::Vec3 span{};
        math::Vec3 travel{};
        math::Vec3 delta{};
        float scale = 1.0F;
        float turn = 0.0F;
    };

    // The last click, which the next one follows within the interval on the same component to count on.
    struct Click {
        std::weak_ptr<PointerTarget3D> target{};
        input::MouseButton button = input::MouseButton::Left;
        double seconds = 0.0;
        int count = 0;
    };

    // An event that waits until the state of every pointer is up to date.
    struct Pending {
        Target target{};
        Pointer3D::Event event{};
    };
    using Events = std::vector<Pending>;

    [[nodiscard]] Contact* find(const ui::PointerEvent& event) noexcept;
    [[nodiscard]] const Contact* find(const ui::PointerEvent& event) const noexcept;
    [[nodiscard]] Contact* findFinger(std::uint64_t id) noexcept;
    void drop(const Contact& contact) noexcept;

    // The node of the tree that shows an instance of the world, or nothing for one of something else.
    [[nodiscard]] std::optional<nodes3d::Node3D> findNode(MeshInstance3D instance) const;
    [[nodiscard]] Target findTarget(const nodes3d::Node3D& node) const;
    [[nodiscard]] Spot findSpot(const RenderWorld3D::Hit& hit, ModelNodes3D::Action action) const;
    [[nodiscard]] bool hears(const PointerTarget3D& target) const;

    // Whether the model that placed the node lets the person do the action with it, by the marks that its behavior graph changes or by those of its file.
    [[nodiscard]] bool allows(const nodes3d::Node3D& node, ModelNodes3D::Action action) const;
    [[nodiscard]] static bool isDraggedBy(const PointerTarget3D& target, const ui::PointerEvent& event) noexcept;

    // Each one brings the state of a pointer up to date and adds what the listeners hear of it. The hit is on the component that the pointer hovers over or presses, or null elsewhere.
    [[nodiscard]] bool press(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit& hit, Events& events);
    void release(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit, Events& events);
    [[nodiscard]] bool move(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit, Events& events);
    void hover(Contact& contact, const Spot& spot, const RenderWorld3D::Hit* hit, Events& events);
    void follow(Contact& contact, const RenderWorld3D::Hit* hit, Events& events);
    void click(const Contact& contact, const Spot& spot, const RenderWorld3D::Hit& hit, Events& events);
    void end(Contact& contact, bool cancelled, const RenderWorld3D::Hit* hit, Events& events);

    // Ends a press as cancelled whose component hears no more, such as one of a node that is gone, and returns whether the press goes on.
    bool keepPress(Contact& contact, Events& events);
    void startDrag(Contact& contact, Events& events) const;
    void drag(Contact& contact, const RenderWorld3D::Hit* hit, Events& events) const;
    static void endDrag(Contact& contact, bool cancelled, Events& events);
    void startPinch(Contact& contact, Events& events);
    void pinch(Pinch& fingers, Contact& contact, Events& events);
    void endPinch(const Contact& contact, bool cancelled, Events& events);
    [[nodiscard]] Pinch* findPinch(const Contact& contact) noexcept;

    [[nodiscard]] bool hasTravelled(const Contact& contact) const noexcept;

    // The travel of the ray of a drag since its press, in steps, or nothing where the ray misses the axis or the plane.
    [[nodiscard]] static std::optional<math::Vec3> measure(const Contact& contact, const Drag& drag);
    [[nodiscard]] static Pointer3D::Event describe(const Contact& contact, Kind kind, const nodes3d::Node3D& node, const RenderWorld3D::Hit* hit);
    [[nodiscard]] static Pointer3D::Event describe(const Contact& contact, const Pinch& fingers, Kind kind);

    // Moves the places of an event to an origin moved by the offset.
    static void rebase(Pointer3D::Event& event, const math::DVec3& offset) noexcept;

    // Hands the listeners the events and lets every one hear them, then throws the first failure of a listener.
    void emit(Events& events);

    void feedHover(Contact& contact) const;
    void feedClick(const Contact& contact, const Spot& spot, math::Vec3 point) const;
    [[nodiscard]] static std::int32_t getController(const ui::PointerEvent& event) noexcept;

    std::shared_ptr<Shared> shared;
    const nodes3d::NodeTree3D* tree;
    std::weak_ptr<RenderWorld3D> world;
    std::vector<Contact> contacts;
    std::vector<Pinch> pinches;
    Click lastClick;

    // The storage of the events, which the call that emits takes for itself, since a listener may cast a pointer of its own.
    Events storage;

    // How far the origin of the world moved since the start, by which an event that waits behind a listener that moved it takes the move.
    math::DVec3 shifted{};
    bool hearing = false;
    bool left = false;
};

} // namespace haylen::graphics3d
