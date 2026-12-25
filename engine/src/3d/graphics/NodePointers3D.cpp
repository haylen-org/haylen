#include "3d/graphics/NodePointers3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <tuple>

#include "3d/graphics/PointerComponent3D.hpp"
#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/nodes/NodePlacer3D.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/graphics/GizmoDrag.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/ui/input/GestureArena.hpp"

namespace haylen::graphics3d {

void NodePointers3D::detach() noexcept {
    contacts.clear();
    pinches.clear();
    tree = nullptr;
    hearing = false;
}

NodePointers3D::Contact* NodePointers3D::find(const ui::PointerEvent& event) noexcept {
    const auto found = std::ranges::find_if(contacts, [&event](const Contact& contact) { return contact.event.device == event.device && contact.event.id == event.id; });
    return found != contacts.end() ? &*found : nullptr;
}

const NodePointers3D::Contact* NodePointers3D::find(const ui::PointerEvent& event) const noexcept {
    const auto found = std::ranges::find_if(contacts, [&event](const Contact& contact) { return contact.event.device == event.device && contact.event.id == event.id; });
    return found != contacts.end() ? &*found : nullptr;
}

NodePointers3D::Contact* NodePointers3D::findFinger(std::uint64_t id) noexcept {
    return find(ui::PointerEvent{.id = id, .device = ui::PointerEvent::Device::Touch});
}

void NodePointers3D::drop(const Contact& contact) noexcept {
    contacts.erase(contacts.begin() + (&contact - contacts.data()));
}

// A component that the tree did not run in the last frame, such as one of a scene that another one covers, hears nothing.
bool NodePointers3D::hears(const PointerTarget3D& target) const {
    return target.alive && target.active && target.interactive && target.frame + 1 >= shared->frame && target.node.isValid();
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

NodePointers3D::Spot NodePointers3D::findSpot(const RenderWorld3D::Hit& hit, ModelNodes3D::Action action) const {
    const std::optional<nodes3d::Node3D> node = findNode(hit.instance);
    Target target = node ? findTarget(*node) : nullptr;
    return target && allows(*node, action) ? Spot{.target = std::move(target), .node = *node} : Spot{};
}

bool NodePointers3D::allows(const nodes3d::Node3D& node, ModelNodes3D::Action action) const {
    if (shared->behaviors) {
        if (const std::optional<BehaviorComponent3D::Owner> owner = BehaviorComponent3D::findOwner(shared->behaviors, node)) {
            return owner->behavior->target->getNodes().canReceive(owner->node, action);
        }
    }

    return shared->copies == nullptr || shared->copies->allows(node, action);
}

bool NodePointers3D::isDraggedBy(const PointerTarget3D& target, const ui::PointerEvent& event) noexcept {
    return target.drag != Pointer3D::Drag::None && (event.device != ui::PointerEvent::Device::Mouse || event.button == input::MouseButton::Left);
}

bool NodePointers3D::isHovered(const PointerTarget3D& target) const noexcept {
    return std::ranges::any_of(contacts, [&target](const Contact& contact) { return contact.over.get() == &target; });
}

bool NodePointers3D::isPressed(const PointerTarget3D& target) const noexcept {
    return std::ranges::any_of(contacts, [&target](const Contact& contact) { return contact.press && !contact.press->ended && contact.press->target.get() == &target; });
}

bool NodePointers3D::isDragging(const PointerTarget3D& target) const noexcept {
    return std::ranges::any_of(contacts, [&target](const Contact& contact) { return contact.press && contact.press->drag && contact.press->target.get() == &target; });
}

bool NodePointers3D::isWaiting() const noexcept {
    // clang-format off
    return std::ranges::any_of(contacts, [](const Contact& contact) {
        const std::optional<Press>& press = contact.press;
        return press && !press->ended && !press->held && !press->travelled && !press->pinched && !press->target->getSignal(Kind::LongPress).empty();
    });
    // clang-format on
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
        contact.ray.origin = offset.rebase(contact.ray.origin);
        contact.point = offset.rebase(contact.point);
        if (!contact.press) {
            continue;
        }

        Press& press = *contact.press;
        press.ray.origin = offset.rebase(press.ray.origin);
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

// A component that drags or captures keeps the pointer that hovers too, so a camera that turns by the same button never starts to.
bool NodePointers3D::isUsingPointer(const ui::PointerEvent& event) const {
    const Contact* contact = find(event);
    if (event.kind == ui::PointerEvent::Kind::Wheel || contact == nullptr) {
        return false;
    }

    if (contact->press) {
        return contact->press->used;
    }

    return contact->over && (contact->over->capture || contact->over->drag != Pointer3D::Drag::None);
}

bool NodePointers3D::handlePointer(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit) {
    Events events = std::exchange(storage, {});
    bool taken = false;
    switch (event.kind) {
    case ui::PointerEvent::Kind::Down:
        taken = hit != nullptr && press(event, ray, *hit, events);
        break;
    case ui::PointerEvent::Kind::Up:
    case ui::PointerEvent::Kind::Cancel:
        release(event, ray, hit, events);
        taken = true;
        break;
    case ui::PointerEvent::Kind::Enter:
    case ui::PointerEvent::Kind::Move:
        taken = move(event, ray, hit, events);
        break;
    case ui::PointerEvent::Kind::Leave:
        if (Contact* contact = find(event)) {
            hover(*contact, {}, nullptr, events);
            drop(*contact);
        }
        break;
    case ui::PointerEvent::Kind::Wheel:
        break;
    }

    emit(events);
    return taken;
}

bool NodePointers3D::press(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit& hit, Events& events) {
    Contact* contact = find(event);
    if (contact != nullptr && contact->press) {
        return true;
    }

    const Spot spot = findSpot(hit, ModelNodes3D::Action::Select);
    if (!spot.target) {
        return false;
    }

    if (contact == nullptr) {
        contact = &contacts.emplace_back();
    }

    contact->event = event;
    contact->ray = ray;
    contact->point = hit.point;
    const PointerTarget3D& target = *spot.target;
    const bool touch = event.device == ui::PointerEvent::Device::Touch;
    contact->press = Press{.target = spot.target, .node = spot.node, .start = event, .ray = ray, .grab = hit.point, .seconds = shared->seconds, .used = target.capture || isDraggedBy(target, event) || (target.pinch && touch)};
    events.push_back({.target = spot.target, .event = describe(*contact, Kind::Press, spot.node, &hit)});
    if (target.pinch && touch) {
        startPinch(*contact, events);
    }

    return true;
}

// Another button of the pointer that goes up changes nothing, so a press lasts until its own button does.
void NodePointers3D::release(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit, Events& events) {
    Contact* contact = find(event);
    if (contact == nullptr || (contact->press && !event.endsPress(contact->press->start.button))) {
        return;
    }

    if (contact->press) {
        const Press& press = *contact->press;
        const bool cancelled = event.kind == ui::PointerEvent::Kind::Cancel;
        const Spot spot = hit != nullptr ? findSpot(*hit, ModelNodes3D::Action::Select) : Spot{};
        const RenderWorld3D::Hit* own = spot.target == press.target ? hit : nullptr;
        contact->event = event;
        if (!cancelled) {
            contact->ray = ray;
            contact->point = own != nullptr ? own->point : contact->point;
            follow(*contact, own, events);
        }

        const bool clicked = !cancelled && own != nullptr && !press.ended && !press.travelled && !press.held && !press.pinched;
        end(*contact, cancelled, own, events);
        if (clicked) {
            click(*contact, spot, *own, events);
        }

        contact->press.reset();
    }

    if (hit == nullptr || event.device == ui::PointerEvent::Device::Touch) {
        hover(*contact, {}, nullptr, events);
        drop(*contact);
        return;
    }

    hover(*contact, findSpot(*hit, ModelNodes3D::Action::Hover), hit, events);
}

bool NodePointers3D::move(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit, Events& events) {
    Contact* contact = find(event);
    if (contact != nullptr && contact->press) {
        const RenderWorld3D::Hit* own = hit != nullptr && findSpot(*hit, ModelNodes3D::Action::Select).target == contact->press->target ? hit : nullptr;
        contact->event = event;
        contact->ray = ray;
        contact->point = own != nullptr ? own->point : contact->point;
        follow(*contact, own, events);
        return true;
    }

    const Spot spot = hit != nullptr ? findSpot(*hit, ModelNodes3D::Action::Hover) : Spot{};
    if (contact == nullptr) {
        if (!spot.target) {
            return false;
        }

        contact = &contacts.emplace_back();
    }

    contact->event = event;
    contact->ray = ray;
    hover(*contact, spot, hit, events);
    if (!spot.target) {
        drop(*contact);
        return false;
    }

    return true;
}

// The component hears a move only when the pointer met another point or node, since the pointer that rests is cast again whenever something moves under it.
void NodePointers3D::hover(Contact& contact, const Spot& spot, const RenderWorld3D::Hit* hit, Events& events) {
    const bool changed = contact.over != spot.target;
    if (changed && contact.over) {
        events.push_back({.target = contact.over, .event = describe(contact, Kind::Leave, contact.node, nullptr)});
    }

    const bool moved = contact.node != spot.node || (hit != nullptr && contact.point != hit->point);
    const bool entered = contact.node != spot.node;
    contact.over = spot.target;
    contact.node = spot.node;
    contact.point = hit != nullptr ? hit->point : contact.point;
    if (contact.over && (changed || moved)) {
        events.push_back({.target = contact.over, .event = describe(contact, changed ? Kind::Enter : Kind::Move, contact.node, hit)});
    }

    if (entered) {
        feedHover(contact);
    }
}

void NodePointers3D::follow(Contact& contact, const RenderWorld3D::Hit* hit, Events& events) {
    if (!keepPress(contact, events)) {
        return;
    }

    Press& press = *contact.press;
    if (Pinch* fingers = findPinch(contact)) {
        pinch(*fingers, contact, events);
        return;
    }

    if (press.pinched) {
        return;
    }

    press.travelled = press.travelled || hasTravelled(contact);
    if (!press.travelled) {
        return;
    }

    if (!press.drag) {
        startDrag(contact, events);
    }

    if (press.drag) {
        drag(contact, hit, events);
    }
}

bool NodePointers3D::hasTravelled(const Contact& contact) const noexcept {
    const Press& press = *contact.press;
    const math::Vec2 from = press.start.framebufferPosition;
    const math::Vec2 to = contact.event.framebufferPosition;
    if (from != math::Vec2{} || to != math::Vec2{}) {
        const float points = contact.event.device == ui::PointerEvent::Device::Mouse ? kMouseSlopPoints : ui::GestureArena::kSlopPoints;
        return (to - from).getLength() >= points * shared->pixelsPerPoint;
    }

    const float distance = math::Vec3::distance(press.ray.origin, press.grab);
    return math::Vec3::distance(contact.ray.at(distance), press.ray.at(distance)) >= distance * kAimSlopShare;
}

void NodePointers3D::startDrag(Contact& contact, Events& events) const {
    Press& press = *contact.press;
    const PointerTarget3D& target = *press.target;
    if (!isDraggedBy(target, press.start) || isDragging(target)) {
        return;
    }

    Drag drag{.constraint = target.drag, .axis = -press.ray.direction, .origin = target.node.getWorldPosition()};
    if (target.drag != Pointer3D::Drag::View) {
        const math::Vec3 direction = target.direction.getNormalized();
        drag.axis = target.space == graphics::Gizmo::Space::Local ? target.node.getWorldRotation().rotate(direction) : direction;
        std::tie(drag.first, drag.second) = graphics::GizmoDrag::getRingBasis(drag.axis);
    }

    press.drag = drag;
    events.push_back({.target = press.target, .event = describe(contact, Kind::DragStart, press.node, nullptr)});
}

std::optional<math::Vec3> NodePointers3D::measure(const Contact& contact, const Drag& drag) {
    const Press& press = *contact.press;
    const float step = press.target->snap;
    if (drag.constraint == Pointer3D::Drag::Axis) {
        const std::optional<float> travel = graphics::GizmoDrag::getAxisTravel(press.grab, drag.axis, press.ray, contact.ray);
        return travel ? std::optional(drag.axis * graphics::GizmoDrag::snap(*travel, step)) : std::nullopt;
    }

    const std::optional<math::Vec3> travel = graphics::GizmoDrag::getPlaneTravel(press.grab, drag.axis, press.ray, contact.ray);
    if (!travel || step <= 0.0F) {
        return travel;
    }

    if (drag.constraint == Pointer3D::Drag::View) {
        return math::Vec3{graphics::GizmoDrag::snap(travel->x, step), graphics::GizmoDrag::snap(travel->y, step), graphics::GizmoDrag::snap(travel->z, step)};
    }

    const float along = graphics::GizmoDrag::snap(math::Vec3::dot(*travel, drag.first), step);
    const float across = graphics::GizmoDrag::snap(math::Vec3::dot(*travel, drag.second), step);
    return drag.first * along + drag.second * across;
}

void NodePointers3D::drag(Contact& contact, const RenderWorld3D::Hit* hit, Events& events) const {
    Press& press = *contact.press;
    Drag& drag = *press.drag;
    const std::optional<math::Vec3> travel = measure(contact, drag);
    if (!travel || *travel == drag.travel) {
        return;
    }

    const math::Vec3 delta = *travel - drag.travel;
    drag.travel = *travel;
    if (press.target->moves) {
        nodes3d::NodePlacer3D::placeInWorld(press.target->node, drag.origin + drag.travel);
    }

    Pointer3D::Event event = describe(contact, Kind::Drag, press.node, hit);
    event.delta = delta;
    events.push_back({.target = press.target, .event = std::move(event)});
}

// A drag that the person did not let go of never happened, so its node goes back where it stood.
void NodePointers3D::endDrag(Contact& contact, bool cancelled, Events& events) {
    Press& press = *contact.press;
    if (!press.drag) {
        return;
    }

    Pointer3D::Event event = describe(contact, Kind::DragEnd, press.node, nullptr);
    event.cancelled = cancelled;
    events.push_back({.target = press.target, .event = std::move(event)});
    if (cancelled && press.target->moves && press.target->node.isValid()) {
        nodes3d::NodePlacer3D::placeInWorld(press.target->node, press.drag->origin);
    }

    press.drag.reset();
}

void NodePointers3D::end(Contact& contact, bool cancelled, const RenderWorld3D::Hit* hit, Events& events) {
    Press& press = *contact.press;
    if (press.ended) {
        return;
    }

    endPinch(contact, cancelled, events);
    endDrag(contact, cancelled, events);
    press.ended = true;
    Pointer3D::Event event = describe(contact, Kind::Release, press.node, hit);
    event.cancelled = cancelled;
    events.push_back({.target = press.target, .event = std::move(event)});
}

bool NodePointers3D::keepPress(Contact& contact, Events& events) {
    const Press& press = *contact.press;
    if (press.ended) {
        return false;
    }

    if (!left && hears(*press.target)) {
        return true;
    }

    end(contact, true, nullptr, events);
    return false;
}

void NodePointers3D::click(const Contact& contact, const Spot& spot, const RenderWorld3D::Hit& hit, Events& events) {
    const input::MouseButton button = contact.press->start.button;
    const bool follows = lastClick.target.lock() == spot.target && lastClick.button == button && shared->seconds - lastClick.seconds <= shared->pressSeries.get(contact.event.isFingerLike()).interval;
    lastClick = {.target = spot.target, .button = button, .seconds = shared->seconds, .count = follows ? lastClick.count + 1 : 1};
    Pointer3D::Event event = describe(contact, Kind::Click, spot.node, &hit);
    event.clicks = lastClick.count;
    events.push_back({.target = spot.target, .event = std::move(event)});
    feedClick(contact, spot, hit.point);
}

NodePointers3D::Pinch* NodePointers3D::findPinch(const Contact& contact) noexcept {
    if (contact.event.device != ui::PointerEvent::Device::Touch) {
        return nullptr;
    }

    const auto found = std::ranges::find_if(pinches, [&contact](const Pinch& entry) { return entry.first == contact.event.id || entry.second == contact.event.id; });
    return found != pinches.end() ? &*found : nullptr;
}

// The second finger on a component pinches it with the first one, whose drag ends where it is.
void NodePointers3D::startPinch(Contact& contact, Events& events) {
    Press& press = *contact.press;
    // clang-format off
    const auto other = std::ranges::find_if(contacts, [&contact](const Contact& entry) {
        const bool finger = &entry != &contact && entry.event.device == ui::PointerEvent::Device::Touch;
        return finger && entry.press && !entry.press->ended && !entry.press->pinched && entry.press->target == contact.press->target;
    });
    // clang-format on
    if (other == contacts.end()) {
        return;
    }

    const math::Vec3 facing = -(press.ray.direction + other->ray.direction);
    const math::Vec3 normal = facing.getNormalized();
    const std::optional<math::Vec3> from = graphics::GizmoDrag::cast(other->ray, normal, press.grab);
    if (!from || *from == press.grab) {
        return;
    }

    endDrag(*other, false, events);
    other->press->pinched = true;
    press.pinched = true;
    pinches.push_back({.first = other->event.id, .second = contact.event.id, .target = press.target, .middle = (*from + press.grab) * 0.5F, .normal = normal, .span = press.grab - *from});
    events.push_back({.target = press.target, .event = describe(contact, pinches.back(), Kind::PinchStart)});
}

void NodePointers3D::pinch(Pinch& fingers, Contact& contact, Events& events) {
    const Contact* first = findFinger(fingers.first);
    const Contact* second = findFinger(fingers.second);
    const std::optional<math::Vec3> from = first != nullptr ? graphics::GizmoDrag::cast(first->ray, fingers.normal, fingers.middle) : std::nullopt;
    const std::optional<math::Vec3> to = second != nullptr ? graphics::GizmoDrag::cast(second->ray, fingers.normal, fingers.middle) : std::nullopt;
    if (!from || !to) {
        return;
    }

    const math::Vec3 span = *to - *from;
    const math::Vec3 travel = (*from + *to) * 0.5F - fingers.middle;
    const float scale = span.getLength() / fingers.span.getLength();
    if (scale >= kLeastSpan) {
        const float turn = std::atan2(math::Vec3::dot(math::Vec3::cross(fingers.span, span), fingers.normal), math::Vec3::dot(fingers.span, span));
        fingers.turn += math::Math::wrapAngle(turn - fingers.turn);
        fingers.scale = scale;
    }

    fingers.delta = travel - fingers.travel;
    fingers.travel = travel;
    events.push_back({.target = fingers.target, .event = describe(contact, fingers, Kind::Pinch)});
}

void NodePointers3D::endPinch(const Contact& contact, bool cancelled, Events& events) {
    Pinch* fingers = findPinch(contact);
    if (fingers == nullptr) {
        return;
    }

    fingers->delta = {};
    Pointer3D::Event event = describe(contact, *fingers, Kind::PinchEnd);
    event.cancelled = cancelled;
    events.push_back({.target = fingers->target, .event = std::move(event)});
    pinches.erase(pinches.begin() + (fingers - pinches.data()));
}

Pointer3D::Event NodePointers3D::describe(const Contact& contact, Kind kind, const nodes3d::Node3D& node, const RenderWorld3D::Hit* hit) {
    Pointer3D::Event event{.kind = kind, .device = contact.event.device, .id = contact.event.id, .button = contact.event.button, .modifiers = contact.event.modifiers, .ray = contact.ray, .node = node, .point = contact.point};
    if (hit != nullptr) {
        event.hit = *hit;
    }

    if (contact.press && contact.press->drag) {
        event.travel = contact.press->drag->travel;
        event.point = contact.press->grab + event.travel;
    }

    return event;
}

Pointer3D::Event NodePointers3D::describe(const Contact& contact, const Pinch& fingers, Kind kind) {
    Pointer3D::Event event = describe(contact, kind, contact.press->node, nullptr);
    event.point = fingers.middle + fingers.travel;
    event.travel = fingers.travel;
    event.delta = fingers.delta;
    event.scale = fingers.scale;
    event.turn = fingers.turn;
    return event;
}

void NodePointers3D::update() {
    Events events = std::exchange(storage, {});
    for (std::size_t index = 0; index < contacts.size();) {
        Contact& contact = contacts[index];
        if (contact.press) {
            keepPress(contact, events);
        }

        if (contact.over && (left || !hears(*contact.over))) {
            hover(contact, {}, nullptr, events);
        }

        if (std::optional<Press>& press = contact.press; press && !press->ended && !press->held && !press->travelled && !press->pinched) {
            const bool waited = shared->seconds - press->seconds >= shared->longPressDuration;
            if (waited && !press->target->getSignal(Kind::LongPress).empty()) {
                press->held = true;
                events.push_back({.target = press->target, .event = describe(contact, Kind::LongPress, press->node, nullptr)});
            }
        }

        if (left || (!contact.press && !contact.over)) {
            drop(contact);
        } else {
            ++index;
        }
    }

    left = false;
    emit(events);
}

void NodePointers3D::cancel(const PointerTarget3D& target) {
    Events events = std::exchange(storage, {});
    for (Contact& contact : contacts) {
        if (contact.press && contact.press->target.get() == &target) {
            end(contact, true, nullptr, events);
        }
    }

    emit(events);
}

void NodePointers3D::rebase(Pointer3D::Event& event, const math::DVec3& offset) noexcept {
    event.ray.origin = offset.rebase(event.ray.origin);
    event.point = offset.rebase(event.point);
    if (event.hit) {
        event.hit->point = offset.rebase(event.hit->point);
    }
}

void NodePointers3D::emit(Events& events) {
    core::FailureList failures;
    const math::DVec3 stood = shifted;
    for (Pending& pending : events) {
        if (!pending.target->alive) {
            continue;
        }

        if (shifted != stood) {
            rebase(pending.event, shifted - stood);
        }

        try {
            pending.target->getSignal(pending.event.kind).emitToAll(pending.event);
        } catch (const std::exception&) {
            failures.add(std::current_exception());
        }
    }

    events.clear();
    storage = std::move(events);
    failures.raise();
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
        static_cast<void>(Behavior3D(owner->behavior->node.findComponent(shared->behaviors)).select(spot.node, {.controller = getController(contact.event), .point = point, .origin = contact.ray.origin}));
    }
}

// The mouse is the controller 0 of a graph, and every finger and pen has a number of its own after it.
std::int32_t NodePointers3D::getController(const ui::PointerEvent& event) noexcept {
    return event.device == ui::PointerEvent::Device::Mouse ? static_cast<std::int32_t>(event.id) : static_cast<std::int32_t>(event.id + 1);
}

} // namespace haylen::graphics3d
