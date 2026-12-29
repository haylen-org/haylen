#include "ui/motion/MotionSet.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/math/Easing.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/motion/Interpolation.hpp"
#include "haylen/ui/style/StyleBlock.hpp"
#include "haylen/ui/style/StyleProperty.hpp"

namespace haylen::ui {

// The numbers of a property that moves again start from the look on the screen, and a spring takes over the speed of the numbers it moved before when their count stays the same. A property that already moves to the target it has now goes on in its own time, whatever else the new style changes.
bool MotionSet::moveStyle(Component& node, const ResolvedStyle& onScreen, const ResolvedStyle& target, bool reduced) {
    Slot& slot = acquire(node);
    if (onScreen.getParts().size() != target.getParts().size()) {
        stopStyle(node);
        return false;
    }

    const bool goesOn = slot.styleMoving && &onScreen == &slot.shown;
    if (&onScreen != &slot.from) {
        slot.from = onScreen;
    }

    slot.previous.swap(slot.channels);
    slot.previousStart.swap(slot.start);
    slot.previousEnd.swap(slot.end);
    slot.previousValue.swap(slot.value);
    slot.previousVelocity.swap(slot.velocity);
    slot.goesOn = goesOn;
    const bool heard = node.isListening(Component::Notice::TransitionEnd);

    slot.channels.clear();
    slot.start.clear();
    slot.end.clear();
    slot.value.clear();
    slot.velocity.clear();
    slot.shown = target;
    if (&target != &slot.target) {
        slot.target = target;
    }

    const std::size_t firstEnd = ends.size();
    for (std::size_t part = 0; part < target.getParts().size(); ++part) {
        addStyleChannels(slot, part, reduced);
        addPropertyChannels(slot, part, reduced);
    }

    if (heard) {
        addBrokenEnds(slot, firstEnd);
    }

    slot.held = false;
    slot.departureStarted = slot.departing;
    slot.styleMoving = !slot.channels.empty();
    node.shownStyle = slot.styleMoving || slot.departing ? &slot.shown : nullptr;
    node.markStyleReach(StyleBlock::kReachBox | StyleBlock::kReachText, false);
    if (slot.departing && !slot.styleMoving) {
        slot.departed = true;
    }

    return slot.styleMoving;
}

MotionSet::End MotionSet::describeEnd(Component& node, const Channel& channel, bool cancelled) {
    const KindDescriptor& kind = node.getKindDescriptor();
    const std::string_view property = channel.styleProperty ? std::string_view(kind.getStyleProperties()[*channel.styleProperty].name) : core::EnumNames<Transition::Property>::name(channel.property);
    const std::string_view part = channel.part > 0 ? std::string_view(kind.getParts()[channel.part - 1U]) : std::string_view();
    return {.node = &node, .property = property, .part = part, .cancelled = cancelled};
}

bool MotionSet::carriesOn(const Slot& slot, const Channel& broken) noexcept {
    const auto next = std::ranges::find_if(slot.channels, [&broken](const Channel& entry) { return entry.part == broken.part && entry.property == broken.property && entry.styleProperty == broken.styleProperty && entry.count == broken.count; });
    if (next == slot.channels.end()) {
        return false;
    }

    const std::span<const float> before = std::span<const float>(slot.previousEnd).subspan(broken.first, broken.count);
    return std::ranges::equal(before, std::span<const float>(slot.end).subspan(next->first, next->count));
}

void MotionSet::addBrokenEnds(Slot& slot, std::size_t firstEnd) {
    for (const Channel& broken : slot.previous) {
        if (broken.progress.running && !carriesOn(slot, broken)) {
            ends.insert(ends.begin() + static_cast<std::ptrdiff_t>(firstEnd), describeEnd(*slot.node, broken, true));
            ++firstEnd;
        }
    }
}

void MotionSet::tellEnds(Context& context) {
    for (const End& end : ends) {
        context.emit(*end.node, Component::TransitionEnded{.property = std::string(end.property), .part = std::string(end.part), .cancelled = end.cancelled});
    }

    ends.clear();
}

// A property whose transition the reduced motion of the system leaves out takes its target at once, which ends its transition for a node that listens.
void MotionSet::addStyleChannels(Slot& slot, std::size_t part, bool reduced) {
    ResolvedStyle::Part& from = slot.from.getParts()[part];
    ResolvedStyle::Part& to = slot.target.getParts()[part];
    const bool heard = slot.node->isListening(Component::Notice::TransitionEnd);
    for (std::size_t index = 0; index < Transition::kPropertyCount; ++index) {
        const auto property = static_cast<Transition::Property>(index);
        const Transition* found = slot.target.findTransition(to, property);
        if (found == nullptr) {
            continue;
        }

        const Transition transition = reduced ? found->reduced(property) : *found;
        if (transition.isInstant() && !heard) {
            continue;
        }

        Interpolation::align(from, to, property);
        fromNumbers.clear();
        toNumbers.clear();
        Interpolation::gather(from, to, property, fromNumbers);
        Interpolation::gather(to, from, property, toNumbers);
        if (fromNumbers == toNumbers) {
            continue;
        }

        const Channel channel{.part = static_cast<std::uint16_t>(part), .property = property, .transition = transition};
        if (transition.isInstant()) {
            ends.push_back(describeEnd(*slot.node, channel, false));
            continue;
        }

        addChannel(slot, channel, fromNumbers, toNumbers);

        // The speed of the last morph ran along its own way, so the way of a new one starts at rest.
        if (property == Transition::Property::Radius && from.morph != nullptr) {
            slot.velocity.back() = 0.0F;
        }
    }
}

// A style property of the kind changes only what the kind paints, so reduced motion treats it as a color, which an essential transition blends.
void MotionSet::addPropertyChannels(Slot& slot, std::size_t part, bool reduced) {
    const ResolvedStyle::Part& from = slot.from.getParts()[part];
    const ResolvedStyle::Part& to = slot.target.getParts()[part];
    const std::span<const StyleProperty> declared = slot.node->getKindDescriptor().getStyleProperties();
    const bool heard = slot.node->isListening(Component::Notice::TransitionEnd);
    for (std::size_t index = 0; index < to.properties.size(); ++index) {
        const Transition* found = slot.target.findPropertyTransition(to, index);
        if (found == nullptr) {
            continue;
        }

        const Transition transition = reduced ? found->reduced(Transition::Property::Color) : *found;
        if (transition.isInstant() && !heard) {
            continue;
        }

        const bool color = declared[index].isColor();
        fromNumbers.clear();
        toNumbers.clear();
        Interpolation::gatherStyleProperty(from.properties[index], color, fromNumbers);
        Interpolation::gatherStyleProperty(to.properties[index], color, toNumbers);
        if (fromNumbers == toNumbers) {
            continue;
        }

        const Channel channel{.part = static_cast<std::uint16_t>(part), .styleProperty = static_cast<std::uint16_t>(index), .transition = transition};
        if (transition.isInstant()) {
            ends.push_back(describeEnd(*slot.node, channel, false));
            continue;
        }

        addChannel(slot, channel, fromNumbers, toNumbers);
    }
}

void MotionSet::addChannel(Slot& slot, Channel channel, std::span<const float> from, std::span<const float> to) {
    channel.first = static_cast<std::uint32_t>(slot.start.size());
    channel.count = static_cast<std::uint32_t>(from.size());
    slot.end.insert(slot.end.end(), to.begin(), to.end());

    const auto previous = std::ranges::find_if(slot.previous, [&channel](const Channel& entry) { return entry.part == channel.part && entry.property == channel.property && entry.styleProperty == channel.styleProperty && entry.count == channel.count; });
    const bool morphs = channel.property == Transition::Property::Radius && !channel.styleProperty && slot.from.getParts()[channel.part].morph != nullptr;
    if (slot.goesOn && !morphs && previous != slot.previous.end() && previous->progress.running && std::ranges::equal(std::span<const float>(slot.previousEnd).subspan(previous->first, previous->count), to)) {
        goOn(slot, *previous, channel);
        return;
    }

    slot.start.insert(slot.start.end(), from.begin(), from.end());
    slot.value.insert(slot.value.end(), from.begin(), from.end());
    if (previous != slot.previous.end()) {
        const std::span<const float> carried = std::span<const float>(slot.previousVelocity).subspan(previous->first, previous->count);
        slot.velocity.insert(slot.velocity.end(), carried.begin(), carried.end());
    } else {
        slot.velocity.insert(slot.velocity.end(), from.size(), 0.0F);
    }

    slot.channels.push_back(channel);
    scatterChannel(slot, slot.channels.back());
}

void MotionSet::goOn(Slot& slot, const Channel& previous, Channel channel) {
    for (const auto& [before, now] : {std::pair{&slot.previousStart, &slot.start}, std::pair{&slot.previousValue, &slot.value}, std::pair{&slot.previousVelocity, &slot.velocity}}) {
        const std::span<const float> numbers = std::span<const float>(*before).subspan(previous.first, previous.count);
        now->insert(now->end(), numbers.begin(), numbers.end());
    }

    channel.transition = previous.transition;
    channel.elapsed = previous.elapsed;
    channel.progress = previous.progress;
    slot.channels.push_back(channel);
    scatterChannel(slot, slot.channels.back());
}

void MotionSet::appear(Component& node, const ResolvedStyle& target, bool reduced) {
    Slot& slot = acquire(node);
    slot.appearing = moveStyle(node, slot.edge, target, reduced);
}

ResolvedStyle& MotionSet::getEdgeStyle(Component& node) {
    return acquire(node).edge;
}

// A look that moves stays held as it goes on moving until the node takes its next style, so the frames between the hold and the next style keep their motion.
void MotionSet::holdStyle(Component& node, const ResolvedStyle& onScreen) {
    Slot& slot = acquire(node);
    slot.held = true;
    slot.heldMoving = &onScreen == &slot.shown;
    if (!slot.heldMoving && &onScreen != &slot.from) {
        slot.from = onScreen;
    }
}

const ResolvedStyle* MotionSet::findHeldStyle(const Component& node) const noexcept {
    const Slot* slot = findSlot(node);
    if (slot == nullptr || !slot->held) {
        return nullptr;
    }

    return slot->heldMoving ? &slot->shown : &slot->from;
}

void MotionSet::stopStyle(Component& node) {
    Slot* slot = findSlot(node);
    if (slot == nullptr) {
        return;
    }

    if (node.isListening(Component::Notice::TransitionEnd)) {
        for (const Channel& channel : slot->channels) {
            if (channel.progress.running) {
                ends.push_back(describeEnd(node, channel, true));
            }
        }
    }

    slot->channels.clear();
    slot->styleMoving = false;
    slot->held = false;
    node.shownStyle = nullptr;
    node.markStyleReach(StyleBlock::kReachBox | StyleBlock::kReachText, false);
    if (isResting(*slot)) {
        releaseSlot(*slot);
    }
}

// A slide that starts while another runs starts from where the node draws, and a spring keeps its speed. Reduced motion leaves a decorative slide out and fades an essential one in at its new place.
void MotionSet::moveLayout(Component& node, math::Vec2 offset, math::Vec2 scale, const Transition& transition, bool reduced) {
    Slot* existing = findSlot(node);
    const bool running = existing != nullptr && existing->layout.progress.running;
    const bool moved = offset != math::Vec2{} || scale != math::Vec2{1.0F, 1.0F};
    if (!running && !moved) {
        return;
    }

    const bool leftOut = reduced && transition.category == Transition::Category::Decorative;
    if (moved && (running || leftOut) && node.isListening(Component::Notice::TransitionEnd)) {
        ends.push_back({.node = &node, .property = kLayoutName, .part = {}, .cancelled = running});
    }

    if (leftOut) {
        return;
    }

    Slot& slot = acquire(node);
    LayoutMotion& layout = slot.layout;
    if (reduced) {
        layout.transition = Transition::curve(Transition::kReducedDuration, {});
        layout.start = {0.0F, 0.0F, 1.0F, 1.0F, 0.0F};
        layout.velocity = {};
    } else {
        const math::Vec2 shift = running ? math::Vec2{layout.value[0], layout.value[1]} : math::Vec2{};
        const math::Vec2 shrink = running ? math::Vec2{layout.value[2], layout.value[3]} : math::Vec2{1.0F, 1.0F};
        layout.transition = transition;
        layout.start = {offset.x + shift.x, offset.y + shift.y, scale.x * shrink.x, scale.y * shrink.y, 1.0F};
        if (!running) {
            layout.velocity = {};
        }
    }

    layout.end = {0.0F, 0.0F, 1.0F, 1.0F, 1.0F};
    layout.value = layout.start;
    layout.elapsed = 0.0F;
    layout.progress = {.running = true};
}

void MotionSet::shareFrom(Component& node, const math::Rect2D& source, const math::Rect2D& area, float share) {
    acquire(node).flight = Flight{.source = source, .area = area, .share = share};
}

std::optional<math::Rect2D> MotionSet::findFlightArea(const Component& node) const noexcept {
    const Slot* slot = findSlot(node);
    if (slot == nullptr || !slot->flight) {
        return std::nullopt;
    }

    return slot->flight->area;
}

// Showing a node again and ending its flight gives back its slot once nothing else of it moves.
void MotionSet::setHidden(Component& node, bool hidden) {
    if (!hidden) {
        Slot* slot = findSlot(node);
        if (slot == nullptr) {
            return;
        }

        slot->hidden = false;
        slot->flight.reset();
        if (isResting(*slot)) {
            releaseSlot(*slot);
        }

        return;
    }

    acquire(node).hidden = true;
}

void MotionSet::markDeparting(Component& node) {
    acquire(node).departing = true;
}

bool MotionSet::hasDeparted(const Component& node) const noexcept {
    const Slot* slot = findSlot(node);
    return slot != nullptr && slot->departed;
}

std::set<std::string_view> MotionSet::getDeparting() const {
    std::set<std::string_view> departing;
    for (const std::unique_ptr<Slot>& slot : slots) {
        if (slot->departing) {
            departing.insert(slot->node->getId());
        }
    }

    return departing;
}

void MotionSet::release(Component& node) noexcept {
    std::erase_if(ends, [&node](const End& end) { return end.node == &node; });
    if (Slot* slot = findSlot(node)) {
        releaseSlot(*slot);
    }
}

void MotionSet::advance(Context& context) {
    const float delta = context.getDeltaSeconds();
    bool moving = false;
    for (const std::unique_ptr<Slot>& slot : slots) {
        if (slot->node == nullptr) {
            continue;
        }

        advanceSlot(*slot, std::exchange(slot->appearing, false) ? 0.0F : delta);
        moving = moving || slot->styleMoving || slot->layout.progress.running;
        if (isResting(*slot)) {
            releaseSlot(*slot);
        }
    }

    if (moving) {
        context.requestFrame();
    }
}

// A style that ends its motion draws its resolved style again, whose corners take their exact shapes, while a node that departs keeps the look it disappeared to until it leaves.
void MotionSet::advanceSlot(Slot& slot, float delta) {
    const bool heard = slot.node->isListening(Component::Notice::TransitionEnd);
    if (slot.styleMoving) {
        bool running = false;
        for (Channel& channel : slot.channels) {
            if (!channel.progress.running) {
                continue;
            }

            const std::span<float> value = std::span(slot.value).subspan(channel.first, channel.count);
            const std::span<float> velocity = std::span(slot.velocity).subspan(channel.first, channel.count);
            channel.progress = step(channel.transition, channel.elapsed, std::span(slot.start).subspan(channel.first, channel.count), std::span(slot.end).subspan(channel.first, channel.count), value, velocity, delta);
            scatterChannel(slot, channel);
            markNode(slot, channel);
            running = running || channel.progress.running;
            if (heard && !channel.progress.running) {
                ends.push_back(describeEnd(*slot.node, channel, false));
            }
        }

        if (!running) {
            slot.styleMoving = false;
            slot.node->shownStyle = slot.departing ? &slot.shown : nullptr;
            slot.node->markStyleReach(StyleBlock::kReachBox | StyleBlock::kReachText, false);
        }
    }

    if (slot.layout.progress.running) {
        LayoutMotion& layout = slot.layout;
        layout.progress = step(layout.transition, layout.elapsed, layout.start, layout.end, layout.value, layout.velocity, delta);
        if (heard && !layout.progress.running) {
            ends.push_back({.node = slot.node, .property = kLayoutName, .part = {}});
        }
    }

    if (slot.departureStarted && !slot.styleMoving && !slot.layout.progress.running) {
        slot.departed = true;
    }
}

MotionSet::Progress MotionSet::step(const Transition& transition, float& elapsed, std::span<const float> start, std::span<const float> end, std::span<float> value, std::span<float> velocity, float delta) noexcept {
    const float before = std::max(elapsed - transition.delay, 0.0F);
    elapsed += delta;
    const float active = elapsed - transition.delay;
    if (active < 0.0F) {
        return {.running = true};
    }

    if (transition.timing == Transition::Timing::Curve) {
        return stepCurve(transition, active, start, end, value, velocity, delta);
    }

    return stepSpring(transition, active - before, start, end, value, velocity);
}

// The speed of a curve is measured from frame to frame, so a spring that takes over from it carries on its motion.
MotionSet::Progress MotionSet::stepCurve(const Transition& transition, float active, std::span<const float> start, std::span<const float> end, std::span<float> value, std::span<float> velocity, float delta) noexcept {
    const float time = transition.duration > 0.0F ? std::min(active / transition.duration, 1.0F) : 1.0F;
    const Theme::Bezier& easing = transition.ease;
    const float eased = math::Easing::cubicBezier(time, easing.x1, easing.y1, easing.x2, easing.y2);
    for (std::size_t index = 0; index < value.size(); ++index) {
        const float next = time < 1.0F ? start[index] + (end[index] - start[index]) * eased : end[index];
        velocity[index] = delta > 0.0F ? (next - value[index]) / delta : 0.0F;
        value[index] = next;
    }

    return {.running = time < 1.0F, .switched = time >= 0.5F};
}

// The motion of a damped spring over the time in closed form, so a spring of any stiffness, damping and mass comes to its target at any frame rate. A spring whose damping stops it before it swings back moves by two decays, and one that swings back by a wave that decays.
MotionSet::SpringStep MotionSet::makeSpringStep(const Theme::SpringValues& spring, double time) noexcept {
    constexpr double kCritical = 1e-8;
    const double pull = static_cast<double>(spring.stiffness) / spring.mass;
    const double decay = static_cast<double>(spring.damping) / (2.0 * spring.mass);
    const double swing = pull - decay * decay;
    double kept = std::exp(-decay * time);
    double carried = kept * time;
    if (swing > pull * kCritical) {
        const double speed = std::sqrt(swing);
        carried = kept * std::sin(speed * time) / speed;
        kept *= std::cos(speed * time);
    } else if (swing < -pull * kCritical) {
        const double speed = std::sqrt(-swing);
        const double slow = std::exp(-pull / (decay + speed) * time);
        const double fast = std::exp(-(decay + speed) * time);
        kept = (slow + fast) * 0.5;
        carried = (slow - fast) * 0.5 / speed;
    }

    return {.offsetFromOffset = kept + decay * carried, .offsetFromVelocity = carried, .velocityFromOffset = -pull * carried, .velocityFromVelocity = kept - decay * carried};
}

// The spring pulls each number toward its target by its stiffness, holds it back by its damping and moves it by its mass, and rests once every number is close to its target and almost still. What has no number switches once the numbers covered half of their way.
MotionSet::Progress MotionSet::stepSpring(const Transition& transition, float time, std::span<const float> start, std::span<const float> end, std::span<float> value, std::span<float> velocity) noexcept {
    const SpringStep step = makeSpringStep(transition.spring, time);
    for (std::size_t index = 0; index < value.size(); ++index) {
        const double offset = static_cast<double>(value[index]) - end[index];
        const double speed = velocity[index];
        value[index] = static_cast<float>(end[index] + step.offsetFromOffset * offset + step.offsetFromVelocity * speed);
        velocity[index] = static_cast<float>(step.velocityFromOffset * offset + step.velocityFromVelocity * speed);
    }

    bool resting = true;
    float covered = 0.0F;
    float distance = 0.0F;
    for (std::size_t index = 0; index < value.size(); ++index) {
        const float left = std::abs(end[index] - value[index]);
        resting = resting && left <= kRestDistance && std::abs(velocity[index]) <= kRestSpeed;
        covered += left;
        distance += std::abs(end[index] - start[index]);
    }

    if (resting) {
        std::ranges::copy(end, value.begin());
        std::ranges::fill(velocity, 0.0F);
        return {.running = false, .switched = true};
    }

    return {.running = true, .switched = covered <= distance * 0.5F};
}

void MotionSet::scatterChannel(Slot& slot, const Channel& channel) {
    const std::span<const float> numbers = std::span<const float>(slot.value).subspan(channel.first, channel.count);
    if (channel.styleProperty) {
        const bool color = slot.node->getKindDescriptor().getStyleProperties()[*channel.styleProperty].isColor();
        Interpolation::scatterStyleProperty(numbers, color, slot.shown.getParts()[channel.part].properties[*channel.styleProperty]);
        return;
    }

    const ResolvedStyle::Part& from = slot.from.getParts()[channel.part];
    const ResolvedStyle::Part& to = slot.target.getParts()[channel.part];
    Interpolation::scatter(numbers, from, to, channel.progress.switched, channel.property, slot.shown.getParts()[channel.part]);
}

// A property of the box records the highlight again, the color of the text and a style property of the kind the paint, and a length lays the node out again, unless the node departs and no longer takes room, while the opacity, the tint and the transform apply as the node replays its paint.
void MotionSet::markNode(Slot& slot, const Channel& channel) {
    if (channel.styleProperty) {
        slot.node->markStyleReach(StyleBlock::kReachPaint, false);
        return;
    }

    switch (channel.property) {
    case Transition::Property::Background:
    case Transition::Property::Border:
    case Transition::Property::Radius:
    case Transition::Property::Shadows:
    case Transition::Property::Outline:
        slot.node->markStyleReach(StyleBlock::kReachBox, false);
        break;
    case Transition::Property::Color:
        slot.node->markStyleReach(StyleBlock::kReachText, false);
        break;
    case Transition::Property::Padding:
    case Transition::Property::Margin:
    case Transition::Property::Width:
    case Transition::Property::Height:
        if (!slot.departing) {
            slot.node->markStyleReach(StyleBlock::kReachLayout, false);
        }
        break;
    case Transition::Property::Opacity:
    case Transition::Property::Tint:
    case Transition::Property::Transform:
        break;
    }
}

MotionSet::Visual MotionSet::getVisual(const Component& node) const noexcept {
    const Slot* slot = findSlot(node);
    if (slot == nullptr) {
        return {};
    }

    const LayoutMotion& layout = slot->layout;
    Visual visual{.shift = {layout.value[0], layout.value[1]}, .scale = {layout.value[2], layout.value[3]}, .opacity = slot->hidden ? 0.0F : layout.value[4]};
    if (!slot->flight) {
        return visual;
    }

    // A shared element flies from the rectangle of its source to the place it takes once its screen rests in the area of its stack, which it reaches at a share of 1, whatever moves its screen meanwhile.
    const Flight& flight = *slot->flight;
    const math::Rect2D& own = node.drawnBounds;
    const math::Rect2D destination = own.translated(flight.area.getMin() - drawnArea.getMin());
    const math::Rect2D& source = flight.source;
    const math::Vec2 size = source.getSize() + (destination.getSize() - source.getSize()) * flight.share;
    const math::Vec2 center = source.getCenter() + (destination.getCenter() - source.getCenter()) * flight.share;
    visual.shift = visual.shift + (center - own.getCenter());
    if (own.width > 0.0F && own.height > 0.0F) {
        visual.scale = visual.scale * math::Vec2{size.x / own.width, size.y / own.height};
    }

    return visual;
}

std::size_t MotionSet::getRunningCount() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(slots, [](const std::unique_ptr<Slot>& slot) { return slot->node != nullptr && (slot->styleMoving || slot->layout.progress.running); }));
}

