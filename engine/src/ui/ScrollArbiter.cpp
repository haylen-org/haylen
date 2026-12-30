#include "ui/ScrollArbiter.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>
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
        if (offer.surface) {
            continue;
        }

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
    held = HeldFinger{.start = point, .position = point, .previous = point, .landed = seconds};
    heldTracker.clear();
    heldTracker.add(seconds, point);
}

void ScrollArbiter::setPointsPerUnit(float value) noexcept {
    if (value > 0.0F) {
        pointsPerUnit = value;
    }
}

void ScrollArbiter::moveFinger(math::Vec2 point, double seconds) noexcept {
    if (!held) {
        return;
    }

    held->position = point;
    held->travelled = held->travelled || (point - held->start).getLengthSquared() >= getDragSlop() * getDragSlop();
    heldTracker.add(seconds, point);
}

void ScrollArbiter::replaceFinger(math::Vec2 point, double seconds) noexcept {
    if (!held) {
        return;
    }

    const math::Vec2 jump = point - held->position;
    held->start += jump;
    held->previous += jump;
    held->position = point;
    dragOrigin += jump;
    heldTracker.clear();
    heldTracker.add(seconds, point);
}

bool ScrollArbiter::releaseFinger(double seconds, bool fingerLifted) noexcept {
    const std::optional<HeldFinger> finger = std::exchange(held, std::nullopt);
    if (!finger || !fingerLifted) {
        return false;
    }

    if (finger->travelled) {
        lifts.push_back({.finger = *finger, .seconds = seconds, .velocity = heldTracker.getVelocity(seconds), .settledVelocity = heldTracker.getSettledVelocity(seconds)});
        return false;
    }

    pendingHeldTap = true;
    return true;
}

void ScrollArbiter::beginFrame(float seconds, double now, const PointerFrame& frame) {
    pointer = frame.getPosition();
    frameSeconds = seconds;
    frameTime = now;
    heldTap = std::exchange(pendingHeldTap, false);
    readPress(frame);
    withheld = withheld && (press.down || press.lifted) && !press.began;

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

    // The chain of a finger that lifted stays until the next press, so its flings still pass from area to area, and the press that begins ends the drag with it, since it may come in the frame after the finger lifted.
    if (press.began) {
        links.clear();
        dragArea = 0;
    }

    // An item that the finger picked up in the frame the drag offers came keeps the finger. The content of the area that takes the finger follows it from the slop on.
    if (!press.down && !press.lifted) {
        dragArea = 0;
    } else if (dragArea == 0 && !itemDragged && !withheld) {
        // The areas around the finger offer from the frame it landed on, and nothing else takes a finger that a scroll won, so the content moves in the frame that shows it past the slop. Any other finger waits a frame, in which an item may still pick it up.
        std::erase_if(dragOffers, [this](const Offer& offer) { return !offer.surface && !offer.travelled && !(scrollWon && isPastSlop(offer.horizontal)); });
        dragArea = choose(dragOffers);
        if (dragArea != 0) {
            linkDrag();
        }
    } else if (!links.empty()) {
        linkAreasAround();
    }

    if (dragArea != 0) {
        shareDrag();
    }

    if (press.lifted) {
        chooseFlinger();
    }

    dragOffers.clear();
}

ScrollArbiter::DragRoom ScrollArbiter::DragRoom::along(double start, double maximum, bool mirrored, bool pullsValue) noexcept {
    const double end = maximum - start;
    return mirrored ? DragRoom{.forward = end, .backward = start, .pulls = pullsValue} : DragRoom{.forward = start, .backward = end, .pulls = pullsValue};
}

// The slop comes off once, where the area takes the finger, so a finger that turns back moves the content all the way, also over the place where it landed.
void ScrollArbiter::linkDrag() {
    const float slop = getDragSlop();
    dragOrigin = press.start + math::Vec2{std::clamp(press.travel.x, -slop, slop), std::clamp(press.travel.y, -slop, slop)};
    links.clear();
    dragGiven = 0.0;
    caught = false;

    const auto chosen = std::ranges::find(dragOffers, dragArea, &Offer::area);
    dragHorizontal = chosen->horizontal;
    const DragRoom room = chosen->room.value_or(DragRoom{});
    links.push_back({.area = dragArea, .size = chosen->size, .room = room, .pulls = room.pulls});
    if (chosen->room) {
        linkAreasAround();
    }
}

