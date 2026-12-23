#include "ui/components/tools/Timeline.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Timeline::describe(KindBuilder<Timeline>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Timeline").parts({"ruler"});
    builder.event<Seeked>();
    builder.event<ClipMoved>();
    builder.event<ClipResized>();
    builder.event<KeyMoved>();
    builder.custom<&Timeline::readTracks, &Timeline::writeTracks>("tracks", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .player = true});
    builder.property<&Timeline::duration>("duration", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .minimum = 0.001, .maximum = kMaxDuration, .flags = inspected});
    builder.property<&Timeline::time>("time", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .minimum = 0.0, .maximum = kMaxDuration, .flags = {.animate = true, .inspect = true}, .player = true});
    builder.property<&Timeline::zoom>("zoom", {.invalidation = Invalidation::kPaint, .minimum = 1.0, .maximum = kMaxZoom, .flags = {.animate = true, .inspect = true}});
    builder.property<&Timeline::snap>("snap", {.invalidation = Invalidation::kPaint, .minimum = 0.0, .maximum = kMaxDuration, .flags = inspected});
    builder.property<&Timeline::labelWidth>("labelWidth", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 2000.0, .flags = inspected});
    builder.property<&Timeline::text>("text", {.invalidation = Invalidation::kAccessibility});
}

// Every clip and key lies within the duration, the playhead stops at its ends, and a new zoom keeps the time at the start of the lanes where it was once the lanes take their new length.
void Timeline::completeProperties(const PropertyReader& reader) {
    for (const Track& track : tracks) {
        for (const Clip& clip : track.clips) {
            if (clip.start + clip.length > duration * (1.0 + kRounding)) {
                reader.fail(reader.has("tracks") ? "tracks" : "duration", "leaves the clip \"" + clip.id + "\" past the end of \"duration\"");
            }
        }

        for (const Key& keyframe : track.keys) {
            if (keyframe.time > duration) {
                reader.fail(reader.has("tracks") ? "tracks" : "duration", "leaves the key \"" + keyframe.id + "\" past the end of \"duration\"");
            }
        }
    }

    time = std::clamp(time, 0.0, duration);
    zoomScale *= zoom / shownZoom;
    shownZoom = zoom;

    // A drag in progress starts again from its press over the new tracks or duration, while a change of anything else, such as the time of a playhead that plays, leaves it alone.
    if (reader.has("tracks") || reader.has("duration")) {
        drag.reset();
    }
}

void Timeline::readTracks(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    if (value->size() > kMaxTracks) {
        reader.fail(name, "holds more than " + std::to_string(kMaxTracks) + " tracks");
    }

    std::vector<Track> parsed;
    std::set<std::string, std::less<>> trackIds;
    std::set<std::string, std::less<>> itemIds;
    std::size_t items = 0;
    for (const core::Json& entry : *value) {
        if (!entry.is_object() || !entry.contains("id") || !entry.at("id").is_string() || entry.at("id").get_ref<const std::string&>().empty()) {
            reader.fail(name, "must hold objects with a non-empty string id");
        }

        core::JsonValidator::requireKnownKeys(entry, {"id", "text", "clips", "keys"}, "\"timeline.tracks\"");
        Track track{.id = entry.at("id").get<std::string>(), .text = {}, .clips = {}, .keys = {}};
        if (!trackIds.insert(track.id).second) {
            reader.fail(name, "uses the track id \"" + track.id + "\" more than once");
        }

        if (const auto label = entry.find("text"); label != entry.end()) {
            track.text = TextValue::fromJson(*label, reader.getQualifiedName(name));
        }

        readClips(reader, name, entry, track);
        readKeys(reader, name, entry, track);
        items += track.clips.size() + track.keys.size();
        if (items > kMaxItems) {
            reader.fail(name, "holds more than " + std::to_string(kMaxItems) + " clips and keys");
        }

        for (const Clip& clip : track.clips) {
            if (!itemIds.insert(clip.id).second) {
                reader.fail(name, "uses the id \"" + clip.id + "\" for more than one clip or key");
            }
        }

        for (const Key& keyframe : track.keys) {
            if (!itemIds.insert(keyframe.id).second) {
                reader.fail(name, "uses the id \"" + keyframe.id + "\" for more than one clip or key");
            }
        }

        parsed.push_back(std::move(track));
    }

    // What the person picked and holds stays the same clip or key, wherever the new tracks place it.
    const std::string pickedId = picked ? getItemId(*picked) : std::string();
    const std::string pressedId = pressed ? getItemId(*pressed) : std::string();
    tracks = std::move(parsed);

    if (picked) {
        picked = findItem(picked->grip, pickedId);
    }

    if (pressed) {
        pressed = findItem(pressed->grip, pressedId);
    }
}