MotionSet::Slot& MotionSet::acquire(Component& node) {
    if (Slot* found = findSlot(node)) {
        return *found;
    }

    // The free list holds room for every slot, so giving a slot back never allocates.
    if (freeSlots.empty()) {
        freeSlots.reserve(slots.size() + 1);
        freeSlots.push_back(static_cast<std::uint32_t>(slots.size()));
        slots.push_back(std::make_unique<Slot>());
    }

    const std::uint32_t index = freeSlots.back();
    freeSlots.pop_back();
    Slot& slot = *slots[index];
    slot.node = &node;
    node.motionSlot = index;
    return slot;
}

void MotionSet::collectMoving(const Component& node, std::vector<Moving>& out) const {
    const Slot* slot = findSlot(node);
    if (slot == nullptr || !slot->styleMoving) {
        return;
    }

    for (const Channel& channel : slot->channels) {
        if (channel.progress.running) {
            const std::optional<std::size_t> styleProperty = channel.styleProperty ? std::optional<std::size_t>(*channel.styleProperty) : std::nullopt;
            out.push_back({.part = channel.part, .property = channel.property, .styleProperty = styleProperty, .transition = channel.transition, .elapsed = channel.elapsed});
        }
    }
}

MotionSet::Slot* MotionSet::findSlot(const Component& node) const noexcept {
    return node.motionSlot != kNoSlot ? slots[node.motionSlot].get() : nullptr;
}

bool MotionSet::isResting(const Slot& slot) noexcept {
    return !slot.styleMoving && !slot.layout.progress.running && !slot.held && !slot.hidden && !slot.flight && !slot.departing;
}

// A slot keeps the storage of its lists and styles for the next node that moves.
void MotionSet::releaseSlot(Slot& slot) noexcept {
    if (slot.node == nullptr) {
        return;
    }

    const std::uint32_t index = slot.node->motionSlot;
    slot.node->motionSlot = kNoSlot;
    slot.node->shownStyle = nullptr;
    slot.node = nullptr;
    slot.channels.clear();
    slot.layout = {};
    slot.flight.reset();
    slot.styleMoving = false;
    slot.appearing = false;
    slot.held = false;
    slot.hidden = false;
    slot.departing = false;
    slot.departureStarted = false;
    slot.departed = false;
    freeSlots.push_back(index);
}

} // namespace haylen::ui
