#include "haylen/3d/animation/Timeline3D.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::animation3d {

void Timeline3D::describe(core::TypeBuilder<Timeline3D>& type) {
    type.name("Timeline3D");
}

Timeline3D Timeline3D::read(const core::JsonReader& description) {
    description.requireObject({"name", "duration", "clips", "cameras", "sounds", "events", "properties"});
    Timeline3D timeline;
    timeline.name = description.readText("name", "");
    const core::JsonReader length = description.at("duration");
    timeline.duration = length.readFloat(0.0F, kMaxDuration);
    if (timeline.duration <= 0.0F) {
        length.fail(std::format("a number above 0 and up to {}", kMaxDuration));
    }

    if (const std::optional<core::JsonReader> list = description.find("clips")) {
        timeline.readClips(*list);
    }
    if (const std::optional<core::JsonReader> list = description.find("cameras")) {
        timeline.readCameras(*list);
    }
    if (const std::optional<core::JsonReader> list = description.find("sounds")) {
        timeline.readSounds(*list);
    }
    if (const std::optional<core::JsonReader> list = description.find("events")) {
        timeline.readEvents(*list);
    }
    if (const std::optional<core::JsonReader> list = description.find("properties")) {
        timeline.readProperties(*list);
    }
    return timeline;
}

float Timeline3D::readTime(const core::JsonReader& value, float end) {
    return value.readFloat(0.0F, end);
}

std::size_t Timeline3D::readCount(const core::JsonReader& list) {
    list.requireList();
    const std::size_t count = list.size();
    if (count > kMaxEntries) {
        list.failBecause(std::format("holds {} entries, while a list of a timeline holds at most {}.", count, kMaxEntries));
    }

    return count;
}

std::string Timeline3D::readNode(const core::JsonReader& value) {
    return value.readText();
}

// An animator crossfades between two clips, so a segment overlaps only the segment before it, which it ends after.
void Timeline3D::readClips(const core::JsonReader& list) {
    const std::size_t count = readCount(list);
    for (std::size_t index = 0; index < count; ++index) {
        const core::JsonReader entry = list.item(index);
        entry.requireObject({"node", "segments"});
        ClipTrack track{.node = readNode(entry.at("node"))};
        if (std::ranges::any_of(clips, [&track](const ClipTrack& other) { return other.node == track.node; })) {
            entry.failBecause("names a node that another clip track of the timeline names. Put the segments of one node in one track.");
        }

        const core::JsonReader segments = entry.at("segments");
        const std::size_t segmentCount = readCount(segments);
        float reachedEnd = 0.0F;
        for (std::size_t segmentIndex = 0; segmentIndex < segmentCount; ++segmentIndex) {
            const core::JsonReader item = segments.item(segmentIndex);
            item.requireObject({"start", "duration", "clip", "offset", "speed", "ease"});
            ClipSegment segment;
            segment.start = readTime(item.at("start"), duration);
            if (!track.segments.empty() && segment.start <= track.segments.back().start) {
                item.failBecause(std::format("starts at {} seconds, while the segment before it starts at {} seconds. Put the segments of a node in order of their starts.", segment.start, track.segments.back().start));
            }
            if (segment.start < reachedEnd) {
                item.failBecause(std::format("starts at {} seconds, before the segment two before it ends at {} seconds. At most two segments of a node overlap at a time.", segment.start, reachedEnd));
            }

            const core::JsonReader length = item.at("duration");
            segment.duration = length.readFloat(0.0F, duration - segment.start);
            if (segment.duration <= 0.0F) {
                length.fail(std::format("a number above 0 and up to {}", duration - segment.start));
            }

            const core::JsonReader clip = item.at("clip");
            segment.clip = clip.readText();
            if (segment.clip.empty()) {
                clip.fail("the name of a clip of the animator");
            }

            if (const std::optional<core::JsonReader> offset = item.find("offset")) {
                segment.offset = offset->readFloat(0.0F, kMaxDuration);
            }
            segment.speed = item.readFloat("speed", 1.0F);
            if (const std::optional<core::JsonReader> ease = item.find("ease")) {
                segment.ease = ease->readName<math::Easing::Type>();
            }

            if (!track.segments.empty()) {
                const ClipSegment& previous = track.segments.back();
                reachedEnd = previous.start + previous.duration;
                if (segment.start + segment.duration <= reachedEnd) {
                    item.failBecause(std::format("ends at {} seconds, while the segment before it ends at {} seconds. End a segment after the segment that it takes over from.", segment.start + segment.duration, reachedEnd));
                }
            }
            track.segments.push_back(std::move(segment));
        }
        clips.push_back(std::move(track));
    }
}