const std::string& Timeline::getItemId(const Target& target) const noexcept {
    const Track& track = tracks[target.track];
    return target.grip == Grip::Key ? track.keys[target.index].id : track.clips[target.index].id;
}

std::optional<Timeline::Target> Timeline::findItem(Grip grip, std::string_view itemId) const {
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        const std::size_t count = grip == Grip::Key ? tracks[track].keys.size() : tracks[track].clips.size();

        for (std::size_t index = 0; index < count; ++index) {
            const Target target{.grip = grip, .track = track, .index = index};

            if (getItemId(target) == itemId) {
                return target;
            }
        }
    }

    return std::nullopt;
}

void Timeline::readClips(const PropertyReader& reader, std::string_view name, const core::Json& entry, Track& track) const {
    const auto clips = entry.find("clips");
    if (clips == entry.end()) {
        return;
    }

    if (!PropertyReader::isList(*clips)) {
        reader.fail(name, "gives the track \"" + track.id + "\" clips that are not a list");
    }

    for (const core::Json& clip : *clips) {
        const bool numbers = clip.is_object() && clip.contains("start") && clip.at("start").is_number() && clip.contains("length") && clip.at("length").is_number();
        if (!numbers || !clip.contains("id") || !clip.at("id").is_string() || clip.at("id").get_ref<const std::string&>().empty()) {
            reader.fail(name, "gives the track \"" + track.id + "\" a clip without a non-empty string id, a start and a length");
        }

        core::JsonValidator::requireKnownKeys(clip, {"id", "start", "length", "text", "color"}, "\"timeline.tracks.clips\"");
        Clip read{.id = clip.at("id").get<std::string>(), .start = clip.at("start").get<double>(), .length = clip.at("length").get<double>(), .text = {}, .color = std::nullopt};
        if (!(read.start >= 0.0) || !(read.length > 0.0) || read.start + read.length > kMaxDuration) {
            reader.fail(name, "gives the clip \"" + read.id + "\" a start below zero or a length that is not above zero");
        }

        if (const auto label = clip.find("text"); label != clip.end()) {
            read.text = TextValue::fromJson(*label, reader.getQualifiedName(name));
        }

        if (const auto color = clip.find("color"); color != clip.end()) {
            read.color = color->is_string() ? math::Color::parse(color->get<std::string>()) : std::nullopt;
            if (!read.color) {
                reader.fail(name, "gives the clip \"" + read.id + "\" a color that is not a color such as \"#FF2E7D32\"");
            }
        }

        track.clips.push_back(std::move(read));
    }
}

void Timeline::readKeys(const PropertyReader& reader, std::string_view name, const core::Json& entry, Track& track) const {
    const auto keys = entry.find("keys");
    if (keys == entry.end()) {
        return;
    }

    if (!PropertyReader::isList(*keys)) {
        reader.fail(name, "gives the track \"" + track.id + "\" keys that are not a list");
    }

    for (const core::Json& keyframe : *keys) {
        const bool timed = keyframe.is_object() && keyframe.contains("time") && keyframe.at("time").is_number();
        if (!timed || !keyframe.contains("id") || !keyframe.at("id").is_string() || keyframe.at("id").get_ref<const std::string&>().empty()) {
            reader.fail(name, "gives the track \"" + track.id + "\" a key without a non-empty string id and a time");
        }

        core::JsonValidator::requireKnownKeys(keyframe, {"id", "time", "text"}, "\"timeline.tracks.keys\"");
        Key read{.id = keyframe.at("id").get<std::string>(), .time = keyframe.at("time").get<double>(), .text = {}};
        if (!(read.time >= 0.0) || read.time > kMaxDuration) {
            reader.fail(name, "gives the key \"" + read.id + "\" a time below zero");
        }

        if (const auto label = keyframe.find("text"); label != keyframe.end()) {
            read.text = TextValue::fromJson(*label, reader.getQualifiedName(name));
        }

        track.keys.push_back(std::move(read));
    }
}

