#include "3d/graphics/NodePointers3D.hpp"

#include <cmath>
#include <tuple>

#include "3d/graphics/PointerComponent3D.hpp"
#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/nodes/NodePlacer3D.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoDrag.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::graphics3d {

void NodePointers3D::detach() noexcept {
    contacts.clear();
    pinches.clear();
    tree = nullptr;
    hearing = false;
}

std::optional<nodes3d::Node3D> NodePointers3D::findNode(MeshInstance3D instance) const {
    const std::shared_ptr<RenderWorld3D> held = world.lock();
    const std::optional<nodes3d::Node3D> node = held && shared->meshes ? shared->meshes->findNode(*held, instance) : std::nullopt;
    return node && &node->getTree() == tree ? node : std::nullopt;
}

NodePointers3D::Target NodePointers3D::findTarget(const nodes3d::Node3D& node) const {
    const std::shared_ptr<const nodes::ComponentType> type = shared->type.lock();
    if (!type) {
        return nullptr;
    }

    for (nodes3d::Node3D above = node; above.isValid(); above = above.getParent()) {
        const nodes::Component component = above.findComponent(type);
        Target target = component.isValid() ? PointerComponent3D::find(component).target : nullptr;
        if (target && hears(*target)) {
            return target;
        }
    }

    return nullptr;
}

NodePointers3D::Spot NodePointers3D::findSpot(const RenderWorld3D::Hit& hit, bool pressing) const {
    const std::optional<nodes3d::Node3D> node = findNode(hit.instance);
    Target target = node ? findTarget(*node) : nullptr;
    return target && allows(*node, pressing ? ModelNodes3D::Action::Select : ModelNodes3D::Action::Hover) ? Spot{.target = std::move(target), .node = *node} : Spot{};
}

bool NodePointers3D::allows(const nodes3d::Node3D& node, ModelNodes3D::Action action) const {
    if (shared->behaviors) {
        if (const std::optional<BehaviorComponent3D::Owner> owner = BehaviorComponent3D::findOwner(shared->behaviors, node)) {
            return owner->behavior->target->getNodes().canReceive(owner->node, action);
        }
    }

    return shared->copies == nullptr || shared->copies->allows(node, action);
}

void NodePointers3D::see(const RenderWorld3D::View& view) {
    if (hearing && shared->screen) {
        shared->screen->noticeView(view);
    }
}

// A drag goes on from the place where its node stood and the point that the person grabbed.
void NodePointers3D::shiftOrigin(const math::DVec3& offset) {
    shifted += offset;
    for (Contact& contact : contacts) {
        contact.aim.origin = offset.rebase(contact.aim.origin);
        contact.point = offset.rebase(contact.point);
        if (!contact.press) {
            continue;
        }

        Press& press = *contact.press;
        press.aim.origin = offset.rebase(press.aim.origin);
        press.grab = offset.rebase(press.grab);
        if (press.drag) {
            press.drag->origin = offset.rebase(press.drag->origin);
        }
    }

    for (Pinch& fingers : pinches) {
        fingers.middle = offset.rebase(fingers.middle);
    }
}

void NodePointers3D::leave(RenderWorld3D&) noexcept {
    left = true;
}

// A node that its model leaves out lets the pointer through, and one of a behavior graph takes it also while it shows nothing, such as a button of the size of a finger around a small picture, while the copy itself shows.
RenderWorld3D::Part::Cover NodePointers3D::getCover(MeshInstance3D instance, bool pressing) const {
    const std::optional<nodes3d::Node3D> node = hearing ? findNode(instance) : std::nullopt;
    if (!node) {
        return Cover::WhileShown;
    }

    if (!allows(*node, pressing ? ModelNodes3D::Action::Select : ModelNodes3D::Action::Hover)) {
        return Cover::Never;
    }

    const std::optional<BehaviorComponent3D::Owner> owner = shared->behaviors ? BehaviorComponent3D::findOwner(shared->behaviors, *node) : std::nullopt;
    return owner && owner->behavior->node.isWorldVisible() && findTarget(*node) ? Cover::Always : Cover::WhileShown;
}

// Only a node of a behavior graph takes a pointer while it shows nothing.
bool NodePointers3D::coversHidden() const {
    return hearing && shared->behaviors && tree->getComponents().count(*shared->behaviors) > 0;
}

bool NodePointers3D::takesPointers(MeshInstance3D instance) const {
    const std::optional<nodes3d::Node3D> node = hearing ? findNode(instance) : std::nullopt;
    return node && findTarget(*node) != nullptr;
}

bool NodePointers3D::handlePointer(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit) {
    return handle(event, ray, hit);
}

bool NodePointers3D::isUsingPointer(const ui::PointerEvent& event) const {
    return keepsPointer(event);
}

bool NodePointers3D::hasAimTravelled(const Press& press, const math::Ray3D& ray) noexcept {
    const float distance = math::Vec3::distance(press.aim.origin, press.grab);
    return math::Vec3::distance(ray.at(distance), press.aim.at(distance)) >= distance * kAimSlopShare;
}