void ScrollArbiter::linkAreasAround() {
    const float smallest = links.front().size;
    for (const Offer& offer : dragOffers) {
        const bool along = offer.horizontal == dragHorizontal && offer.room;
        const bool around = offer.surface || offer.size >= smallest;
        if (along && around && findLink(offer.area) == nullptr) {
            links.push_back({.area = offer.area, .size = offer.size, .place = links.size(), .room = *offer.room, .pulls = offer.room->pulls, .surface = offer.surface});
        }
    }

    std::ranges::sort(std::next(links.begin()), links.end(), [](const Link& lhs, const Link& rhs) { return std::tie(lhs.surface, lhs.size, lhs.place) < std::tie(rhs.surface, rhs.size, rhs.place); });
}

// Content that lies past the end that the finger moves it away from comes back to that end first, the outer areas first. Then each area moves as far as its range lets it, the innermost first, and what remains stretches one of them past its end. Each area moves by its share at once, so its room counts the share from now on.
void ScrollArbiter::shareDrag() {
    const double travel = getDragTravel(dragHorizontal);
    const double motion = travel - dragGiven;
    dragGiven = travel;
    for (Link& link : links) {
        link.share = 0.0;
    }

    if (links.size() == 1) {
        links.front().share = motion;
    } else if (motion != 0.0) {
        const bool forward = motion > 0.0;
        double rest = std::fabs(motion);
        for (auto link = links.rbegin(); link != links.rend() && rest > 0.0; ++link) {
            const double behind = forward ? link->room.backward : link->room.forward;
            const double back = behind < 0.0 ? std::min(rest, -behind) : 0.0;
            link->share += back;
            rest -= back;
        }

        for (Link& link : links) {
            const double ahead = forward ? link.room.forward : link.room.backward;
            const double moved = std::clamp(ahead - link.share, 0.0, rest);
            link.share += moved;
            rest -= moved;
        }

        findStretchedLink(forward).share += rest;
        for (Link& link : links) {
            link.share = forward ? link.share : -link.share;
        }
    }

    for (Link& link : links) {
        link.room.forward -= link.share;
        link.room.backward += link.share;
    }
}

ScrollArbiter::Link& ScrollArbiter::findStretchedLink(bool forward) noexcept {
    const auto pulling = forward ? std::ranges::find(links, true, &Link::pulls) : links.end();
    return pulling == links.end() ? getOutermostArea() : *pulling;
}

bool ScrollArbiter::isDragging(ItemStack::Id area) const noexcept {
    return dragArea != 0 && std::ranges::find(links, area, &Link::area) != links.end();
}

ScrollArbiter::Link& ScrollArbiter::getOutermostArea() noexcept {
    const auto outermost = std::ranges::find(links.rbegin(), links.rend(), false, &Link::surface);
    return *outermost;
}

ScrollArbiter::Link* ScrollArbiter::findAreaAround(ItemStack::Id area) noexcept {
    const auto link = std::ranges::find(links, area, &Link::area);
    const auto around = link != links.end() ? std::next(link) : link;
    return around == links.end() || around->surface ? nullptr : &*around;
}

// Content stretched past an end springs back with the speed of the finger. A surface that rests lower than it can goes on up, and otherwise the innermost area with room the way the finger moved flings. When none has room, the surface goes on down or the outermost area flings.
void ScrollArbiter::chooseFlinger() noexcept {
    if (links.empty()) {
        return;
    }

    // The curve through a hard brake ends at no speed, and the settled speed then still tells which way the finger went.
    const double velocity = dragHorizontal ? press.velocity.x : press.velocity.y;
    const double settled = dragHorizontal ? press.settledVelocity.x : press.settledVelocity.y;
    const bool forward = (velocity != 0.0 ? velocity : settled) > 0.0;
    Link* surface = links.back().surface ? &links.back() : nullptr;
    Link* flinger = surface != nullptr && forward ? surface : &getOutermostArea();
    for (Link& link : links) {
        link.flings = false;
    }

    const auto stretched = std::ranges::find_if(links, [](const Link& link) { return !link.surface && link.room.isPastEnd(); });
    if (stretched != links.end()) {
        flinger = &*stretched;
    } else if (surface != nullptr && !forward && surface->room.forward < 0.0) {
        flinger = surface;
    } else {
        for (Link& link : links) {
            const double ahead = forward ? link.room.forward : link.room.backward;
            if (!link.surface && ahead > 0.0) {
                flinger = &link;
                break;
            }
        }
    }

    flinger->flings = true;
}

