#include "ui/components/media/VideoView.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/media/MediaControls.hpp"

namespace haylen::ui {

void VideoView::describe(KindBuilder<VideoView>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const Invalidation shown = Invalidation::kPaint | Invalidation::kAccessibility;
    builder.name("VideoView");
    builder.event<Toggled>();
    builder.event<Sought>();
    builder.event<Failed>();
    builder.property<&VideoView::video>("video", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&VideoView::bus>("bus", {.flags = inspected});
    builder.property<&VideoView::playing>("playing", {.invalidation = shown, .flags = inspected, .player = true});
    builder.property<&VideoView::time>("time", {.invalidation = shown, .minimum = 0.0, .unit = "seconds", .flags = inspected, .player = true});
    builder.property<&VideoView::loop>("loop", {.flags = inspected});
    builder.property<&VideoView::muted>("muted", {.flags = inspected});
    builder.property<&VideoView::volume>("volume", {.minimum = 0.0, .flags = {.animate = true, .inspect = true}});
    builder.property<&VideoView::controls>("controls", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choice<&VideoView::fit>("fit", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&VideoView::text>("text", {.invalidation = Invalidation::kAccessibility});
}

// Without a size of its own, the view takes the size of the video in pixels once it is ready.
math::Vec2 VideoView::measureContent(LayoutContext&, const Constraints&) {
    return natural;
}

// A video that fails stops playing and shows its reason, which the view reports once, and a press on the picture or the button plays and pauses it.
void VideoView::render(Context& context, const math::Rect2D& bounds) {
    followFile(context);
    if (!playback) {
        return;
    }

    if (playback->getState() == graphics::Video::State::Failed && failure.empty()) {
        failure = playback->getFailure()->message;
        playing = false;
        invalidatePaint();
        context.emit(*this, Failed{.path = video, .code = playback->getFailure()->code, .message = failure});
    }

    duration = playback->getDuration();
    const math::Vec2 size{static_cast<float>(playback->getWidth()), static_cast<float>(playback->getHeight())};
    if (size != natural) {
        natural = size;
        invalidateLayout();
        invalidatePaint();
    }

    if (!loadTold && playback->getState() == graphics::Video::State::Ready && isListening(Notice::Load)) {
        loadTold = true;
        context.emit(*this, Loaded{.path = video, .width = size.x, .height = size.y});
    }

    const graphics::Texture& texture = playback->getTexture();
    if (!(texture == picture)) {
        picture = texture;
        invalidatePaint();
    }

    const Parts parts = getParts(context, bounds);
    const Widgets::Interaction screen = Widgets::interact(context, parts.screen, 0.0F, "##screen", !controls);
    Widgets::Interaction button{};
    if (controls) {
        button = Widgets::interact(context, parts.button, parts.button.height * 0.5F, "##play");
    }

    if (button.state != buttonState) {
        buttonState = button.state;
        invalidateHighlight();
    }

    if (screen.clicked || button.clicked) {
        toggle(context);
    }

    const bool seeking = controls && followSeek(context, parts);
    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        seekTo(context, time + duration * kKeyShare * static_cast<double>(Widgets::getStep(context, *direction)));
    }

    if (takeFocusRequest()) {
        const Widgets::Interaction& focused = controls ? button : screen;
        Widgets::focusItem(context, focused.id, focused.bounds);
    }

    followVideo(context, seeking);
}

// A change of the file lets go of the video of the file before it, and the new one opens playing when the view plays, so a view that the app mounts with `playing` starts as soon as its video is ready.
void VideoView::followFile(Context& context) {
    if (video == opened) {
        return;
    }

    closeVideo(context);
    opened = video;
    failure.clear();
    loadTold = false;
    natural = {};
    picture = {};
    duration = 0.0;
    heard = 0.0;
    invalidateLayout();
    invalidatePaint();
    if (video.empty()) {
        return;
    }

    const graphics::Video::Options options{.bus = bus, .volume = static_cast<float>(volume), .muted = muted, .loop = loop, .autoplay = playing};
    playback = context.openVideo(video, options, getLifetime());
    running = playing;
}

void VideoView::closeVideo(Context& context) {
    if (playback) {
        context.closeVideo(*playback);
        playback.reset();
    }
}

VideoView::Parts VideoView::getParts(const Context& context, const math::Rect2D& bounds) const {
    Parts parts;
    parts.picture = bounds;
    if (natural.x > 0.0F && natural.y > 0.0F) {
        const float across = bounds.width / natural.x;
        const float down = bounds.height / natural.y;
        const float scale = fit == Fit::Contain ? std::min(across, down) : std::max(across, down);
        const math::Vec2 shown = natural * scale;
        parts.picture = {bounds.getCenter().x - shown.x * 0.5F, bounds.getCenter().y - shown.y * 0.5F, shown.x, shown.y};
    }

    const float barHeight = controls ? std::min(context.getMetric(Theme::Metric::ControlHeight), bounds.height) : 0.0F;
    parts.bar = {bounds.x, bounds.getBottom() - barHeight, bounds.width, barHeight};
    parts.screen = {bounds.x, bounds.y, bounds.width, bounds.height - barHeight};

    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float inset = spacing * 0.5F;
    const float side = std::max(0.0F, barHeight - inset * 2.0F);
    const math::Rect2D button{parts.bar.x + inset, parts.bar.y + inset, side, side};
    const float trackStart = button.getRight() + spacing;
    const math::Rect2D track{trackStart, parts.bar.y, std::max(0.0F, parts.bar.getRight() - spacing - trackStart), barHeight};
    parts.button = context.mirror(button, parts.bar);
    parts.track = context.mirror(track, parts.bar);
    return parts;
}

double VideoView::getShare() const noexcept {
    return duration > 0.0 ? std::clamp(time / duration, 0.0, 1.0) : 0.0;
}

// A press on the track moves the playhead under it and holds the pointer while it drags, as the track of a slider does.
bool VideoView::followSeek(Context& context, const Parts& parts) {
    const ItemStack::Id seekId = context.getId("##seek");
    context.addPointerPart(parts.track, seekId, true);
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (!press || press->part != seekId || !press->isHeld() || context.isDisabled() || duration <= 0.0) {
        return false;
    }

    seekTo(context, MediaControls::toShare(context, parts.track, press->position.x) * duration);
    return true;
}

void VideoView::seekTo(Context& context, double value) {
    const double clamped = std::clamp(value, 0.0, duration);
    if (clamped == time) {
        return;
    }

    time = clamped;
    invalidateHighlight();
    context.emit(*this, Sought{.time = time});
}

void VideoView::toggle(Context& context) {
    if (!playback || !failure.empty()) {
        return;
    }

    playing = !playing;
    invalidateHighlight();
    context.playSound(Theme::Sound::Toggle);
    context.emit(*this, Toggled{.playing = playing});
}

// A video that played to its end leaves the view paused on its last frame, and the next play starts it again from the start. The playhead follows the video only in frames without a move or a held seek, so the person keeps it where they put it.
void VideoView::followVideo(Context& context, bool seeking) {
    if (!playback || !failure.empty() || playback->getState() != graphics::Video::State::Ready) {
        return;
    }

    if (playing && running && playback->isCompleted() && !loop) {
        playing = false;
        time = playback->getTime();
        heard = time;
        invalidateHighlight();
        context.emit(*this, Toggled{.playing = false});
    }

    time = std::clamp(time, 0.0, duration);
    const bool moved = time != heard;
    if (moved) {
        playback->setTime(time);
    }

    if (playing != playback->isPlaying()) {
        if (playing) {
            playback->play();
        } else {
            playback->pause();
        }
    }

    if (playback->isLooping() != loop) {
        playback->setLoop(loop);
    }

    if (playback->isMuted() != muted) {
        playback->setMuted(muted);
    }

    if (playback->getVolume() != static_cast<float>(volume)) {
        playback->setVolume(static_cast<float>(volume));
    }

    if (playing && !moved && !seeking) {
        const double played = playback->getTime();
        if (played != time) {
            time = played;
            invalidateHighlight();
        }
    }

    if (playing) {
        context.requestFrame();
    }

    heard = time;
    running = playing;
}

// A view that no longer draws pauses its video where it was, so a hidden view never plays on.
void VideoView::drawingStopped(Context& context) {
    if (playback && playing) {
        playing = false;
        running = false;
        playback->pause();
        context.emit(*this, Toggled{.playing = false});
    }
}

bool VideoView::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Slider;
    element.label.assign(context.getText(text));
    MediaControls::appendProgress(element.value, time, duration);
    element.actions = platform::AccessibilityElement::Activate | platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement;
    return true;
}

// The picture draws over black within the view once the video told its size, a video that failed shows its reason instead, and the bar of controls lies over the bottom of the picture behind a dark band.
void VideoView::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const Parts parts = getParts(context, bounds);
    painter.pushClip(bounds);
    painter.drawShape({.bounds = bounds, .color = math::Color::black()});
    if (!failure.empty()) {
        const float margin = context.getMetric(Theme::Metric::ItemSpacing);
        const math::Rect2D area{bounds.x + margin, bounds.y + margin, std::max(0.0F, bounds.width - margin * 2.0F), std::max(0.0F, parts.screen.height - margin * 2.0F)};
        Typography::drawParagraph(painter, context, Theme::Font::Body, area, math::Color::white(), failure, Alignment::Center);
    } else if (picture.isValid() && natural.x > 0.0F && natural.y > 0.0F) {
        painter.drawImage(picture, parts.picture);
    }

    if (controls) {
        painter.drawShape({.bounds = parts.bar, .color = math::Color(0.0F, 0.0F, 0.0F, 0.5F)});
        const math::Rect2D groove{parts.track.x, parts.track.getCenter().y - kTrackHeight * 0.5F, parts.track.width, kTrackHeight};
        const float round = kTrackHeight * 0.5F;
        painter.drawShape({.bounds = groove, .radii = {round, round, round, round}, .color = math::Color(1.0F, 1.0F, 1.0F, 0.35F)});
    }

    painter.popClip();
}

// The part of the track that played, its knob and the button move with the playback, so they draw in the highlight.
void VideoView::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (!controls) {
        return;
    }

    Context& context = paintContext.getContext();
    const Parts parts = getParts(context, paintContext.getContent());
    const float playhead = MediaControls::toPoint(context, parts.track, getShare());
    const float start = context.isRightToLeft() ? playhead : parts.track.x;
    const float end = context.isRightToLeft() ? parts.track.getRight() : playhead;
    const float round = kTrackHeight * 0.5F;
    const float middle = parts.track.getCenter().y;
    painter.drawShape({.bounds = {start, middle - round, std::max(0.0F, end - start), kTrackHeight}, .radii = {round, round, round, round}, .color = context.getColor(Theme::Color::Accent)});
    painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = {playhead - kKnobSize * 0.5F, middle - kKnobSize * 0.5F, kKnobSize, kKnobSize}, .color = math::Color::white()});

    const bool lit = buttonState.has(InteractionState::State::Hovered) || buttonState.has(InteractionState::State::Pressed);
    MediaControls::paintPlayButton(painter, parts.button, playing, context.getColor(lit ? Theme::Color::AccentHover : Theme::Color::Accent), context.getColor(Theme::Color::OnAccent));
}

} // namespace haylen::ui
