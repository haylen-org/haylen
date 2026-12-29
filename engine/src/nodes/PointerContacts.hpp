#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/core/FailureList.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/PointerKind.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "nodes/PointerClock.hpp"

namespace haylen::nodes {

// The pointers over the nodes of a tree with `pointer2d` or `pointer3d` components, with the presses, clicks, drags and pinches that both dimensions share. It turns the pointers that reach the tree into the events of the component nearest above the node that each one meets. An event reaches the listeners once the state of every pointer is up to date, so a listener may remove the node, cancel the pointer or cast another one. The space of a dimension names its `Node`, its `Point`, the `Aim` of a pointer in its world, the `Hit` where an aim meets the tree, the `Path` of a drag and the `Plane` of a pinch, the `Target` with the values and the listeners of a component and the `Event` that they hear. The class that derives from this one finds the component of a hit and measures how far an aim takes a drag or a pinch.
template <typename Derived, typename Space> class PointerContacts : public PointerClock::Follower {
  public:
    using Kind = PointerKind;
    using Node = typename Space::Node;
    using Point = typename Space::Point;
    using Aim = typename Space::Aim;
    using Hit = typename Space::Hit;
    using Path = typename Space::Path;
    using Plane = typename Space::Plane;
    using Event = typename Space::Event;
    using Values = typename Space::Target;
    using Target = std::shared_ptr<Values>;

    [[nodiscard]] bool isHovered(const Values& target) const noexcept {
        return std::ranges::any_of(contacts, [&target](const Contact& contact) { return contact.over.get() == &target; });
    }
    [[nodiscard]] bool isPressed(const Values& target) const noexcept {
        return std::ranges::any_of(contacts, [&target](const Contact& contact) { return contact.press && !contact.press->ended && contact.press->target.get() == &target; });
    }
    [[nodiscard]] bool isDragging(const Values& target) const noexcept {
        return std::ranges::any_of(contacts, [&target](const Contact& contact) { return contact.press && contact.press->drag && contact.press->target.get() == &target; });
    }

    // Whether a press waits for its long press, which only the time brings.
    [[nodiscard]] bool isWaiting() const noexcept {
        // clang-format off
        return std::ranges::any_of(contacts, [](const Contact& contact) {
            return contact.press && contact.press->isResting() && !contact.press->target->getSignal(Kind::LongPress).empty();
        });
        // clang-format on
    }

    // Tells the long presses of the frame and ends the pointers of the components that went off.
    void update() override {
        Events events = std::exchange(storage, {});
        for (std::size_t index = 0; index < contacts.size();) {
            Contact& contact = contacts[index];
            if (contact.press) {
                keepPress(contact, events);
            }

            if (contact.over && (left || !hears(*contact.over))) {
                hover(contact, {}, nullptr, events);
            }

            if (std::optional<Press>& press = contact.press; press && press->isResting()) {
                const bool waited = clock->getSeconds() - press->seconds >= clock->getLongPressDuration();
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

    // Ends the presses on a component as cancelled.
    void cancel(const Values& target) {
        Events events = std::exchange(storage, {});
        for (Contact& contact : contacts) {
            if (contact.press && contact.press->target.get() == &target) {
                end(contact, true, nullptr, events);
            }
        }

        emit(events);
    }

  protected:
    // How far the mouse moves in points of the screen before a press drags instead of clicking, which a hand holds stiller than a finger.
    static constexpr float kMouseSlopPoints = 4.0F;

    // The least share of the span that a pinch started with that its fingers scale and turn by. Closer ones, such as those that meet in one point, have no span to scale by and no direction to turn from.
    static constexpr float kLeastSpan = 0.02F;

    // The component that hears a pointer and the node of its subtree that the pointer met.
    struct Spot {
        Target target{};
        Node node{};
    };

    // A drag: the path that it follows, where the node stood, and how far it went.
    struct Drag {
        Path path{};
        Point origin{};
        Point travel{};
    };

    // A press: what it pressed, where and when it started, whether the cameras and the gameplay leave it alone, whether it travelled past the slop, brought its long press, took part in a pinch, after which it drags nothing, and ended before the person let go.
    struct Press {
        Target target{};
        Node node{};
        ui::PointerEvent start{};
        Aim aim{};
        Point grab{};
        double seconds = 0.0;
        bool used = false;
        bool travelled = false;
        bool held = false;
        bool pinched = false;
        bool ended = false;
        std::optional<Drag> drag{};

        // Whether the pointer still lies where it went down, so the press may end as a click or a long press.
        [[nodiscard]] bool isResting() const noexcept {
            return !ended && !held && !travelled && !pinched;
        }
    };

    // A pointer by its last event: the component and the node that it hovers over, the last point that it met and its press.
    struct Contact {
        ui::PointerEvent event{};
        Aim aim{};
        Target over{};
        Node node{};
        Point point{};
        std::optional<Press> press{};
        // Whether something besides the listeners knows that the pointer hovers here, such as the behavior graph of a model.
        bool fed = false;
    };

    // Two fingers on one component by the ids of their pointers.
    struct Pinch {
        std::uint64_t first = 0;
        std::uint64_t second = 0;
        Target target{};
        Point middle{};
        Plane plane{};
        Point span{};
        Point travel{};
        Point delta{};
        float scale = 1.0F;
        float rotation = 0.0F;
    };

    // The last click, which the next one follows within the interval on the same component to count on.
    struct Click {
        std::weak_ptr<Values> target{};
        input::MouseButton button = input::MouseButton::Left;
        double seconds = 0.0;
        int count = 0;
    };

    // An event that waits until the state of every pointer is up to date.
    struct Pending {
        Target target{};
        Event event{};
    };
    using Events = std::vector<Pending>;

    explicit PointerContacts(std::shared_ptr<const PointerClock> time) noexcept : clock(std::move(time)) {}

    [[nodiscard]] Contact* find(const ui::PointerEvent& event) noexcept {
        return const_cast<Contact*>(std::as_const(*this).find(event));
    }
    [[nodiscard]] const Contact* find(const ui::PointerEvent& event) const noexcept {
        const auto found = std::ranges::find_if(contacts, [&event](const Contact& contact) { return contact.event.device == event.device && contact.event.id == event.id; });
        return found != contacts.end() ? &*found : nullptr;
    }

    // A component that the tree did not run in the last frame, such as one of a scene that another one covers, hears nothing.
    [[nodiscard]] bool hears(const Values& target) const {
        return target.alive && target.active && target.interactive && target.frame + 1 >= clock->getFrame() && target.node.isValid();
    }

    // Hands the pointer to the component of the hit, which is null where the pointer meets nothing of the tree, and returns whether it took the pointer.
    bool handle(const ui::PointerEvent& event, const Aim& aim, const Hit* hit) {
        Events events = std::exchange(storage, {});
        bool taken = false;
        switch (event.kind) {
        case ui::PointerEvent::Kind::Down:
            taken = hit != nullptr && press(event, aim, *hit, events);
            break;
        case ui::PointerEvent::Kind::Up:
        case ui::PointerEvent::Kind::Cancel:
            release(event, aim, hit, events);
            taken = true;
            break;
        case ui::PointerEvent::Kind::Enter:
        case ui::PointerEvent::Kind::Move:
            taken = move(event, aim, hit, events);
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

    // A component that drags or captures keeps the pointer that hovers too, so a camera that turns by the same button never starts to.
    [[nodiscard]] bool keepsPointer(const ui::PointerEvent& event) const {
        const Contact* contact = find(event);
        if (event.kind == ui::PointerEvent::Kind::Wheel || contact == nullptr) {
            return false;
        }

        if (contact->press) {
            return contact->press->used;
        }

        return contact->over && (contact->over->capture || contact->over->drag != DragMode::None);
    }

    std::shared_ptr<const PointerClock> clock;
    std::vector<Contact> contacts;
    std::vector<Pinch> pinches;

    // Whether the world of the tree let go of its pointers, which the next frame then ends.
    bool left = false;

  private:
    using DragMode = decltype(Values::drag);

    [[nodiscard]] Derived& self() noexcept {
        return static_cast<Derived&>(*this);
    }
    [[nodiscard]] const Derived& self() const noexcept {
        return static_cast<const Derived&>(*this);
    }

    void drop(const Contact& contact) noexcept {
        contacts.erase(contacts.begin() + (&contact - contacts.data()));
    }

    [[nodiscard]] static bool isDraggedBy(const Values& target, const ui::PointerEvent& event) noexcept {
        return target.drag != DragMode::None && (event.device != ui::PointerEvent::Device::Mouse || event.button == input::MouseButton::Left);
    }

    // Each one brings the state of a pointer up to date and adds what the listeners hear of it. The hit is on the component that the pointer hovers over or presses, or null elsewhere.
    [[nodiscard]] bool press(const ui::PointerEvent& event, const Aim& aim, const Hit& hit, Events& events) {
        Contact* contact = find(event);
        if (contact != nullptr && contact->press) {
            return true;
        }

        const Spot spot = self().findSpot(hit, true);
        if (!spot.target) {
            return false;
        }

        if (contact == nullptr) {
            contact = &contacts.emplace_back();
        }

        contact->event = event;
        contact->aim = aim;
        contact->point = hit.point;
        const Values& target = *spot.target;
        const bool touch = event.device == ui::PointerEvent::Device::Touch;
        contact->press = Press{.target = spot.target, .node = spot.node, .start = event, .aim = aim, .grab = hit.point, .seconds = clock->getSeconds(), .used = target.capture || isDraggedBy(target, event) || (target.pinch && touch)};
        events.push_back({.target = spot.target, .event = describe(*contact, Kind::Press, spot.node, &hit)});
        if (target.pinch && touch) {
            startPinch(*contact, events);
        }

        return true;
    }

    // Another button of the pointer that goes up changes nothing, so a press lasts until its own button does.
    void release(const ui::PointerEvent& event, const Aim& aim, const Hit* hit, Events& events) {
        Contact* contact = find(event);
        if (contact == nullptr || (contact->press && !event.endsPress(contact->press->start.button))) {
            return;
        }

        if (contact->press) {
            const Press& press = *contact->press;
            const bool cancelled = event.kind == ui::PointerEvent::Kind::Cancel;
            const Spot spot = hit != nullptr ? self().findSpot(*hit, true) : Spot{};
            const Hit* own = spot.target == press.target ? hit : nullptr;
            contact->event = event;
            if (!cancelled) {
                contact->aim = aim;
                contact->point = own != nullptr ? own->point : contact->point;
                follow(*contact, own, events);
            }

            const bool clicked = !cancelled && own != nullptr && press.isResting();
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

        hover(*contact, self().findSpot(*hit, false), hit, events);
    }

    [[nodiscard]] bool move(const ui::PointerEvent& event, const Aim& aim, const Hit* hit, Events& events) {
        Contact* contact = find(event);
        if (contact != nullptr && contact->press) {
            const Hit* own = hit != nullptr && self().findSpot(*hit, true).target == contact->press->target ? hit : nullptr;
            contact->event = event;
            contact->aim = aim;
            contact->point = own != nullptr ? own->point : contact->point;
            follow(*contact, own, events);
            return true;
        }

        const Spot spot = hit != nullptr ? self().findSpot(*hit, false) : Spot{};
        if (contact == nullptr) {
            if (!spot.target) {
                return false;
            }

            contact = &contacts.emplace_back();
        }

        contact->event = event;
        contact->aim = aim;
        hover(*contact, spot, hit, events);
        if (!spot.target) {
            drop(*contact);
            return false;
        }

        return true;
    }

    // The component hears a move only when the pointer met another point or node, since the pointer that rests is cast again whenever something moves under it.
    void hover(Contact& contact, const Spot& spot, const Hit* hit, Events& events) {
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
            self().feedHover(contact);
        }
    }

    void follow(Contact& contact, const Hit* hit, Events& events) {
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

    // An aim without a place on the screen travels by how far it moved in the world.
    [[nodiscard]] bool hasTravelled(const Contact& contact) const noexcept {
        const Press& press = *contact.press;
        const math::Vec2 from = press.start.framebufferPosition;
        const math::Vec2 to = contact.event.framebufferPosition;
        if (from != math::Vec2{} || to != math::Vec2{}) {
            const float points = contact.event.device == ui::PointerEvent::Device::Mouse ? kMouseSlopPoints : ui::GestureArena::kSlopPoints;
            return (to - from).getLength() >= points * clock->getPixelsPerPoint();
        }

        return self().hasAimTravelled(press, contact.aim);
    }

    // Ends a press as cancelled whose component hears no more, such as one of a node that is gone, and returns whether the press goes on.
    bool keepPress(Contact& contact, Events& events) {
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

    void startDrag(Contact& contact, Events& events) const {
        Press& press = *contact.press;
        const Values& target = *press.target;
        if (!isDraggedBy(target, press.start) || isDragging(target)) {
            return;
        }

        press.drag = Drag{.path = Derived::makePath(press), .origin = target.node.getWorldPosition()};
        events.push_back({.target = press.target, .event = describe(contact, Kind::DragStart, press.node, nullptr)});
    }

    void drag(Contact& contact, const Hit* hit, Events& events) const {
        Press& press = *contact.press;
        Drag& drag = *press.drag;
        const std::optional<Point> travel = Derived::measure(press, contact.aim);
        if (!travel || *travel == drag.travel) {
            return;
        }

        const Point delta = *travel - drag.travel;
        drag.travel = *travel;
        if (press.target->moves) {
            Derived::place(press.target->node, drag.origin + drag.travel);
        }

        Event event = describe(contact, Kind::Drag, press.node, hit);
        event.delta = delta;
        events.push_back({.target = press.target, .event = std::move(event)});
    }

    // A drag that the person did not let go of never happened, so its node goes back where it stood.
    void endDrag(Contact& contact, bool cancelled, Events& events) const {
        Press& press = *contact.press;
        if (!press.drag) {
            return;
        }

        Event event = describe(contact, Kind::DragEnd, press.node, nullptr);
        event.cancelled = cancelled;
        events.push_back({.target = press.target, .event = std::move(event)});
        if (cancelled && press.target->moves && press.target->node.isValid()) {
            Derived::place(press.target->node, press.drag->origin);
        }

        press.drag.reset();
    }

    void end(Contact& contact, bool cancelled, const Hit* hit, Events& events) {
        Press& press = *contact.press;
        if (press.ended) {
            return;
        }

        endPinch(contact, cancelled, events);
        endDrag(contact, cancelled, events);
        press.ended = true;
        Event event = describe(contact, Kind::Release, press.node, hit);
        event.cancelled = cancelled;
        events.push_back({.target = press.target, .event = std::move(event)});
    }

    void click(const Contact& contact, const Spot& spot, const Hit& hit, Events& events) {
        const input::MouseButton button = contact.press->start.button;
        const bool follows = lastClick.target.lock() == spot.target && lastClick.button == button && clock->getSeconds() - lastClick.seconds <= clock->getPressSeries().get(contact.event.isFingerLike()).interval;
        lastClick = {.target = spot.target, .button = button, .seconds = clock->getSeconds(), .count = follows ? lastClick.count + 1 : 1};
        Event event = describe(contact, Kind::Click, spot.node, &hit);
        event.clicks = lastClick.count;
        events.push_back({.target = spot.target, .event = std::move(event)});
        self().feedClick(contact, spot, hit.point);
    }

    [[nodiscard]] Pinch* findPinch(const Contact& contact) noexcept {
        if (contact.event.device != ui::PointerEvent::Device::Touch) {
            return nullptr;
        }

        const auto found = std::ranges::find_if(pinches, [&contact](const Pinch& entry) { return entry.first == contact.event.id || entry.second == contact.event.id; });
        return found != pinches.end() ? &*found : nullptr;
    }

    // The second finger on a component pinches it with the first one, whose drag ends where it is.
    void startPinch(Contact& contact, Events& events) {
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

        const Plane plane = Derived::facePinch(press, other->aim);
        const std::optional<Point> from = Derived::cast(other->aim, plane, press.grab);
        if (!from || *from == press.grab) {
            return;
        }

        endDrag(*other, false, events);
        other->press->pinched = true;
        press.pinched = true;
        pinches.push_back({.first = other->event.id, .second = contact.event.id, .target = press.target, .middle = (*from + press.grab) * 0.5F, .plane = plane, .span = press.grab - *from});
        events.push_back({.target = press.target, .event = describe(contact, pinches.back(), Kind::PinchStart)});
    }

    void pinch(Pinch& fingers, Contact& contact, Events& events) {
        const std::optional<Point> from = castFinger(fingers.first, fingers);
        const std::optional<Point> to = castFinger(fingers.second, fingers);
        if (!from || !to) {
            return;
        }

        const Point span = *to - *from;
        const Point travel = (*from + *to) * 0.5F - fingers.middle;
        const float scale = span.getLength() / fingers.span.getLength();
        if (scale >= kLeastSpan) {
            fingers.rotation += math::Math::wrapAngle(Derived::getTurn(fingers.span, span, fingers.plane) - fingers.rotation);
            fingers.scale = scale;
        }

        fingers.delta = travel - fingers.travel;
        fingers.travel = travel;
        events.push_back({.target = fingers.target, .event = describe(contact, fingers, Kind::Pinch)});
    }

    [[nodiscard]] std::optional<Point> castFinger(std::uint64_t id, const Pinch& fingers) const {
        const Contact* finger = find(ui::PointerEvent{.id = id, .device = ui::PointerEvent::Device::Touch});
        return finger != nullptr ? Derived::cast(finger->aim, fingers.plane, fingers.middle) : std::nullopt;
    }

    void endPinch(const Contact& contact, bool cancelled, Events& events) {
        Pinch* fingers = findPinch(contact);
        if (fingers == nullptr) {
            return;
        }

        fingers->delta = {};
        Event event = describe(contact, *fingers, Kind::PinchEnd);
        event.cancelled = cancelled;
        events.push_back({.target = fingers->target, .event = std::move(event)});
        pinches.erase(pinches.begin() + (fingers - pinches.data()));
    }

    [[nodiscard]] static Event describe(const Contact& contact, Kind kind, const Node& node, const Hit* hit) {
        Event event{};
        event.kind = kind;
        event.device = contact.event.device;
        event.id = contact.event.id;
        event.button = contact.event.button;
        event.modifiers = contact.event.modifiers;
        event.node = node;
        event.point = contact.point;
        Derived::describeAim(event, contact.aim, hit);
        if (contact.press && contact.press->drag) {
            event.travel = contact.press->drag->travel;
            event.point = contact.press->grab + event.travel;
        }

        return event;
    }

    [[nodiscard]] static Event describe(const Contact& contact, const Pinch& fingers, Kind kind) {
        Event event = describe(contact, kind, contact.press->node, nullptr);
        event.point = fingers.middle + fingers.travel;
        event.travel = fingers.travel;
        event.delta = fingers.delta;
        event.scale = fingers.scale;
        event.rotation = fingers.rotation;
        return event;
    }

    // Hands the listeners the events and lets every one hear them, then throws the first failure of a listener. An event that waits behind a listener that moved the origin of the world takes the move.
    void emit(Events& events) {
        core::FailureList failures;
        const auto stood = self().getShift();
        for (Pending& pending : events) {
            if (!pending.target->alive) {
                continue;
            }

            self().catchUp(pending.event, stood);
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

    Click lastClick;

    // The storage of the events, which the call that emits takes for itself, since a listener may cast a pointer of its own.
    Events storage;
};

} // namespace haylen::nodes