core::Json Timeline::writeTracks(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Track& track : tracks) {
        core::Json clips = core::Json::array();
        for (const Clip& clip : track.clips) {
            core::Json written{{"id", clip.id}, {"start", clip.start}, {"length", clip.length}, {"text", PropertyWriter::toJson(clip.text)}};
            if (clip.color) {
                written["color"] = clip.color->toHex();
            }

            clips.push_back(std::move(written));
        }

        core::Json keys = core::Json::array();
        for (const Key& keyframe : track.keys) {
            keys.push_back({{"id", keyframe.id}, {"time", keyframe.time}, {"text", PropertyWriter::toJson(keyframe.text)}});
        }

        list.push_back({{"id", track.id}, {"text", PropertyWriter::toJson(track.text)}, {"clips", std::move(clips)}, {"keys", std::move(keys)}});
    }

    return list;
}

// A timeline fills the width it gets, and its height holds the ruler and one row of a list for each track.
math::Vec2 Timeline::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float row = getRowHeight(context);
    const float availableWidth = constraints.getAvailableWidth();
    const auto rows = static_cast<float>(std::max<std::size_t>(tracks.size(), 1));
    return {availableWidth < Constraints::kUnbounded ? availableWidth : row * 8.0F, row * 0.75F + row * rows};
}

float Timeline::getRowHeight(Context& context) const {
    return context.getMetric(Theme::Metric::ListRowHeight);
}

math::Rect2D Timeline::getRuler(Context& context, const math::Rect2D& bounds) const {
    const math::Rect2D lanes = getLanes(context, bounds);
    return {lanes.x, bounds.y, lanes.width, getRowHeight(context) * 0.75F};
}

// The labels of the tracks take the side the UI starts on, and the lanes the rest below the ruler.
math::Rect2D Timeline::getLanes(Context& context, const math::Rect2D& bounds) const {
    const float labels = std::min(labelWidth, bounds.width);
    const float top = getRowHeight(context) * 0.75F;
    const math::Rect2D lanes{bounds.x + labels, bounds.y + top, bounds.width - labels, std::max(0.0F, bounds.height - top)};
    return context.mirror(lanes, bounds);
}

math::Rect2D Timeline::getRow(Context& context, const math::Rect2D& lanes, std::size_t track) const {
    const float row = getRowHeight(context);
    return {lanes.x, lanes.y + row * static_cast<float>(track), lanes.width, row};
}

float Timeline::getContentWidth(const math::Rect2D& lanes) const noexcept {
    return lanes.width * static_cast<float>(zoom);
}

// Time runs from the side the UI starts on, and the lanes move back by the offset of the pan.
float Timeline::toX(Context& context, const math::Rect2D& lanes, double at) const {
    const double along = at / duration * static_cast<double>(getContentWidth(lanes)) - pan.getOffset();
    return context.isRightToLeft() ? lanes.getRight() - static_cast<float>(along) : lanes.x + static_cast<float>(along);
}

double Timeline::toTime(Context& context, const math::Rect2D& lanes, float x) const {
    const float along = context.isRightToLeft() ? lanes.getRight() - x : x - lanes.x;
    const double content = std::max(1.0, static_cast<double>(getContentWidth(lanes)));
    return (static_cast<double>(along) + pan.getOffset()) / content * duration;
}

double Timeline::snapTime(double at) const noexcept {
    const double snapped = snap > 0.0 ? std::round(at / snap) * snap : at;
    return std::clamp(snapped, 0.0, duration);
}

// The arrows move by the step of `snap`, or by a hundredth of the duration without one.
double Timeline::getStep() const noexcept {
    return snap > 0.0 ? snap : duration / static_cast<double>(kFocusSteps);
}

// A press on either end of a clip picks the clip.
Timeline::Target Timeline::toPicked(const Target& target) noexcept {
    return {.grip = target.grip == Grip::Key ? Grip::Key : Grip::Clip, .track = target.track, .index = target.index};
}

// The drag of either end of a clip shows on the clip as the drag of its body does.
bool Timeline::isDragged(const Target& target) const noexcept {
    if (!drag || drag->target.track != target.track || drag->target.index != target.index) {
        return false;
    }

    return (drag->target.grip == Grip::Key) == (target.grip == Grip::Key);
}

std::size_t Timeline::getShownTrack(const Target& target) const noexcept {
    return isDragged(target) ? drag->track : target.track;
}

double Timeline::getShownStart(const Target& target) const noexcept {
    if (isDragged(target)) {
        return drag->start;
    }

    const Track& track = tracks[target.track];
    return target.grip == Grip::Key ? track.keys[target.index].time : track.clips[target.index].start;
}

double Timeline::getShownLength(const Target& target) const noexcept {
    if (isDragged(target)) {
        return drag->length;
    }

    return target.grip == Grip::Key ? 0.0 : tracks[target.track].clips[target.index].length;
}