ScrollArbiter::Link* ScrollArbiter::findLink(ItemStack::Id area) noexcept {
    const auto link = std::ranges::find(links, area, &Link::area);
    return link == links.end() ? nullptr : &*link;
}

ScrollArbiter::DragShare ScrollArbiter::takeDragShare(ItemStack::Id area, DragRoom room) {
    Link* link = findLink(area);
    if (link == nullptr || dragArea == 0) {
        return {};
    }

    link->room = {.forward = room.forward - link->share, .backward = room.backward + link->share};
    return {.distance = link->share, .chained = findAreaAround(area) != nullptr};
}

float ScrollArbiter::getAge(double seconds, double now) const noexcept {
    return seconds > 0.0 ? static_cast<float>(std::max(0.0, now - seconds)) : frameSeconds;
}

double ScrollArbiter::findLiftEnd() const noexcept {
    const HeldFinger* next = lifts.size() > 1 ? &lifts[1].finger : (held ? &*held : nullptr);
    return next != nullptr ? std::min(frameTime, next->landed) : frameTime;
}

ScrollArbiter::Fling ScrollArbiter::takeRelease(ItemStack::Id area, ScrollPhysics physics) const noexcept {
    const auto link = std::ranges::find(links, area, &Link::area);
    if (link == links.end() || !link->flings) {
        return {};
    }

    const math::Vec2 velocity = physics == ScrollPhysics::Bounce ? press.settledVelocity : press.velocity;
    return {.velocity = dragHorizontal ? velocity.x : velocity.y, .late = press.sinceLift - frameSeconds};
}

void ScrollArbiter::handFling(ItemStack::Id area, Fling fling) noexcept {
    if (Link* around = findAreaAround(area)) {
        around->handed = fling;
    }
}

std::optional<ScrollArbiter::Fling> ScrollArbiter::takeFling(ItemStack::Id area) noexcept {
    Link* link = findLink(area);
    return link == nullptr ? std::nullopt : std::exchange(link->handed, std::nullopt);
}

// A held finger never reaches the pointer of the UI, so the areas read it here in place of the pointer. A press that lifted in this frame keeps where it travelled and how it moved in its last frame, so an area can still take a finger that flicked away.
// A held finger that lifted first shows the frame the way that no frame read yet, and lifts in the next one, as the pointer of the UI does, so a finger that lands, flicks and lifts between two frames still drags and flings.
void ScrollArbiter::readPress(const PointerFrame& frame) {
    const Press previous = press;
    dragOrigin += held ? math::Vec2{} : frame.getHandover();
    if (!lifts.empty()) {
        Lift& lift = lifts.front();
        if (lift.finger.began || lift.finger.position != lift.finger.previous) {
            press = follow(lift.finger, lift.velocity);
        } else {
            press = {.start = lift.finger.start, .travel = lift.finger.position - lift.finger.start, .motion = {}, .velocity = lift.velocity, .settledVelocity = lift.settledVelocity, .sinceLift = getAge(lift.seconds, findLiftEnd()), .lifted = true, .touch = true};
            lifts.erase(lifts.begin());
        }

        return;
    }

    if (held) {
        press = follow(*held, heldTracker.getVelocity(), heldTracker.findDragOffset(refresh));
        return;
    }

    const bool down = frame.isDown();
    if (!down && previous.down && (heldTap || frame.hasLifted())) {
        press = previous;
        press.velocity = heldTap ? math::Vec2{} : frame.getVelocity();
        press.settledVelocity = heldTap ? math::Vec2{} : frame.getSettledVelocity();
        press.sinceLift = heldTap ? 0.0F : getAge(frame.getLiftTime(), frameTime);
        press.began = false;
        press.down = false;
        press.lifted = true;
        return;
    }

    const bool began = frame.hasBegun();
    const math::Vec2 travel = frame.getLatestTravel() + frame.getDragOffset(refresh);
    const math::Vec2 motion = down ? travel - (began ? math::Vec2{} : previous.travel) : math::Vec2{};
    const math::Vec2 velocity = down ? frame.getVelocity() : math::Vec2{};
    press = {.start = frame.getButton().start, .travel = travel, .motion = motion, .velocity = velocity, .began = began, .down = down, .touch = frame.isFingerLike()};
}