NodePointers3D::Path NodePointers3D::makePath(const Press& press) {
    const PointerTarget3D& target = *press.target;
    Path path{.constraint = target.drag, .axis = -press.aim.direction};
    if (target.drag != Pointer3D::Drag::View) {
        const math::Vec3 direction = target.direction.getNormalized();
        path.axis = target.space == graphics::Gizmo::Space::Local ? target.node.getWorldRotation().rotate(direction) : direction;
        std::tie(path.first, path.second) = graphics::GizmoDrag::getRingBasis(path.axis);
    }

    return path;
}

std::optional<math::Vec3> NodePointers3D::measure(const Press& press, const math::Ray3D& ray) {
    const Path& path = press.drag->path;
    const float step = press.target->snap;
    if (path.constraint == Pointer3D::Drag::Axis) {
        const std::optional<float> travel = graphics::GizmoDrag::getAxisTravel(press.grab, path.axis, press.aim, ray);
        return travel ? std::optional(path.axis * graphics::GizmoDrag::snap(*travel, step)) : std::nullopt;
    }

    const std::optional<math::Vec3> travel = graphics::GizmoDrag::getPlaneTravel(press.grab, path.axis, press.aim, ray);
    if (!travel || step <= 0.0F) {
        return travel;
    }

    if (path.constraint == Pointer3D::Drag::View) {
        return math::Vec3{graphics::GizmoDrag::snap(travel->x, step), graphics::GizmoDrag::snap(travel->y, step), graphics::GizmoDrag::snap(travel->z, step)};
    }

    const float along = graphics::GizmoDrag::snap(math::Vec3::dot(*travel, path.first), step);
    const float across = graphics::GizmoDrag::snap(math::Vec3::dot(*travel, path.second), step);
    return path.first * along + path.second * across;
}

void NodePointers3D::place(const nodes3d::Node3D& node, math::Vec3 position) {
    nodes3d::NodePlacer3D::placeInWorld(node, position);
}

math::Vec3 NodePointers3D::facePinch(const Press& press, const math::Ray3D& other) noexcept {
    const math::Vec3 facing = -(press.aim.direction + other.direction);
    return facing.getNormalized();
}

std::optional<math::Vec3> NodePointers3D::cast(const math::Ray3D& ray, math::Vec3 normal, math::Vec3 through) noexcept {
    return graphics::GizmoDrag::cast(ray, normal, through);
}

float NodePointers3D::getTurn(math::Vec3 from, math::Vec3 to, math::Vec3 normal) noexcept {
    return std::atan2(math::Vec3::dot(math::Vec3::cross(from, to), normal), math::Vec3::dot(from, to));
}

void NodePointers3D::describeAim(Pointer3D::Event& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit) {
    event.ray = ray;
    if (hit != nullptr) {
        event.hit = *hit;
    }
}

void NodePointers3D::catchUp(Pointer3D::Event& event, const math::DVec3& stood) const noexcept {
    if (shifted == stood) {
        return;
    }

    const math::DVec3 offset = shifted - stood;
    event.ray.origin = offset.rebase(event.ray.origin);
    event.point = offset.rebase(event.point);
    if (event.hit) {
        event.hit->point = offset.rebase(event.hit->point);
    }
}

// A graph hears that the pointer left it only when it heard that it came, so the pointers that the app hands the graphs itself stay.
void NodePointers3D::feedHover(Contact& contact) const {
    const bool feeds = contact.over && contact.over->feedsBehavior;
    if (!shared->behaviors || (!feeds && !contact.fed)) {
        return;
    }

    const std::int32_t controller = getController(contact.event);
    const std::optional<BehaviorComponent3D::Owner> owner = feeds ? BehaviorComponent3D::findOwner(shared->behaviors, contact.node) : std::nullopt;
    shared->behaviors->moveHover(controller, owner ? owner->behavior : nullptr);
    contact.fed = owner.has_value();
    if (owner) {
        static_cast<void>(Behavior3D(owner->behavior->node.findComponent(shared->behaviors)).hover(contact.node, {.controller = controller}));
    }
}

void NodePointers3D::feedClick(const Contact& contact, const Spot& spot, math::Vec3 point) const {
    const std::optional<BehaviorComponent3D::Owner> owner = shared->behaviors && spot.target->feedsBehavior ? BehaviorComponent3D::findOwner(shared->behaviors, spot.node) : std::nullopt;
    if (owner) {
        static_cast<void>(Behavior3D(owner->behavior->node.findComponent(shared->behaviors)).select(spot.node, {.controller = getController(contact.event), .point = point, .origin = contact.aim.origin}));
    }
}

// The mouse is the controller 0 of a graph, and every finger and pen has a number of its own after it.
std::int32_t NodePointers3D::getController(const ui::PointerEvent& event) noexcept {
    return event.device == ui::PointerEvent::Device::Mouse ? static_cast<std::int32_t>(event.id) : static_cast<std::int32_t>(event.id + 1);
}

} // namespace haylen::graphics3d