// A clip fills the height of its row less a small gap above and below, so the clips of neighbor tracks never touch.
math::Rect2D Timeline::getClipRect(Context& context, const math::Rect2D& lanes, const Target& target) const {
    const math::Rect2D row = getRow(context, lanes, getShownTrack(target));
    const double start = getShownStart(target);
    const float from = toX(context, lanes, start);
    const float to = toX(context, lanes, start + getShownLength(target));
    const float gap = context.getLength(Theme::Length::SpaceSmall) * 0.5F;
    return {std::min(from, to), row.y + gap, std::fabs(to - from), row.height - gap * 2.0F};
}

math::Rect2D Timeline::getKeyRect(Context& context, const math::Rect2D& lanes, const Target& target) const {
    const math::Rect2D row = getRow(context, lanes, target.track);
    const float size = context.getMetric(Theme::Metric::IconSize) * 0.6F;
    return math::Rect2D::fromCenter({toX(context, lanes, getShownStart(target)), row.getCenter().y}, {size, size});
}

// Keys lie over the clips, so they take a press first, and the ends of a clip take the presses near them, inside the clip as long as it is wide enough to keep a body between them.
std::optional<Timeline::Target> Timeline::findTarget(Context& context, const math::Rect2D& lanes, math::Vec2 point) const {
    if (!lanes.contains(point)) {
        return std::nullopt;
    }

    for (std::size_t track = 0; track < tracks.size(); ++track) {
        for (std::size_t index = 0; index < tracks[track].keys.size(); ++index) {
            const Target keyTarget{.grip = Grip::Key, .track = track, .index = index};
            if (getKeyRect(context, lanes, keyTarget).contains(point)) {
                return keyTarget;
            }
        }
    }

    for (std::size_t track = 0; track < tracks.size(); ++track) {
        for (std::size_t index = 0; index < tracks[track].clips.size(); ++index) {
            const Target clip{.grip = Grip::Clip, .track = track, .index = index};
            const math::Rect2D area = getClipRect(context, lanes, clip);
            if (!area.contains(point)) {
                continue;
            }

            const float grip = std::min(kGripWidth, area.width / 3.0F);
            const bool nearLeft = point.x < area.x + grip;
            const bool nearRight = point.x > area.getRight() - grip;
            if (nearLeft || nearRight) {
                const bool startEdge = context.isRightToLeft() ? nearRight : nearLeft;
                return Target{.grip = startEdge ? Grip::ClipStart : Grip::ClipEnd, .track = track, .index = index};
            }

            return clip;
        }
    }

    return std::nullopt;
}

// The playhead comes first, then the clips and keys of each track in the order of their times.
std::vector<Timeline::Target> Timeline::listTargets() const {
    std::vector<Target> listed;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        const std::size_t first = listed.size();
        for (std::size_t index = 0; index < tracks[track].clips.size(); ++index) {
            listed.push_back({.grip = Grip::Clip, .track = track, .index = index});
        }

        for (std::size_t index = 0; index < tracks[track].keys.size(); ++index) {
            listed.push_back({.grip = Grip::Key, .track = track, .index = index});
        }

        // clang-format off
        std::ranges::stable_sort(listed.begin() + static_cast<std::ptrdiff_t>(first), listed.end(), [this](const Target& left, const Target& right) {
            return getShownStart(left) < getShownStart(right);
        });
        // clang-format on
    }

    return listed;
}

// A press on the ruler claims the pointer and scrubs at once, a press on a clip or a key drags it once the drag wins, and the lanes scroll under a finger while they are longer than the timeline.
GestureInterest Timeline::getGestureInterest(const PointerEvent& down) const {
    if (drawnRuler.contains(down.position)) {
        return {.claim = true};
    }

    if (!drawnLanes.contains(down.position)) {
        return {.tap = true};
    }

    return {.tap = true, .dragSource = true, .scrollsHorizontally = pan.getMaximum() > 0.0, .gliding = pan.isGliding()};
}

void Timeline::render(Context& context, const math::Rect2D& bounds) {
    const math::Rect2D ruler = getRuler(context, bounds);
    const math::Rect2D lanes = getLanes(context, bounds);
    drawnRuler = ruler;
    drawnLanes = lanes;
    const double shownTime = time;

    const Widgets::Interaction state = Widgets::interact(context, bounds, 0.0F, "##timeline");
    followPan(context, lanes, {lanes.x, ruler.y, lanes.width, lanes.getBottom() - ruler.y});
    followPress(context, ruler, lanes);

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        followKeys(context, *direction);
        if (picked) {
            reveal(context, lanes, getShownStart(*picked), getShownStart(*picked) + getShownLength(*picked));
        } else {
            reveal(context, lanes, time, time);
        }
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (context.getAccessibility().isEnabled()) {
        describeParts(context, lanes);
    }

    const auto offset = static_cast<float>(pan.getOffset());
    if (offset != paintedOffset || time != shownTime || drag) {
        paintedOffset = offset;
        invalidatePaint();
    }
}

