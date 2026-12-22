#include "ui/components/media/SoundView.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/Waveform.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/media/MediaControls.hpp"

namespace haylen::ui {

void SoundView::describe(KindBuilder<SoundView>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const Invalidation shown = Invalidation::kPaint | Invalidation::kAccessibility;
    builder.name("SoundView");
    builder.event<Toggled>();
    builder.event<Sought>();
    builder.property<&SoundView::sound>("sound", {.invalidation = shown, .flags = inspected});
    builder.property<&SoundView::bus>("bus", {.flags = inspected});
    builder.property<&SoundView::playing>("playing", {.invalidation = shown, .flags = inspected, .player = true});
    builder.property<&SoundView::position>("position", {.invalidation = shown, .minimum = 0.0, .unit = "seconds", .flags = inspected, .player = true});
    builder.property<&SoundView::loop>("loop", {.flags = inspected});
    builder.property<&SoundView::text>("text", {.invalidation = Invalidation::kAccessibility});
}

math::Vec2 SoundView::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    return {std::min(constraints.getAvailableWidth(), 360.0F), context.getMetric(Theme::Metric::ControlHeight) * kHeightInControls};
}

// A sound that changes stops the voice of the one before it, and the new sound plays from the position while the view plays. A file that does not load or measure stops the app with its reason, as a sound of a theme does.
void SoundView::render(Context& context, const math::Rect2D& bounds) {
    if (sound != played) {
        stopVoice(context);
        played = sound;
    }

    if (sound.empty()) {
        return;
    }

    const Context::SoundFile& file = context.getSoundFile(sound);
    if (!file.error.empty()) {
        throw std::runtime_error("The sound view could not play the sound \"" + sound + "\". " + file.error);
    }

    duration = file.sound.isValid() ? static_cast<double>(file.sound.getDuration()) : 0.0;
    if (file.waveform != painted) {
        painted = file.waveform;
        invalidatePaint();
    }

    const Parts parts = getParts(context, bounds);
    const Widgets::Interaction button = Widgets::interact(context, parts.button, parts.button.height * 0.5F, "##play");
    if (button.state != buttonState) {
        buttonState = button.state;
        invalidateHighlight();
    }

    if (button.clicked && file.sound.isValid()) {
        playing = !playing;
        invalidateHighlight();
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Toggled{.playing = playing});
    }

    const bool seeking = followSeek(context, parts);
    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        seekTo(context, position + duration * kKeyShare * static_cast<double>(Widgets::getStep(context, *direction)));
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, button.id, button.bounds);
    }

    if (file.sound.isValid()) {
        followVoice(context, file.sound, seeking);
    }
}

SoundView::Parts SoundView::getParts(const Context& context, const math::Rect2D& bounds) const {
    const float side = std::min(context.getMetric(Theme::Metric::ControlHeight), bounds.height);
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const math::Rect2D button{bounds.x, bounds.getCenter().y - side * 0.5F, side, side};
    const math::Rect2D wave{bounds.x + side + spacing, bounds.y, std::max(0.0F, bounds.width - side - spacing), bounds.height};
    return {.button = context.mirror(button, bounds), .wave = context.mirror(wave, bounds)};
}

double SoundView::getShare() const noexcept {
    return duration > 0.0 ? std::clamp(position / duration, 0.0, 1.0) : 0.0;
}

// A press on the waveform moves the playhead under the pointer and holds the pointer while it drags, as the track of a slider does.
bool SoundView::followSeek(Context& context, const Parts& parts) {
    const ItemStack::Id id = context.getId("##seek");
    context.addPointerPart(parts.wave, id, true);
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (!press || press->part != id || !press->isHeld() || context.isDisabled() || duration <= 0.0) {
        return false;
    }

    seekTo(context, MediaControls::toShare(context, parts.wave, press->position.x) * duration);
    return true;
}

void SoundView::seekTo(Context& context, double value) {
    const double clamped = std::clamp(value, 0.0, duration);
    if (clamped == position) {
        return;
    }

    position = clamped;
    invalidateHighlight();
    context.emit(*this, Sought{.position = position});
}