void Timeline3D::readCameras(const core::JsonReader& list) {
    const std::size_t count = readCount(list);
    for (std::size_t index = 0; index < count; ++index) {
        const core::JsonReader entry = list.item(index);
        entry.requireObject({"time", "node"});
        CameraCut cut{.time = readTime(entry.at("time"), duration), .node = readNode(entry.at("node"))};
        if (!cameras.empty() && cut.time <= cameras.back().time) {
            entry.failBecause(std::format("cuts at {} seconds, while the cut before it is at {} seconds. Put the cuts in order of their times.", cut.time, cameras.back().time));
        }

        cameras.push_back(std::move(cut));
    }
}

// The sound component of a node plays one sound at a time, so the segments of one node do not overlap, and the segments come in order of their starts.
void Timeline3D::readSounds(const core::JsonReader& list) {
    const std::size_t count = readCount(list);
    std::map<std::string, float, std::less<>> ends;
    for (std::size_t index = 0; index < count; ++index) {
        const core::JsonReader entry = list.item(index);
        entry.requireObject({"start", "duration", "node", "sound", "offset"});
        SoundSegment segment{.start = readTime(entry.at("start"), duration), .node = readNode(entry.at("node")), .sound = entry.readText("sound", "")};
        if (!sounds.empty() && segment.start < sounds.back().start) {
            entry.failBecause(std::format("starts at {} seconds, before the sound before it at {} seconds. Put the sounds in order of their starts.", segment.start, sounds.back().start));
        }

        const auto previous = ends.find(segment.node);
        if (previous != ends.end() && segment.start < previous->second) {
            entry.failBecause(std::format("starts at {} seconds, before the sound of the same node ends at {} seconds. A node plays one sound at a time.", segment.start, previous->second));
        }

        const core::JsonReader length = entry.at("duration");
        segment.duration = length.readFloat(0.0F, duration - segment.start);
        if (segment.duration <= 0.0F) {
            length.fail(std::format("a number above 0 and up to {}", duration - segment.start));
        }

        if (const std::optional<core::JsonReader> offset = entry.find("offset")) {
            segment.offset = offset->readFloat(0.0F, kMaxDuration);
        }

        ends.insert_or_assign(segment.node, segment.start + segment.duration);
        sounds.push_back(std::move(segment));
    }
}

void Timeline3D::readEvents(const core::JsonReader& list) {
    const std::size_t count = readCount(list);
    for (std::size_t index = 0; index < count; ++index) {
        const core::JsonReader entry = list.item(index);
        entry.requireObject({"time", "name", "data"});
        animation::Event event{.time = readTime(entry.at("time"), duration), .name = entry.at("name").readText()};
        if (const std::optional<core::JsonReader> data = entry.find("data")) {
            event.data = data->getValue();
        }
        events.push_back(std::move(event));
    }
    std::ranges::stable_sort(events, {}, &animation::Event::time);
}

void Timeline3D::readProperties(const core::JsonReader& list) {
    const std::size_t count = readCount(list);
    for (std::size_t index = 0; index < count; ++index) {
        const core::JsonReader entry = list.item(index);
        PropertyTrack track = readProperty(entry);
        if (std::ranges::any_of(properties, [&track](const PropertyTrack& other) { return isSameProperty(other, track); })) {
            entry.failBecause("moves a property of a node that another track of the timeline moves. Put the keys of one property in one track.");
        }

        properties.push_back(std::move(track));
    }
}

bool Timeline3D::isSameProperty(const PropertyTrack& first, const PropertyTrack& second) noexcept {
    return first.node == second.node && first.target == second.target && first.component == second.component && first.property == second.property;
}