// The lanes move on the pixels of a trackpad and the lines of a wheel along their length, and follow a finger past the slop, with the physics of the theme. The lanes paint as one picture that cannot stretch, so they stop at their ends where the physics stretches.
void Timeline::followPan(Context& context, const math::Rect2D& lanes, const math::Rect2D& area) {
    const ScrollPhysics finger = context.getScrollPhysics(std::nullopt, true);
    pan.setPhysics(finger, context.getScrollPhysics(std::nullopt, false), false, finger != ScrollPhysics::Stretch);

    const double content = getContentWidth(lanes);
    pan.setRange(std::max(0.0, content - static_cast<double>(lanes.width)), lanes.width);
    if (zoomScale != 1.0) {
        pan.jumpTo(pan.getOffset() * zoomScale);
        zoomScale = 1.0;
    }

    const ItemStack::Id panId = context.getId("##pan");
    const bool underPointer = getPointerState().isOver();
    const bool mirrored = context.isRightToLeft();
    const double position = mirrored ? pan.getMaximum() - pan.getOffset() : pan.getOffset();
    const Context::WheelScroll wheel = context.takeWheel(panId, area, true, position, pan.getMaximum(), underPointer);
    pan.follow(wheel, mirrored ? 1.0 : -1.0);
    if (!drag && !scrubbing) {
        panFinger.follow(context, pan, panId, area, true, underPointer, mirrored);
    }

    pan.update(context.getDeltaSeconds());
    if (pan.isMoving()) {
        context.requestFrame();
    }
}

// The ruler scrubs while it is held, a clip or a key that the drag of the press won follows the pointer, and a tap picks what it lands on or moves the playhead to an empty place of the lanes.
void Timeline::followPress(Context& context, const math::Rect2D& ruler, const math::Rect2D& lanes) {
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (press && press->began) {
        scrubbing = ruler.contains(press->start);
        pressed = findTarget(context, lanes, press->start);
    }

    if (press && press->isHeld()) {
        if (scrubbing) {
            seek(context, snapTime(toTime(context, lanes, press->position.x)));
            context.requestFrame();
        } else if (pressed && press->won == GestureArena::Gesture::DragSource) {
            followDrag(context, lanes, press->start, press->position);
        }

        return;
    }

    if (drag && press && press->cancelled) {
        drag.reset();
        invalidatePaint();
    } else if (drag) {
        finishDrag(context);
    }

    if (press && press->tapped && !scrubbing) {
        const std::optional<Target> tapped = pressed ? std::optional<Target>(toPicked(*pressed)) : std::nullopt;
        if (tapped != picked) {
            picked = tapped;
            invalidatePaint();
        }

        if (!tapped && lanes.contains(press->start)) {
            seek(context, snapTime(toTime(context, lanes, press->start.x)));
        }
    }

    scrubbing = false;
    pressed.reset();
}

// A clip moves along its track and onto the track under the pointer, an end of a clip moves that end only, and a key moves along its track, each by the time the pointer travelled since the press, snapped and kept within the duration.
void Timeline::followDrag(Context& context, const math::Rect2D& lanes, math::Vec2 grabbed, math::Vec2 position) {
    const Target& target = *pressed;
    const double at = toTime(context, lanes, position.x);
    if (!drag) {
        drag = Drag{.target = target, .grabbed = toTime(context, lanes, grabbed.x), .track = target.track, .start = getShownStart(target), .length = getShownLength(target), .moved = false};
        picked = toPicked(target);
    }

    const double moved = at - drag->grabbed;
    const double start = target.grip == Grip::Key ? tracks[target.track].keys[target.index].time : tracks[target.track].clips[target.index].start;
    const double length = target.grip == Grip::Key ? 0.0 : tracks[target.track].clips[target.index].length;

    // A clip shorter than a step keeps its length as the least that it can take.
    const double minimum = std::min(length, snap > 0.0 ? snap : duration / 1000.0);
    if (target.grip == Grip::Clip) {
        const float row = getRowHeight(context);
        const float down = std::clamp((position.y - lanes.y) / row, 0.0F, static_cast<float>(tracks.size() - 1));
        drag->track = static_cast<std::size_t>(down);
        drag->start = std::clamp(snapTime(start + moved), 0.0, duration - length);
    } else if (target.grip == Grip::ClipStart) {
        const double end = start + length;
        drag->start = std::clamp(snapTime(start + moved), 0.0, end - minimum);
        drag->length = end - drag->start;
    } else if (target.grip == Grip::ClipEnd) {
        drag->length = std::clamp(snapTime(start + length + moved), start + minimum, duration) - start;
    } else {
        drag->start = snapTime(start + moved);
    }

    drag->moved = drag->moved || drag->start != start || drag->length != length || drag->track != target.track;
    context.requestFrame();
}

