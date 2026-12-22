#include "ui/BuiltInPresentationStyle.hpp"

#include <algorithm>
#include <string>

namespace haylen::ui {

// A dialog and a popover fade in briefly, a drawer slides in and the others rise from the bottom. Only a sheet may leave the input of the app under it, and only a popover points at an anchor.
PresentationStyle::Traits BuiltInPresentationStyle::getTraits() const {
    switch (kind) {
    case Kind::Dialog:
    case Kind::Popover:
        return {.transition = {.effect = std::string(NavigationTransition::kFade), .duration = Presentation::kDialogDuration}, .anchored = kind == Kind::Popover};
    case Kind::Drawer:
        return {.transition = {.effect = std::string(NavigationTransition::kSlide)}};
    case Kind::Sheet:
        return {.modeless = true};
    case Kind::FullScreen:
        break;
    }

    return {};
}

std::string BuiltInPresentationStyle::adapt(const Presentation&, const Frame& frame) const {
    if (kind == Kind::Popover && frame.compact) {
        return std::string(core::EnumNames<Kind>::name(Kind::Sheet));
    }

    return {};
}

// A cover fills the screen with the background color of the theme and lays its screen out in the safe area, and a dialog lays its screen out in the safe area over the dimmed screen and draws no surface, since its screen draws its own card.
PresentationStyle::Layout BuiltInPresentationStyle::layout(const Presentation& presentation, const Frame& frame) const {
    switch (kind) {
    case Kind::FullScreen:
        return {.area = frame.safe, .surface = frame.display, .backdrop = false, .background = true};
    case Kind::Dialog:
        return {.area = frame.safe};
    case Kind::Drawer:
        return getDrawerLayout(presentation, frame);
    case Kind::Popover:
        return getPopoverLayout(presentation, frame);
    case Kind::Sheet:
        break;
    }

    return getSheetLayout(presentation, frame);
}

// A sheet rests at its detent, grows and shrinks as a drag moves it between detents, stretches a little past its highest detent, and moves down whole below its lowest one. A form sheet on a wide screen floats as a card in the middle that a drag moves down whole, and since it rests at no detent it shows no grabber.
PresentationStyle::Layout BuiltInPresentationStyle::getSheetLayout(const Presentation& presentation, const Frame& frame) {
    const Presentation::Options& options = presentation.getOptions();
    const float radius = frame.radius;
    Layout layout;
    if (options.size == Presentation::Size::Form && !frame.compact) {
        const float width = std::min(options.maxWidth, frame.safe.width - Presentation::kSheetMargin * 2.0F);
        const float height = std::min(getCardHeight(options, frame), frame.safe.height - Presentation::kSheetMargin * 2.0F);
        const float moved = frame.offset >= 0.0F ? frame.offset : frame.offset * Presentation::kStretch;
        const math::Rect2D card{frame.safe.getCenter().x - width * 0.5F, frame.safe.getCenter().y - height * 0.5F + moved, width, height};
        layout.surface = card;
        layout.area = card;
        layout.radii = {radius, radius, radius, radius};
        layout.shadow = true;
        layout.drag = Drag::Down;
        return layout;
    }

    const float band = presentation.hasGrabber() ? Presentation::kGrabberBand : 0.0F;
    const float resized = std::min(frame.top, frame.lowest);
    const float shift = frame.top - resized;
    float left = frame.display.x;
    float width = frame.display.width;
    float areaLeft = frame.safe.x;
    float areaWidth = frame.safe.width;
    if (!frame.compact) {
        width = std::min(Presentation::kPageWidth, frame.safe.width - Presentation::kSheetMargin * 2.0F);
        left = frame.safe.getCenter().x - width * 0.5F;
        areaLeft = left;
        areaWidth = width;
    }

    layout.surface = {left, resized + shift, width, frame.display.getBottom() - resized};
    layout.area = {areaLeft, resized + band + shift, areaWidth, std::max(0.0F, frame.safe.getBottom() - resized - band)};
    layout.radii = {radius, radius, 0.0F, 0.0F};
    layout.grabber = band > 0.0F ? math::Rect2D::fromCenter({left + width * 0.5F, layout.surface.y + band * 0.5F}, Presentation::kGrabberSize) : math::Rect2D{};
    layout.drag = Drag::Detents;

    // The GUIs behind a modal sheet shrink as it nears the top of the screen, from half the screen up.
    const float half = frame.display.getBottom() - frame.display.height * 0.5F;
    const float largeTop = frame.safe.y + Presentation::kSheetTop;
    if (frame.compact && options.modal && half > largeTop) {
        const float near = std::clamp((half - frame.top) / (half - largeTop), 0.0F, 1.0F);
        layout.behindScale = 1.0F - (1.0F - Presentation::kBehindScale) * near;
    }

    return layout;
}

// A card is as tall as its tallest detent when every detent is the height its screen measures or a height of its own, such as a picker, and otherwise as tall as a form sheet grows.
float BuiltInPresentationStyle::getCardHeight(const Presentation::Options& options, const Frame& frame) {
    float tallest = 0.0F;
    for (const Presentation::Detent& entry : options.detents) {
        switch (entry.kind) {
        case Presentation::Detent::Kind::Fit:
            tallest = std::max(tallest, frame.contentHeight);
            break;
        case Presentation::Detent::Kind::Height:
            tallest = std::max(tallest, entry.height);
            break;
        case Presentation::Detent::Kind::Medium:
        case Presentation::Detent::Kind::Large:
            return options.maxHeight;
        }
    }

    return std::min(tallest, options.maxHeight);
}

// A drawer covers the whole height at the start edge, as wide as its width within most of the screen, rounds its end corners, and a drag toward the start moves it out.
PresentationStyle::Layout BuiltInPresentationStyle::getDrawerLayout(const Presentation& presentation, const Frame& frame) {
    const float width = std::min(presentation.getOptions().width.value_or(Presentation::kDrawerWidth), frame.display.width * 0.85F);
    const float moved = std::max(0.0F, frame.offset);
    const float radius = frame.radius;
    Layout layout{.drag = Drag::Start};
    if (frame.rightToLeft) {
        const float left = frame.display.getRight() - width + moved;
        const float inset = frame.display.getRight() - frame.safe.getRight();
        layout.surface = {left, frame.display.y, width, frame.display.height};
        layout.area = {left, frame.safe.y, std::max(0.0F, width - inset), frame.safe.height};
        layout.radii = {radius, 0.0F, 0.0F, radius};
        return layout;
    }

    const float left = frame.display.x - moved;
    const float inset = frame.safe.x - frame.display.x;
    layout.surface = {left, frame.display.y, width, frame.display.height};
    layout.area = {left + inset, frame.safe.y, std::max(0.0F, width - inset), frame.safe.height};
    layout.radii = {0.0F, radius, radius, 0.0F};
    return layout;
}

// A popover sits under its anchor when its screen fits there or there is more room below than above, and over it otherwise, within the safe area, with its arrow at the middle of the anchor as far as its rounded corners allow. It floats with the shadow of the theme and dims nothing under it. A popover whose anchor did not draw floats in the middle.
PresentationStyle::Layout BuiltInPresentationStyle::getPopoverLayout(const Presentation& presentation, const Frame& frame) {
    const float width = std::min(presentation.getOptions().width.value_or(Presentation::kPopoverWidth), frame.safe.width - Presentation::kSheetMargin * 2.0F);
    const float radius = frame.radius;
    Layout layout{.radii = {radius, radius, radius, radius}, .backdrop = false, .shadow = true};
    if (!frame.anchor) {
        const float height = std::min(frame.contentHeight, frame.safe.height - Presentation::kSheetMargin * 2.0F);
        layout.surface = math::Rect2D::fromCenter(frame.safe.getCenter(), {width, height});
        layout.area = layout.surface;
        return layout;
    }

    const math::Rect2D& anchor = *frame.anchor;
    const float arrow = Presentation::kArrowSize;
    const float margin = Presentation::kSheetMargin;
    const float below = frame.safe.getBottom() - anchor.getBottom() - arrow - margin;
    const float above = anchor.y - frame.safe.y - arrow - margin;
    const bool under = frame.contentHeight <= below || below >= above;
    const float height = std::max(0.0F, std::min(frame.contentHeight, under ? below : above));
    const float left = std::clamp(anchor.getCenter().x - width * 0.5F, frame.safe.x + margin, std::max(frame.safe.x + margin, frame.safe.getRight() - margin - width));
    const float top = under ? anchor.getBottom() + arrow : anchor.y - arrow - height;
    layout.surface = {left, top, width, height};
    layout.area = layout.surface;
    const float tipX = std::clamp(anchor.getCenter().x, left + radius + arrow, std::max(left + radius + arrow, left + width - radius - arrow));
    layout.arrow = math::Vec2{tipX, under ? anchor.getBottom() : anchor.y};
    layout.arrowUp = under;
    return layout;
}

} // namespace haylen::ui