// A voice that played to its end leaves the view stopped at the start, and a place that the person or the app gave the playhead moves the voice there. The voice takes a start and a move on the audio thread, so the playhead follows the voice only from the next frame, and never while the person holds it.
void SoundView::followVoice(Context& context, const audio::Sound& file, bool seeking) {
    const audio::MixerClient mixer = context.getMixer();
    if (voice != 0 && !mixer.isActive(voice)) {
        voice = 0;
        if (playing) {
            playing = false;
            position = 0.0;
            heard = 0.0;
            invalidateHighlight();
            context.emit(*this, Toggled{.playing = false});
        }
    }

    position = std::clamp(position, 0.0, duration);
    const bool started = playing && voice == 0;
    if (started) {
        const std::optional<HaylenHandle> found = audio::MixerValues::findBus(mixer, bus);
        if (!found) {
            throw std::invalid_argument("The sound view plays through the audio bus \"" + bus + "\", which does not exist. Add it with \"audio.addBus\" first.");
        }

        audio::MixerClient::PlayOptions options = audio::MixerValues::makePlayOptions(*found);
        options.loop = loop;
        options.startAt = static_cast<float>(position);
        voice = context.playVoice(file, options, getLifetime());
        heard = position;
    }

    if (voice == 0) {
        return;
    }

    const bool moved = position != heard;
    if (moved) {
        mixer.setCursor(voice, static_cast<float>(position));
    }

    const bool paused = mixer.isPaused(voice);
    if (playing && paused) {
        mixer.resume(voice);
    }

    if (!playing && !paused) {
        mixer.pause(voice);
    }

    if (!playing) {
        heard = position;
        return;
    }

    if (!started && !moved && !seeking) {
        const auto cursor = static_cast<double>(mixer.getCursor(voice));
        if (cursor != position) {
            position = cursor;
            invalidateHighlight();
        }
    }

    heard = position;
    context.requestFrame();
}

void SoundView::stopVoice(Context& context) {
    if (voice != 0) {
        context.getMixer().stop(voice, 0.0F);
        voice = 0;
    }
}

// A view that no longer draws stops its sound where it was, so a hidden view never plays on.
void SoundView::drawingStopped(Context& context) {
    stopVoice(context);
    if (playing) {
        playing = false;
        context.emit(*this, Toggled{.playing = false});
    }
}

bool SoundView::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Slider;
    element.label.assign(context.getText(text));
    MediaControls::appendProgress(element.value, position, duration);
    element.actions = platform::AccessibilityElement::Activate | platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement;
    return true;
}

// The whole waveform draws in the muted color, and the highlight draws the part that played over it.
void SoundView::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const Parts parts = getParts(context, paintContext.getContent());
    paintBars(painter, context, parts.wave, 0.0, 1.0, context.getColor(Theme::Color::TextMuted));
}

void SoundView::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const Parts parts = getParts(context, paintContext.getContent());
    const double share = getShare();
    paintBars(painter, context, parts.wave, 0.0, share, context.getColor(Theme::Color::Accent));

    const float playhead = MediaControls::toPoint(context, parts.wave, share);
    painter.drawShape({.bounds = {playhead - 1.0F, parts.wave.y, 2.0F, parts.wave.height}, .radii = {1.0F, 1.0F, 1.0F, 1.0F}, .color = context.getColor(Theme::Color::Text)});

    const bool lit = buttonState.has(InteractionState::State::Hovered) || buttonState.has(InteractionState::State::Pressed);
    MediaControls::paintPlayButton(painter, parts.button, playing, context.getColor(lit ? Theme::Color::AccentHover : Theme::Color::Accent), context.getColor(Theme::Color::OnAccent));
}

// Each bar spans the lowest to the highest sample of its share of the sound around the middle line, and at least one unit, so silence reads as a line of dots. A waveform that is still measuring draws that line alone.
void SoundView::paintBars(Painter& painter, const Context& context, const math::Rect2D& wave, double from, double to, math::Color color) const {
    const auto count = static_cast<int>((wave.width + kBarGap) / (kBarWidth + kBarGap));
    const float middle = wave.getCenter().y;
    const float half = wave.height * 0.5F;
    for (int bar = 0; bar < count; ++bar) {
        const double start = static_cast<double>(bar) / count;
        const double end = static_cast<double>(bar + 1) / count;
        const double center = (start + end) * 0.5;
        if (center < from || center >= to) {
            continue;
        }

        const audio::Waveform::Column range = painted ? painted->getRange(start, end) : audio::Waveform::Column{};
        float top = middle - std::clamp(range.high, -1.0F, 1.0F) * half;
        float bottom = middle - std::clamp(range.low, -1.0F, 1.0F) * half;
        if (bottom - top < 1.0F) {
            const float between = (top + bottom) * 0.5F;
            top = between - 0.5F;
            bottom = between + 0.5F;
        }

        const math::Rect2D shape{wave.x + static_cast<float>(bar) * (kBarWidth + kBarGap), top, kBarWidth, bottom - top};
        painter.drawShape({.bounds = context.mirror(shape, wave), .radii = {1.0F, 1.0F, 1.0F, 1.0F}, .color = color});
    }
}

} // namespace haylen::ui