// The value the drag reached takes the place of the one before, and the event tells the app about it.
void Timeline::finishDrag(Context& context) {
    const Drag ended = *std::exchange(drag, std::nullopt);
    if (!ended.moved) {
        return;
    }

    Track& from = tracks[ended.target.track];
    if (ended.target.grip == Grip::Key) {
        Key& keyframe = from.keys[ended.target.index];
        keyframe.time = ended.start;
        context.emit(*this, KeyMoved{.key = keyframe.id, .track = from.id, .time = keyframe.time});
    } else if (ended.target.grip == Grip::Clip) {
        Clip clip = from.clips[ended.target.index];
        clip.start = ended.start;
        const std::string clipId = clip.id;
        if (ended.track != ended.target.track) {
            from.clips.erase(from.clips.begin() + static_cast<std::ptrdiff_t>(ended.target.index));
            tracks[ended.track].clips.push_back(std::move(clip));
            picked = Target{.grip = Grip::Clip, .track = ended.track, .index = tracks[ended.track].clips.size() - 1};
        } else {
            from.clips[ended.target.index] = std::move(clip);
        }

        context.emit(*this, ClipMoved{.clip = clipId, .track = tracks[ended.track].id, .start = ended.start});
    } else {
        Clip& clip = from.clips[ended.target.index];
        clip.start = ended.start;
        clip.length = ended.length;
        context.emit(*this, ClipResized{.clip = clip.id, .start = clip.start, .length = clip.length});
    }

    context.playSound(Theme::Sound::Step);
    invalidatePaint();
}

// Up and down pick the playhead or the clip or key before or after the one picked, and left and right move what is picked by one step.
void Timeline::followKeys(Context& context, FocusDirection direction) {
    if (direction == FocusDirection::Up || direction == FocusDirection::Down) {
        const std::vector<Target> listed = listTargets();
        const auto found = picked ? std::ranges::find(listed, *picked) : listed.end();
        const std::ptrdiff_t place = found == listed.end() ? std::ptrdiff_t{-1} : found - listed.begin();
        const std::ptrdiff_t next = std::clamp<std::ptrdiff_t>(place + (direction == FocusDirection::Down ? 1 : -1), -1, static_cast<std::ptrdiff_t>(listed.size()) - 1);
        picked = next < 0 ? std::nullopt : std::optional<Target>(listed[static_cast<std::size_t>(next)]);
        context.playSound(Theme::Sound::Step);
        invalidatePaint();
        return;
    }

    const double by = getStep() * Widgets::getStep(context, direction);
    if (!picked) {
        seek(context, snapTime(time + by));
        return;
    }

    moveTarget(context, *picked, by);
}

void Timeline::moveTarget(Context& context, const Target& target, double by) {
    Track& track = tracks[target.track];
    if (target.grip == Grip::Key) {
        Key& keyframe = track.keys[target.index];
        const double moved = snapTime(keyframe.time + by);
        if (moved != keyframe.time) {
            keyframe.time = moved;
            context.playSound(Theme::Sound::Step);
            context.emit(*this, KeyMoved{.key = keyframe.id, .track = track.id, .time = keyframe.time});
        }
    } else {
        Clip& clip = track.clips[target.index];
        const double moved = std::clamp(snapTime(clip.start + by), 0.0, duration - clip.length);
        if (moved != clip.start) {
            clip.start = moved;
            context.playSound(Theme::Sound::Step);
            context.emit(*this, ClipMoved{.clip = clip.id, .track = track.id, .start = clip.start});
        }
    }

    invalidatePaint();
}

void Timeline::seek(Context& context, double value) {
    if (value == time) {
        return;
    }

    time = value;
    context.emit(*this, Seeked{.time = time});
    invalidatePaint();
}