// A property of a component is its type and its name joined by a dot, such as `sound3d.volume`, and the others name the transform and the visibility of the node.
Timeline3D::PropertyTrack Timeline3D::readProperty(const core::JsonReader& entry) const {
    entry.requireObject({"node", "property", "keys"});
    PropertyTrack track{.node = readNode(entry.at("node"))};
    const core::JsonReader property = entry.at("property");
    const std::string text = property.readText();
    const std::size_t dot = text.find('.');
    if (dot != std::string::npos) {
        track.target = Target::Component;
        track.component = text.substr(0, dot);
        track.property = text.substr(dot + 1);
        if (track.component.empty() || track.property.empty()) {
            property.fail("a component type and one of its properties joined by a dot, such as \"sound3d.volume\"");
        }
    } else {
        track.target = property.readName<Target>();
        if (track.target == Target::Component) {
            property.fail("\"position\", \"rotation\", \"scale\", \"visible\" or a component type and one of its properties joined by a dot, such as \"sound3d.volume\"");
        }
    }

    const core::JsonReader keys = entry.at("keys");
    const std::size_t keyCount = readCount(keys);
    if (keyCount == 0) {
        keys.fail("a list of one key or more");
    }

    for (std::size_t index = 0; index < keyCount; ++index) {
        const core::JsonReader item = keys.item(index);
        Key key = readKey(item, track, duration);
        if (!track.keys.empty() && key.time <= track.keys.back().time) {
            item.failBecause(std::format("comes at {} seconds, while the key before it comes at {} seconds. Put the keys in order of their times.", key.time, track.keys.back().time));
        }

        track.keys.push_back(std::move(key));
    }
    return track;
}

// A boolean cannot travel between two values, so the keys of the visibility hold until the next key.
Timeline3D::Key Timeline3D::readKey(const core::JsonReader& entry, const PropertyTrack& track, float end) {
    entry.requireObject({"time", "value", "interpolation", "ease"});
    Key key{.time = readTime(entry.at("time"), end)};
    const core::JsonReader value = entry.at("value");
    key.value = value.getValue();
    if (track.target != Target::Component) {
        static_cast<void>(readNodeValue(track.target, value));
    }

    key.interpolation = track.target == Target::Visible ? animation::Interpolation::Step : animation::Interpolation::Linear;
    if (const std::optional<core::JsonReader> interpolation = entry.find("interpolation")) {
        key.interpolation = interpolation->readName<animation::Interpolation>();
        const bool travels = key.interpolation == animation::Interpolation::Linear;
        if (key.interpolation != animation::Interpolation::Step && (!travels || track.target == Target::Visible)) {
            interpolation->fail(track.target == Target::Visible ? "\"step\", since the visibility of a node holds until the next key" : "\"step\" or \"linear\"");
        }
    }

    if (const std::optional<core::JsonReader> ease = entry.find("ease")) {
        key.ease = ease->readName<math::Easing::Type>();
    }
    return key;
}

core::Variant Timeline3D::readNodeValue(Target target, const core::JsonReader& value) {
    switch (target) {
    case Target::Position:
    case Target::Scale:
        return core::Variant::fromVec3(value.readVec3());
    case Target::Rotation: {
        if (!value.isList() || value.size() != 4) {
            value.fail("a list of four numbers, the x, y, z and w of a rotation");
        }

        const math::Quat rotation{value.item(0).readFloat(), value.item(1).readFloat(), value.item(2).readFloat(), value.item(3).readFloat()};
        if (rotation.getLengthSquared() <= 0.0F) {
            value.fail("a rotation with a length above 0");
        }
        return core::Variant::fromQuat(rotation.getNormalized());
    }
    case Target::Visible:
        return core::Variant::fromBool(value.readBool());
    case Target::Component:
        break;
    }
    value.fail("a value of the position, rotation, scale or visibility of a node");
}

// A listener of a cut may replace the sequence again or move any of its players, so the cuts wait until every player follows the sequence.
void Timeline3D::replace(Timeline3D fresh) {
    listeners->checking.emit(fresh);
    std::swap(listeners, fresh.listeners);
    std::swap(*this, fresh);

    core::FailureList failures;
    failures.add(listeners->replaced.emitCollecting());
    failures.add(listeners->followed.emitCollecting());
    failures.raise();
}

core::Connection Timeline3D::onChecking(core::Signal<const Timeline3D&>::Slot slot, core::Signal<const Timeline3D&>::Options options) const {
    return listeners->checking.connect(std::move(slot), std::move(options));
}

core::Connection Timeline3D::onReplaced(core::Signal<>::Slot slot, core::Signal<>::Options options) const {
    return listeners->replaced.connect(std::move(slot), std::move(options));
}

core::Connection Timeline3D::onFollowed(core::Signal<>::Slot slot, core::Signal<>::Options options) const {
    return listeners->followed.connect(std::move(slot), std::move(options));
}

} // namespace haylen::animation3d
