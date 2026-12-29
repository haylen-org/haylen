#include "haylen/ui/Presentation.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Screen.hpp"

namespace haylen::ui {

Presentation::Presentation(Navigation& owner, std::shared_ptr<Screen> presented, Options settings) : navigation(owner), screen(std::move(presented)), options(std::move(settings)) {
    if (!screen) {
        throw std::invalid_argument("A presentation needs a screen.");
    }

    if (screen->getStack() || screen->getPresentation()) {
        throw std::invalid_argument("The screen already shows in a navigation stack or in a presentation.");
    }

    if (!isMeasured(options.maxWidth) || !isMeasured(options.maxHeight) || (options.width && !isMeasured(*options.width))) {
        throw std::invalid_argument("The widths and heights of a presentation must be finite and positive.");
    }

    if (options.blur && !(*options.blur >= 0.0F && std::isfinite(*options.blur))) {
        throw std::invalid_argument("The blur behind a presentation must be zero or more.");
    }

    if (options.opacity && !(*options.opacity >= 0.0F && *options.opacity <= 1.0F)) {
        throw std::invalid_argument("The opacity of the surface of a presentation must be from 0 to 1.");
    }

    if (options.detents.empty()) {
        throw std::invalid_argument("A sheet needs at least one detent.");
    }

    if (options.detent >= options.detents.size()) {
        throw std::invalid_argument("The detent a sheet opens at must be one of its detents.");
    }

    if (std::ranges::any_of(options.detents, [](const Detent& entry) { return entry.kind == Detent::Kind::Height && !isMeasured(entry.height); })) {
        throw std::invalid_argument("The height of a detent must be finite and positive.");
    }

    style = navigation.getPresentationStyles().get(options.style);
    const PresentationStyle::Traits traits = style.entry->getTraits();
    if (!options.modal && !traits.modeless) {
        throw std::invalid_argument(std::format("A presentation of the style \"{}\" takes the input and the focus of everything under it, so only a style that leaves them, such as a sheet, can be not modal.", options.style));
    }

    if (traits.anchored && !options.anchor) {
        throw std::invalid_argument(std::format("A presentation of the style \"{}\" needs the node it points at as its anchor.", options.style));
    }

    detent = options.detent;
    restedDetent = detent;
    transition = options.transition.value_or(traits.transition);
    effect = navigation.getEffects().get(transition.effect);
}

Presentation::~Presentation() = default;

bool Presentation::isMeasured(float value) noexcept {
    return value > 0.0F && std::isfinite(value);
}

void Presentation::open() {
    navigation.place(*screen, shared_from_this());
    navigation.beginAppear(*screen);
    if (phase == Phase::Arriving && transition.isInstant()) {
        finishArriving();
    }
}

void Presentation::dismiss(core::Json value, const std::optional<NavigationTransition>& leaving) {
    leave(Reason::Dismissed, std::move(value), leaving);
}

// The hook that tells the screen it appeared may dismiss the presentation itself, and then that dismissal stands.
void Presentation::leave(Reason why, core::Json value, const std::optional<NavigationTransition>& leaving) {
    if (isDismissed()) {
        return;
    }

    // A dismissal names its effect before anything changes, so an effect that no one added leaves the presentation as it was.
    NavigationEffects::Played leavingEffect = leaving ? navigation.getEffects().get(leaving->effect) : NavigationEffects::Played{};
    const std::shared_ptr<Presentation> self = shared_from_this();
    if (phase == Phase::Arriving) {
        departure = getDistance();
        finishArriving();
    }

    if (isDismissed()) {
        return;
    }

    phase = Phase::Leaving;
    elapsed = 0.0F;
    moving = false;
    dragging = false;
    reason = why;
    result = std::move(value);
    if (leaving) {
        transition = *leaving;
        effect = std::move(leavingEffect);
    }

    // A presentation that had not arrived yet leaves from where it shows, in the share of the time that its way takes, so one that never showed leaves unseen.
    transition.duration *= 1.0F - departure;
    navigation.beginDisappear(*screen);
    if (phase == Phase::Leaving && transition.isInstant()) {
        finishLeaving();
    }
}

// The surface glides from where it shows to the new detent, so a sheet never jumps.
void Presentation::setDetent(std::size_t index) {
    if (index >= options.detents.size()) {
        throw std::invalid_argument("A sheet has no detent at that place in its list.");
    }

    if (index == detent) {
        return;
    }

    if (lastFrame) {
        const PresentationStyle::Layout shown = getLayout(*lastFrame);
        if (shown.drag == PresentationStyle::Drag::Detents) {
            offset = shown.surface.y - getDetentTop(*lastFrame, index);
        }
    }

    detent = index;
}

// A presentation whose style left leaves at once, since nothing lays it out any longer.
void Presentation::advance(float deltaSeconds) {
    if (style.get() == nullptr && phase != Phase::Gone) {
        reason = reason.value_or(Reason::Owner);
        finishLeaving();
        return;
    }

    if (!dragging && phase != Phase::Leaving) {
        glide(deltaSeconds);
    }

    // A sheet tells of its new detent once its glide rests there.
    if (!dragging && offset == 0.0F && speed == 0.0F && detent != restedDetent && phase != Phase::Leaving) {
        restedDetent = detent;
        detentChanged.emit(*this);
    }

    if (phase != Phase::Arriving && phase != Phase::Leaving) {
        return;
    }

    // It arrives once its screen laid out with every picture it shows, so nothing pops in as it rises, or once it waited the longest a change waits.
    // The first step of a move only starts it, since its time went to the frame that built the screen or asked for the dismissal.
    if (moving) {
        elapsed += deltaSeconds;
    } else {
        moving = phase == Phase::Leaving || navigation.isReady(*screen) || waited >= Navigation::kReadyWait;
        waited += deltaSeconds;
        if (!moving) {
            return;
        }
    }

    // A presentation whose effect left ends its move at once, since nothing poses it any longer.
    if (elapsed < transition.duration && effect.get() != nullptr) {
        return;
    }

    if (phase == Phase::Arriving) {
        finishArriving();
        return;
    }

    finishLeaving();
}

// A spring at its critical damping in closed form, so the glide goes the same way at any frame rate.
void Presentation::glide(float seconds) {
    if (offset == 0.0F && speed == 0.0F) {
        return;
    }

    const float pull = speed + kGlideRate * offset;
    const float kept = std::exp(-kGlideRate * seconds);
    offset = (offset + pull * seconds) * kept;
    speed = (speed - kGlideRate * pull * seconds) * kept;
    if (std::fabs(offset) < kRestDistance && std::fabs(speed) < kRestDistance * kGlideRate) {
        offset = 0.0F;
        speed = 0.0F;
    }
}

bool Presentation::isMoving() const noexcept {
    return phase == Phase::Arriving || phase == Phase::Leaving || (!dragging && (offset != 0.0F || speed != 0.0F || detent != restedDetent));
}

void Presentation::finishArriving() {
    phase = Phase::Shown;
    if (screen->getState() == Screen::State::Appearing) {
        navigation.endAppear(*screen);
    }
}

// The presentation leaves the navigation before its signal, so a handler that presents again finds this one gone, and it lets go of its handlers once they heard it.
void Presentation::finishLeaving() {
    phase = Phase::Gone;
    const std::shared_ptr<Presentation> self = shared_from_this();
    navigation.hideAtOnce(*screen);
    navigation.removeScreen(*screen);
    navigation.forget(*this);
    dismissed.emit(*self);
    dismissed.clear();
    detentChanged.clear();
}

float Presentation::getDistance() const {
    const float linear = transition.duration > 0.0F ? std::clamp(elapsed / transition.duration, 0.0F, 1.0F) : 1.0F;
    switch (phase) {
    case Phase::Arriving:
        return 1.0F - transition.ease.apply(linear);
    case Phase::Shown:
        return 0.0F;
    case Phase::Leaving:
        return departure + (1.0F - departure) * transition.ease.apply(linear);
    case Phase::Gone:
        return 1.0F;
    }

    return 1.0F;
}

bool Presentation::canLowerDetent() const {
    return detent > 0 && lastFrame && getLayout(*lastFrame).drag == PresentationStyle::Drag::Detents;
}

// A detent rests the top of the surface: at the top of the safe area for the large one, at half the screen for the medium one, and above the bottom of the safe area by the height of the screen, or the height of the detent, plus the band of the grabber.
float Presentation::getDetentTop(const PresentationStyle::Frame& frame, std::size_t index) const {
    const float largeTop = frame.safe.y + kSheetTop;
    const float band = hasGrabber() ? kGrabberBand : 0.0F;
    const Detent& entry = options.detents[index];
    float top = largeTop;
    switch (entry.kind) {
    case Detent::Kind::Large:
        break;
    case Detent::Kind::Medium:
        top = frame.display.getBottom() - frame.display.height * 0.5F;
        break;
    case Detent::Kind::Fit:
        top = frame.safe.getBottom() - frame.contentHeight - band;
        break;
    case Detent::Kind::Height:
        top = frame.safe.getBottom() - entry.height - band;
        break;
    }

    return std::clamp(top, largeTop, std::max(largeTop, frame.safe.getBottom() - band));
}

// The top of the surface follows the detent it rests at and the move of a drag or a glide, and stretches a little past the highest detent.
PresentationStyle::Frame Presentation::complete(const PresentationStyle::Frame& frame) const {
    PresentationStyle::Frame completed = frame;
    completed.compact = PresentationStyle::isCompact(frame);
    completed.offset = offset;
    completed.highest = frame.display.getBottom();
    completed.lowest = frame.display.y;
    for (std::size_t index = 0; index < options.detents.size(); ++index) {
        const float top = getDetentTop(frame, index);
        completed.highest = std::min(completed.highest, top);
        completed.lowest = std::max(completed.lowest, top);
    }

    completed.top = getDetentTop(frame, detent) + offset;
    if (completed.top < completed.highest) {
        completed.top = completed.highest - (completed.highest - completed.top) * kStretch;
    }

    return completed;
}

const PresentationStyle& Presentation::getShownStyle(const PresentationStyle::Frame& frame) const {
    const PresentationStyle& own = *style.get();
    const std::string adapted = own.adapt(*this, frame);
    if (adapted.empty()) {
        return own;
    }

    const PresentationStyle* shown = navigation.getPresentationStyles().find(adapted);
    if (shown == nullptr) {
        throw std::invalid_argument(std::format("The presentation style \"{}\" becomes the style \"{}\" on this screen, which no one added.", options.style, adapted));
    }

    return *shown;
}

PresentationStyle::Layout Presentation::getLayout(const PresentationStyle::Frame& frame) const {
    if (style.get() == nullptr) {
        return {.backdrop = false};
    }

    const PresentationStyle::Frame completed = complete(frame);
    return getShownStyle(completed).layout(*this, completed);
}

float Presentation::getAreaWidth(const PresentationStyle::Frame& frame) const {
    return getLayout(frame).area.width;
}

std::optional<float> Presentation::getRoomAbove() const {
    if (!options.contentDrags || phase != Phase::Shown || !lastFrame || (options.detents.size() < 2 && !options.dismissible)) {
        return std::nullopt;
    }

    const PresentationStyle::Frame completed = complete(*lastFrame);
    switch (getShownStyle(completed).layout(*this, completed).drag) {
    case PresentationStyle::Drag::Detents:
        return std::max(0.0F, completed.top - completed.highest);
    case PresentationStyle::Drag::Down:
        return std::max(0.0F, offset);
    case PresentationStyle::Drag::None:
    case PresentationStyle::Drag::Start:
        break;
    }

    return std::nullopt;
}

void Presentation::drag(float distance) {
    dragging = true;
    offset = distance;
    speed = 0.0F;
}

// A sheet heads to the detent nearest to where its speed would carry it, and past half the room under its lowest detent it leaves. A card and a drawer leave once dragged a third of their length or flung, and glide back otherwise. The glide goes on with the speed of the finger.
void Presentation::release(float velocity) {
    dragging = false;
    speed = velocity;
    if (!lastFrame) {
        return;
    }

    const PresentationStyle::Frame& frame = *lastFrame;
    const PresentationStyle::Layout layout = getLayout(frame);
    const bool flung = velocity * frame.pointsPerUnit > kFlingSpeed;
    if (layout.drag == PresentationStyle::Drag::None) {
        return;
    }

    if (layout.drag != PresentationStyle::Drag::Detents) {
        const float length = layout.drag == PresentationStyle::Drag::Start ? layout.surface.width : layout.surface.height;
        if (offset > length / 3.0F || (flung && offset > 0.0F)) {
            static_cast<void>(dismissByPerson());
        }

        return;
    }

    // The sheet heads where its speed carries it, and the detent nearest to that place takes it.
    const float top = layout.surface.y;
    const float heading = top + speed * kCarrySeconds;
    std::size_t nearest = detent;
    std::size_t lowest = 0;
    float closest = -1.0F;
    for (std::size_t index = 0; index < options.detents.size(); ++index) {
        const float rest = getDetentTop(frame, index);
        if (rest > getDetentTop(frame, lowest)) {
            lowest = index;
        }

        if (closest < 0.0F || std::fabs(rest - heading) < closest) {
            closest = std::fabs(rest - heading);
            nearest = index;
        }
    }

    // Past half the room under the lowest detent, or flung down below it, the sheet leaves, unless its screen keeps it, and then it rests at its lowest detent.
    const float lowestTop = getDetentTop(frame, lowest);
    const bool leaving = heading > lowestTop + (frame.display.getBottom() - lowestTop) * 0.5F || (flung && top > lowestTop);
    if (leaving && (dismissByPerson() || isDismissed())) {
        return;
    }

    if (leaving) {
        nearest = lowest;
    }

    offset = top - getDetentTop(frame, nearest);
    detent = nearest;
}

bool Presentation::dismissByPerson() {
    if (!options.dismissible || isDismissed()) {
        return false;
    }

    if (navigation.askBack(*screen)) {
        return false;
    }

    leave(Reason::Person, nullptr, std::nullopt);
    return true;
}

} // namespace haylen::ui