// The lanes scroll the least that shows the span from `start` to `end`.
void Timeline::reveal(Context& context, const math::Rect2D& lanes, double start, double end) {
    const double content = getContentWidth(lanes);
    const double from = start / duration * content;
    const double length = (end - start) / duration * content;
    const double shift = Scroller::getNearestShift(from - pan.getOffset(), length, lanes.width);
    if (shift != 0.0) {
        pan.animateTo(pan.getOffset() + shift);
        context.requestFrame();
    }
}

// Screen readers read the timeline as a slider of the playhead, with the text of each clip and key that shows in the lanes.
void Timeline::describeParts(Context& context, const math::Rect2D& lanes) {
    AccessibilityTree& accessibility = context.getAccessibility();
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        for (std::size_t index = 0; index < tracks[track].clips.size(); ++index) {
            const Clip& clip = tracks[track].clips[index];
            const math::Rect2D area = getClipRect(context, lanes, {.grip = Grip::Clip, .track = track, .index = index}).intersection(lanes);
            accessibility.addElement(context, context.getId(clip.id), area, platform::AccessibilityElement::Role::Text, context.getText(clip.text));
        }

        for (std::size_t index = 0; index < tracks[track].keys.size(); ++index) {
            const Key& keyframe = tracks[track].keys[index];
            const math::Rect2D area = getKeyRect(context, lanes, {.grip = Grip::Key, .track = track, .index = index}).intersection(lanes);
            accessibility.addElement(context, context.getId(keyframe.id), area, platform::AccessibilityElement::Role::Text, context.getText(keyframe.text));
        }
    }
}

bool Timeline::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Slider;
    element.label.assign(context.getText(text));
    Typography::appendNumber(element.value, time, 2);
    element.actions = platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement;
    return true;
}

// The ruler and the lanes clip what moves with the pan, and fade along the edges past which the lanes continue.
void Timeline::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const math::Rect2D ruler = getRuler(context, bounds);
    const math::Rect2D lanes = getLanes(context, bounds);
    Surfaces::drawBox(painter, context, ruler, getPartStyle("ruler"));

    const math::Rect2D moving{lanes.x, ruler.y, lanes.width, lanes.getBottom() - ruler.y};
    const double offset = pan.getOffset();
    const std::optional<graphics2d::Renderer2D::Fade> fade = ScrollFade::getEdges(context, moving, true, context.isRightToLeft() ? pan.getMaximum() - offset : offset, context.isRightToLeft() ? offset : pan.getMaximum() - offset);
    paintTracks(painter, context, bounds, lanes);

    painter.pushClip(moving);
    if (fade) {
        painter.pushFade(moving, *fade);
    }

    paintRuler(painter, context, ruler, lanes);
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        for (std::size_t index = 0; index < tracks[track].clips.size(); ++index) {
            paintClip(painter, context, lanes, {.grip = Grip::Clip, .track = track, .index = index});
        }
    }

    for (std::size_t track = 0; track < tracks.size(); ++track) {
        for (std::size_t index = 0; index < tracks[track].keys.size(); ++index) {
            paintKey(painter, context, lanes, {.grip = Grip::Key, .track = track, .index = index});
        }
    }

    paintPlayhead(painter, context, ruler, lanes);
    if (fade) {
        painter.popFade();
    }

    painter.popClip();
}

// The marks of the ruler fall on whole steps of time, as far apart as their labels need, and each one names its time in seconds.
void Timeline::paintRuler(Painter& painter, Context& context, const math::Rect2D& ruler, const math::Rect2D& lanes) {
    const double perSecond = static_cast<double>(getContentWidth(lanes)) / duration;
    const auto found = std::ranges::find_if(kTickSteps, [perSecond](double step) { return step * perSecond >= kTickSpacing; });
    const double step = found != kTickSteps.end() ? *found : kTickSteps.back();
    const int decimals = step >= 1.0 ? 0 : step >= 0.1 ? 1 : 2;
    const double first = std::floor(std::min(toTime(context, lanes, lanes.x), toTime(context, lanes, lanes.getRight())) / step) * step;
    const double last = std::max(toTime(context, lanes, lanes.x), toTime(context, lanes, lanes.getRight()));
    const float border = context.getMetric(Theme::Metric::BorderWidth);
    const math::Color mark = context.getColor(Theme::Color::BorderStrong);
    const math::Color label = context.getColor(Theme::Color::TextMuted);
    const float padding = context.getLength(Theme::Length::SpaceSmall);

    for (double at = std::max(0.0, first); at <= std::min(last, duration) + step * 0.5; at += step) {
        const float x = toX(context, lanes, at);
        Widgets::line(painter, {x, ruler.getBottom() - ruler.height * 0.35F}, {x, ruler.getBottom()}, border, mark);
        std::string& shown = context.getFrameText();
        Typography::appendNumber(shown, at, decimals);
        const math::Rect2D room{x + padding, ruler.y, static_cast<float>(step * perSecond) - padding * 2.0F, ruler.height * 0.65F};
        Typography::drawAligned(painter, context, Theme::Font::Caption, context.mirror(room, {x, ruler.y, 0.0F, ruler.height}), label, shown, Alignment::Start);
    }
}

