#include "ui/ScrollArbiter.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "haylen/ui/ItemStack.hpp"

namespace haylen::ui {

// The momentum of a trackpad counts apart, the fingers that touch it and leave it count once per frame, and the scroll they make while they move counts with the points of the frame. The points that the fingers of a trackpad with phases move from where they touched it are the samples of their speed.
void ScrollArbiter::addWheel(math::Vec2 scroll, bool precise, platform::Event::ScrollPhase phase, double seconds) noexcept {
    using Phase = platform::Event::ScrollPhase;
    if (phase == Phase::Momentum) {
        pending.momentum += scroll;
        return;
    }

    pendingTouched = pendingTouched || phase == Phase::Began;
    pendingLifted = pendingLifted || phase == Phase::Ended;
    pendingPhased = pendingPhased || phase != Phase::None;
    (precise ? pending.points : pending.lines) += scroll;

    if (phase == Phase::Began) {
        trackpad.clear();
        trackpadTravel = {};
    }

    if (precise && phase != Phase::None) {
        trackpadTravel += scroll;
        trackpad.add(seconds, trackpadTravel);
        trackpadTime = seconds;
    }
}

void ScrollArbiter::addRotary(float steps) noexcept {
    pending.lines.y -= steps;
    pendingRotary = true;
}

bool ScrollArbiter::isEmpty(const Wheel& value) noexcept {
    return value.lines.isZero() && value.points.isZero();
}

// A wheel without phases cannot tell a new gesture from one that turns, so the motion since the gesture last moved along its axis turns it once it goes across the axis more than twice as far as along it, by at least a step of a wheel or a few points of a trackpad.
bool ScrollArbiter::trackTurn() noexcept {
    crossing.lines += wheel.lines;
    crossing.points += wheel.points;
    const bool stepped = !crossing.lines.isZero();
    const math::Vec2 motion = stepped ? crossing.lines : crossing.points;
    const float along = std::fabs(vertical ? motion.y : motion.x);
    const float across = std::fabs(vertical ? motion.x : motion.y);
    if (across <= along) {
        crossing = {};
        return false;
    }

    return across > along * kTurnRatio && (stepped || across >= kTurnPoints);
}

ItemStack::Id ScrollArbiter::choose(std::span<const Offer> offers) noexcept {
    const Offer* best = nullptr;
    for (const Offer& offer : offers) {
        if (best == nullptr || (offer.movable && !best->movable) || (offer.movable == best->movable && offer.size < best->size)) {
            best = &offer;
        }
    }

    return best != nullptr ? best->area : 0;
}

void ScrollArbiter::chooseArea() {
    const math::Vec2 motion = waiting.lines.isZero() ? waiting.points : waiting.lines;
    const float toward = vertical ? motion.y : motion.x;
    wheelOffers.clear();
    for (const Area& area : previousAreas) {
        const bool placed = rotary ? area.centered : area.hovered && pointer && area.bounds.contains(*pointer);
        if (area.horizontal != vertical && placed && area.maximum > 0.0) {
            wheelOffers.push_back({.area = area.id, .size = area.bounds.width * area.bounds.height, .movable = toward > 0.0F ? area.position > 0.0 : area.position < area.maximum});
        }
    }

    wheelArea = choose(wheelOffers);
}

// An item near the start or the end of an area scrolls it that way, faster the closer it gets, up to full speed at the edge and past it, and among the areas it nears that can move that way the smallest one scrolls, so an area inside another wins over it.
void ScrollArbiter::chooseEdge(math::Vec2 place) {
    edgeArea = 0;
    edgeFactor = 0.0F;
    float smallest = 0.0F;
    for (const EdgeArea& area : previousEdgeAreas) {
        const float along = area.horizontal ? place.x - area.bounds.x : place.y - area.bounds.y;
        const float across = area.horizontal ? place.y - area.bounds.y : place.x - area.bounds.x;
        const float length = area.horizontal ? area.bounds.width : area.bounds.height;
        const float breadth = area.horizontal ? area.bounds.height : area.bounds.width;
        if (area.edge <= 0.0F || across < 0.0F || across > breadth || along < -area.edge || along > length + area.edge) {
            continue;
        }

        float factor = 0.0F;
        if (along < area.edge && area.position > 0.0) {
            factor = -(1.0F - std::max(along, 0.0F) / area.edge);
        } else if (along > length - area.edge && area.position < area.maximum) {
            factor = 1.0F - std::max(length - along, 0.0F) / area.edge;
        }

        const float size = area.bounds.width * area.bounds.height;
        if (factor != 0.0F && (edgeArea == 0 || size < smallest)) {
            edgeArea = area.id;
            edgeFactor = factor;
            smallest = size;
        }
    }
}

void ScrollArbiter::holdFinger(math::Vec2 point, double seconds) noexcept {
    held = HeldFinger{.start = point, .position = point, .previous = point};
    heldTracker.clear();
    heldTracker.add(seconds, point);
}

void ScrollArbiter::setPointsPerUnit(float value) noexcept {
    if (value > 0.0F) {
        dragSlopUnits = GestureArena::kSlopPoints / value;
    }
}

void ScrollArbiter::moveFinger(math::Vec2 point, double seconds) noexcept {
    if (!held) {
        return;
    }

    held->position = point;
    held->travelled = held->travelled || (point - held->start).getLengthSquared() >= dragSlopUnits * dragSlopUnits;
    heldTracker.add(seconds, point);
}

bool ScrollArbiter::releaseFinger(double seconds) noexcept {
    const std::optional<HeldFinger> finger = std::exchange(held, std::nullopt);
    if (finger) {
        liftVelocity = heldTracker.getVelocity(seconds);
    }

    return finger && !finger->travelled;
}

void ScrollArbiter::beginFrame(float seconds, const PointerFrame& frame) {
    pointer = frame.getPosition();
    frameSeconds = seconds;
    readPress(frame);

    edgeAreas.swap(previousEdgeAreas);
    edgeAreas.clear();
    itemDragged = std::exchange(carrying, false);
    if (itemDragged && pointer) {
        chooseEdge(*pointer);
    } else {
        edgeArea = 0;
    }

    wheel = std::exchange(pending, {});
    delivered = wheel;
    touched = std::exchange(pendingTouched, false);
    lifted = std::exchange(pendingLifted, false);
    const bool framePhased = std::exchange(pendingPhased, false);
    const bool frameRotary = std::exchange(pendingRotary, false);
    areas.swap(previousAreas);
    areas.clear();

    // A gesture of a trackpad with phases lasts while its fingers are on it or its momentum goes on, until fingers touch it again. A wheel without phases that pauses, that rests while the pointer moves on or that turns to the other axis ends its gesture. The next wheel starts a gesture along the axis it moves most.
    const bool scrolled = !isEmpty(wheel);
    const bool turned = gesture && !phased && scrolled && trackTurn();
    const bool pointerMoved = pointer.has_value() != wheelPointer.has_value() || (pointer && (*pointer - *wheelPointer).getLengthSquared() > kPointerTravel * kPointerTravel);
    const bool paused = quiet > kGesturePause || (quiet > kPointerPause && pointerMoved);
    if (gesture && !fingers && (turned || touched || (phased && wheel.momentum.isZero()) || paused)) {
        gesture = false;
    }

    fingers = (fingers || touched || (framePhased && scrolled)) && !lifted;

    if (scrolled && !gesture) {
        // A gesture that turned starts with the motion that turned it, which no area took yet.
        const Wheel start = turned ? std::exchange(crossing, {}) : wheel;
        const math::Vec2 motion = start.lines.isZero() ? start.points : start.lines;

        gesture = true;
        phased = framePhased;
        rotary = frameRotary;
        vertical = std::fabs(motion.y) >= std::fabs(motion.x);
        crossing = {};
        delivered.lines = start.lines;
        delivered.points = start.points;
        waiting = start;
        chooseArea();
        waiting = wheelArea == 0 ? start : Wheel{};
    } else if (!isEmpty(waiting)) {
        chooseArea();
        delivered.lines += waiting.lines;
        delivered.points += waiting.points;
        waiting = {};
    }

    quiet = scrolled ? 0.0F : quiet + seconds;

    if (scrolled) {
        wheelPointer = pointer;
    }

    // An item that the finger picked up in the frame the drag offers came keeps the finger. The content of the area that takes the finger follows it from the slop on.
    if (!press.down && !press.lifted) {
        dragArea = 0;
    } else if (dragArea == 0 && !dragOffers.empty() && !itemDragged) {
        dragArea = choose(dragOffers);
        dragOrigin = press.start;
        dragSlop = dragSlopUnits;
    }

    dragOffers.clear();
}

// A held finger never reaches the pointer of the UI, so the areas read it here in place of the pointer. A press that lifted in this frame keeps where it travelled and how it moved in its last frame, so an area can still take a finger that flicked away.
void ScrollArbiter::readPress(const PointerFrame& frame) {
    const Press previous = press;
    if (held) {
        const math::Vec2 velocity = heldTracker.getVelocity();
        press = {.start = held->start, .travel = held->position - held->start, .motion = held->position - held->previous, .velocity = velocity, .began = std::exchange(held->began, false), .down = true, .touch = true};
        held->previous = held->position;
        return;
    }

    const bool down = frame.isDown();
    if (!down && previous.down) {
        press = previous;
        press.velocity = liftVelocity.value_or(frame.getVelocity());
        press.began = false;
        press.down = false;
        press.lifted = true;
        liftVelocity.reset();
        return;
    }

    const math::Vec2 motion = down ? frame.getMotion() : math::Vec2{};
    const math::Vec2 velocity = down ? frame.getVelocity() : math::Vec2{};
    press = {.start = frame.getButton().start, .travel = frame.getTravel(), .motion = motion, .velocity = velocity, .began = frame.hasBegun(), .down = down, .touch = frame.isFingerLike()};
}

ScrollArbiter::AxisWheel ScrollArbiter::takeWheel(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum, bool hovered, bool centered) {
    areas.push_back({.id = area, .bounds = bounds, .horizontal = horizontal, .position = position, .maximum = maximum, .hovered = hovered, .centered = centered});

    AxisWheel result{.touched = touched && hovered && pointer && bounds.contains(*pointer)};
    if (!gesture || vertical == horizontal || area != wheelArea) {
        return result;
    }

    result.lines = horizontal ? delivered.lines.x : delivered.lines.y;
    result.points = horizontal ? delivered.points.x : delivered.points.y;
    result.momentum = horizontal ? delivered.momentum.x : delivered.momentum.y;
    result.velocity = static_cast<float>(horizontal ? trackpad.getVelocity(trackpadTime).x : trackpad.getVelocity(trackpadTime).y);
    result.held = phased && (fingers || lifted);
    result.lifted = phased && lifted;
    return result;
}

bool ScrollArbiter::takeDrag(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal) {
    if (dragArea != 0) {
        return dragArea == area;
    }

    if (itemDragged) {
        return false;
    }

    if (!press.down || !bounds.contains(press.start)) {
        return false;
    }

    const float along = std::fabs(horizontal ? press.travel.x : press.travel.y);
    const float across = std::fabs(horizontal ? press.travel.y : press.travel.x);
    if (along >= dragSlopUnits && along > across) {
        dragOffers.push_back({.area = area, .size = bounds.width * bounds.height, .movable = true});
    }

    return false;
}

void ScrollArbiter::catchDrag(ItemStack::Id area) noexcept {
    if (dragArea != 0 || !press.down || itemDragged) {
        return;
    }

    dragArea = area;
    dragOrigin = press.start + press.travel;
    dragSlop = 0.0F;
}

float ScrollArbiter::getDragTravel(bool horizontal) const noexcept {
    const math::Vec2 travel = press.start + press.travel - dragOrigin;
    const float along = horizontal ? travel.x : travel.y;
    if (std::fabs(along) <= dragSlop) {
        return 0.0F;
    }

    return along - std::copysign(dragSlop, along);
}

float ScrollArbiter::takeEdgeScroll(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum, float edge) {
    edgeAreas.push_back({.id = area, .bounds = bounds, .horizontal = horizontal, .position = position, .maximum = maximum, .edge = edge});
    return area == edgeArea ? edgeFactor * kEdgeSpeed * frameSeconds : 0.0F;
}

} // namespace haylen::ui