ScrollArbiter::Press ScrollArbiter::follow(HeldFinger& finger, math::Vec2 velocity, math::Vec2 offset) noexcept {
    const math::Vec2 motion = finger.position - std::exchange(finger.previous, finger.position);
    return {.start = finger.start, .travel = finger.position + offset - finger.start, .motion = motion, .velocity = velocity, .began = std::exchange(finger.began, false), .down = true, .touch = true};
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
    result.late = result.lifted ? getAge(trackpadTime, frameTime) - frameSeconds : 0.0F;
    return result;
}

bool ScrollArbiter::takeDrag(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, std::optional<DragRoom> room, bool won) {
    const bool linked = dragArea != 0 && findLink(area) != nullptr;
    if (linked && area == dragArea) {
        dragBounds = bounds;
    }

    if (linked || itemDragged || withheld || !press.down || !bounds.contains(press.start)) {
        return linked;
    }

    // The areas around one that caught the finger as its content glided join its chain without a slop of their own.
    const float size = bounds.width * bounds.height;
    if (dragArea != 0) {
        if (caught && horizontal == dragHorizontal && room) {
            dragOffers.push_back({.area = area, .size = size, .movable = true, .horizontal = horizontal, .room = room});
        }

        return false;
    }

    const bool travelled = isPastSlop(horizontal);
    dragOffers.push_back({.area = area, .size = size, .movable = true, .horizontal = horizontal, .room = room, .travelled = travelled});
    return won && press.began && travelled && takeLanding(area);
}

// The areas around the one that won have offered already, since they draw before it, and drew without their shares, so the area takes the finger only when it moves alone, and otherwise the next frame shares the travel among them.
bool ScrollArbiter::takeLanding(ItemStack::Id area) {
    dragArea = area;
    linkDrag();
    shareDrag();
    const bool alone = std::ranges::all_of(std::next(links.begin()), links.end(), [](const Link& link) { return link.share == 0.0; });
    if (!alone) {
        dragArea = 0;
        links.clear();
    }

    return alone;
}

bool ScrollArbiter::isPastSlop(bool horizontal) const noexcept {
    const float along = std::fabs(horizontal ? press.travel.x : press.travel.y);
    const float across = std::fabs(horizontal ? press.travel.y : press.travel.x);
    return along >= getDragSlop() && along > across;
}

// The surface joins as the area inside takes the drag, or in the next frame when that area caught the finger on content that glides.
bool ScrollArbiter::joinDrag(ItemStack::Id surface, const math::Rect2D& bounds, bool horizontal, DragRoom room) {
    if (isDragging(surface)) {
        return true;
    }

    const bool follows = dragArea == 0 || ((caught || press.began) && horizontal == dragHorizontal);
    if (follows && !itemDragged && press.down && bounds.contains(press.start)) {
        dragOffers.push_back({.area = surface, .size = bounds.width * bounds.height, .horizontal = horizontal, .room = room, .surface = true});
    }

    return false;
}

void ScrollArbiter::catchDrag(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, DragRoom room) {
    if (dragArea != 0 || !press.down || itemDragged) {
        return;
    }

    dragArea = area;
    dragBounds = bounds;
    dragOrigin = press.start + press.travel;
    dragHorizontal = horizontal;
    dragGiven = 0.0;
    caught = true;
    links.clear();
    links.push_back({.area = area, .size = bounds.width * bounds.height, .room = room, .pulls = room.pulls});
}

float ScrollArbiter::getDragTravel(bool horizontal) const noexcept {
    const math::Vec2 travel = press.start + press.travel - dragOrigin;
    return horizontal ? travel.x : travel.y;
}

float ScrollArbiter::takeEdgeScroll(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum, float edge) {
    edgeAreas.push_back({.id = area, .bounds = bounds, .horizontal = horizontal, .position = position, .maximum = maximum, .edge = edge});
    return area == edgeArea ? edgeFactor * kEdgeSpeed * frameSeconds : 0.0F;
}

} // namespace haylen::ui