// Each track shows its label beside its lane, and a line under each lane parts it from the next.
void Timeline::paintTracks(Painter& painter, Context& context, const math::Rect2D& bounds, const math::Rect2D& lanes) {
    const float border = context.getMetric(Theme::Metric::BorderWidth);
    const float padding = context.getLength(Theme::Length::SpaceMedium);
    const math::Color line = context.getColor(Theme::Color::Border);
    const float labels = bounds.width - lanes.width;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        const math::Rect2D row = getRow(context, lanes, track);
        if (labels > padding * 2.0F) {
            const math::Rect2D label = context.mirror({bounds.x + padding, row.y, labels - padding * 2.0F, row.height}, bounds);
            Typography::drawAligned(painter, context, Theme::Font::Body, label, context.getColor(Theme::Color::Text), context.getText(tracks[track].text), Alignment::Start);
        }

        Widgets::line(painter, {bounds.x, row.getBottom() - border}, {bounds.getRight(), row.getBottom() - border}, border, line);
    }
}

// A clip is a rounded bar in its color with its text inside, and the clip that is picked carries an outline.
void Timeline::paintClip(Painter& painter, Context& context, const math::Rect2D& lanes, const Target& target) {
    const Clip& clip = tracks[target.track].clips[target.index];
    const math::Rect2D area = getClipRect(context, lanes, target);
    if (area.getRight() < lanes.x || area.x > lanes.getRight()) {
        return;
    }

    const float radius = std::min(context.getMetric(Theme::Metric::CellRadius), area.width * 0.5F);
    const math::Color color = clip.color.value_or(context.getColor(kPalette[target.track % kPalette.size()]));
    painter.drawShape({.bounds = area, .radii = {radius, radius, radius, radius}, .color = color});
    if (picked == target) {
        painter.drawOutline(area, radius, context.getMetric(Theme::Metric::FocusWidth), context.getColor(Theme::Color::Focus));
    }

    const float padding = context.getLength(Theme::Length::SpaceSmall);
    const math::Rect2D inside = area.inset(math::Insets::uniform(padding));
    if (inside.width > 0.0F) {
        painter.pushClip(inside);
        Typography::drawAligned(painter, context, Theme::Font::Caption, inside, context.getColor(Theme::Color::OnAccent), context.getText(clip.text), Alignment::Start);
        painter.popClip();
    }
}

// A key is a diamond in the middle of its row, outlined while it is picked.
void Timeline::paintKey(Painter& painter, Context& context, const math::Rect2D& lanes, const Target& target) {
    const math::Rect2D area = getKeyRect(context, lanes, target);
    const math::Vec2 center = area.getCenter();
    const float half = area.width * 0.5F;
    points.assign({{center.x, center.y - half}, {center.x + half, center.y}, {center.x, center.y + half}, {center.x - half, center.y}});
    painter.drawPolygon(points, context.getColor(picked == target ? Theme::Color::Focus : Theme::Color::Text));
}

// The playhead is a line across the ruler and the lanes with a handle on the ruler.
void Timeline::paintPlayhead(Painter& painter, Context& context, const math::Rect2D& ruler, const math::Rect2D& lanes) {
    const float x = toX(context, lanes, time);
    const math::Color color = context.getColor(Theme::Color::Danger);
    Widgets::line(painter, {x, ruler.y}, {x, lanes.getBottom()}, context.getMetric(Theme::Metric::FocusWidth), color);

    const float half = ruler.height * 0.25F;
    points.assign({{x - half, ruler.y}, {x + half, ruler.y}, {x, ruler.y + half * 1.5F}});
    painter.drawPolygon(points, color);
}

// The ruler is a band of the raised color above the lanes.
void Timeline::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    BoxStyle& ruler = style.getPart("ruler").getBase().box;
    ruler.background = std::vector<Paint>{Paint(Theme::Color::Raised)};
    ruler.radius = Corners::all(context.getMetric(Theme::Metric::CellRadius));
}

} // namespace haylen::ui
