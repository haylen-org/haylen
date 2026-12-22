#include "haylen/3d/animation/TimelinePlayer3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/nodes/PropertyJson.hpp"

namespace haylen::animation3d {

TimelinePlayer3D::TimelinePlayer3D(std::shared_ptr<const Timeline3D> sequence, nodes3d::Node3D node, const nodes::ComponentTypes& componentTypes, const Options& options) : timeline(std::move(sequence)), root(std::move(node)), types(&componentTypes), paused(options.paused) {
    if (!timeline) {
        throw std::invalid_argument("A timeline player needs a timeline to play.");
    }
    if (!root.isValid()) {
        throw std::invalid_argument("A timeline player needs a root node that exists.");
    }
    if (!std::isfinite(options.speed)) {
        throw std::invalid_argument("The speed of a timeline player must be a finite number.");
    }
    if (!(options.time >= 0.0F && options.time <= timeline->getDuration())) {
        throw std::invalid_argument(std::format("The time of a timeline player must lie within its timeline, from 0 to {} seconds.", timeline->getDuration()));
    }

    bindings = bind(*timeline);
    playhead.setLoop(options.loop);
    playhead.setSpeed(options.speed);
    playhead.start(timeline->getDuration());
    playhead.setTime(options.time);
    show(false);
    (void)timeline->onChecking([this](const Timeline3D& fresh) { checked = bind(fresh); }, {.owner = following.getLifetime()});
    (void)timeline->onReplaced([this] { follow(); }, {.owner = following.getLifetime()});
}

TimelinePlayer3D::Bindings TimelinePlayer3D::bind(const Timeline3D& sequence) const {
    Bindings found;
    const std::span<const Timeline3D::ClipTrack> clipTracks = sequence.getClips();
    for (std::size_t index = 0; index < clipTracks.size(); ++index) {
        found.clips.push_back(bindClips(clipTracks[index], index));
    }

    for (const Timeline3D::SoundSegment& segment : sequence.getSounds()) {
        found.sounds.push_back({.component = findComponent(findNode(segment.node), "sound3d", "the sounds")});
    }

    for (const Timeline3D::CameraCut& cut : sequence.getCameras()) {
        found.cameras.push_back(findNode(cut.node));
    }

    for (const Timeline3D::PropertyTrack& track : sequence.getProperties()) {
        found.properties.push_back(bindProperty(track));
    }
    return found;
}

nodes3d::Node3D TimelinePlayer3D::findNode(const std::string& path) const {
    if (path.empty()) {
        return root;
    }

    const nodes::Node found = root.find(path);
    if (!found.isValid()) {
        throw std::invalid_argument("The timeline names the node \"" + path + "\", which \"" + root.getPath() + "\" lacks under it.");
    }
    return nodes3d::Node3D::from(found);
}

nodes::Component TimelinePlayer3D::findComponent(const nodes3d::Node3D& node, std::string_view type, std::string_view use) const {
    const std::shared_ptr<const nodes::ComponentType> found = types->find(type);
    if (!found) {
        throw std::invalid_argument("The timeline moves the component type \"" + std::string(type) + "\", which no plugin of the app adds.");
    }

    nodes::Component component = node.findComponent(found);
    if (!component.isValid()) {
        throw std::invalid_argument("The node \"" + node.getPath() + "\" holds no \"" + std::string(type) + "\" component for " + std::string(use) + " of the timeline. Add one to the node first.");
    }
    return component;
}

// The clips of the segments must be among the clips of the animator, whose durations the wrap of a segment reads.
TimelinePlayer3D::ClipBinding TimelinePlayer3D::bindClips(const Timeline3D::ClipTrack& track, std::size_t index) const {
    ClipBinding binding{.animator = Animator3D(findComponent(findNode(track.node), "animator3d", "the clips")), .track = index};
    const std::vector<std::shared_ptr<const Clip3D>>& clips = binding.animator.getClips();
    for (const Timeline3D::ClipSegment& segment : track.segments) {
        const auto found = std::ranges::find(clips, segment.clip, &Clip3D::getName);
        if (found == clips.end()) {
            throw std::invalid_argument("The animator of \"" + binding.animator.getComponent().getNode().getPath() + "\" holds no clip named \"" + segment.clip + "\" for the timeline. Add the clip to the animator first.");
        }

        binding.durations.push_back((*found)->getDuration());
    }
    return binding;
}

// The transform and the visibility of a node take the values that the timeline read, and a property of a component reads its keys for the kind of the property.
TimelinePlayer3D::PropertyBinding TimelinePlayer3D::bindProperty(const Timeline3D::PropertyTrack& track) const {
    PropertyBinding binding{.node = findNode(track.node)};
    if (track.target != Timeline3D::Target::Component) {
        for (const Timeline3D::Key& key : track.keys) {
            binding.values.push_back(Timeline3D::readNodeValue(track.target, core::JsonReader(key.value, "timeline")));
        }
        return binding;
    }

    binding.component = findComponent(binding.node, track.component, "a track");
    const core::TypeDescriptor::Property* property = binding.component.getType()->getValues().findProperty(track.property);
    if (property == nullptr || property->isReadOnly()) {
        throw std::invalid_argument("The \"" + track.component + "\" component has no property \"" + track.property + "\" that the timeline can write.");
    }

    const core::Variant::Kind kind = property->getKind();
    const bool travels = core::VariantMath::isAnimatable(kind) && kind != core::Variant::Kind::String && !property->isEnum();
    for (const Timeline3D::Key& key : track.keys) {
        if (!travels && key.interpolation != animation::Interpolation::Step) {
            throw std::invalid_argument("The property \"" + track.property + "\" of the \"" + track.component + "\" component holds values that do not travel between keys. Give its keys the interpolation \"step\".");
        }

        binding.values.push_back(nodes::PropertyJson::read(track.component, *property, key.value));
    }

    binding.travel = kind == core::Variant::Kind::Integer ? core::VariantMath::Interpolation::Integer : core::VariantMath::Interpolation::Linear;
    return binding;
}

// A shorter sequence moves the time to its end, and the player keeps whether it finished.
void TimelinePlayer3D::follow() {
    silenceSounds();
    bindings = std::move(*checked);
    checked.reset();
    animation::Playhead::State state = playhead.save();
    const float duration = timeline->getDuration();
    state.duration = duration;
    state.phase = std::min(state.phase, state.loop == animation::Loop::PingPong ? 2.0F * duration : duration);
    playhead.restore(state);
    stopSounds();
    show(false);
}

void TimelinePlayer3D::setTime(float value) {
    if (!(value >= 0.0F && value <= timeline->getDuration())) {
        throw std::invalid_argument(std::format("The time of a timeline player must lie within its timeline, from 0 to {} seconds.", timeline->getDuration()));
    }

    playhead.setTime(value);
    stopSounds();
    show(false);
}

void TimelinePlayer3D::setSpeed(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed of a timeline player must be a finite number.");
    }

    playhead.setSpeed(value);
}

void TimelinePlayer3D::play() {
    if (playhead.isFinished()) {
        playhead.start(timeline->getDuration());
        stopSounds();
        show(false);
    }

    paused = false;
}

void TimelinePlayer3D::pause() {
    paused = true;
    stopSounds();
}

void TimelinePlayer3D::stop() {
    paused = true;
    playhead.start(timeline->getDuration());
    stopSounds();
    show(false);
}

nodes3d::Node3D TimelinePlayer3D::getCamera() const {
    const std::span<const Timeline3D::CameraCut> cuts = timeline->getCameras();
    if (cuts.empty()) {
        return {};
    }

    const auto after = std::ranges::upper_bound(cuts, playhead.getTime(), {}, &Timeline3D::CameraCut::time);
    const std::size_t index = after == cuts.begin() ? 0 : static_cast<std::size_t>(after - cuts.begin()) - 1;
    return bindings.cameras[index];
}

void TimelinePlayer3D::update(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The time step of a timeline player must be a finite number of zero or more seconds.");
    }
    if (emitting) {
        throw std::logic_error("A listener of a timeline player cannot update the player that called it.");
    }
    if (!isMoving()) {
        return;
    }

    const float before = playhead.getTime();
    const bool completes = playhead.move(deltaSeconds * playhead.getSpeed(), timeline->getEvents());
    const double wraps = playhead.getWraps();
    const bool forward = wraps > 0.0 || (wraps == 0.0 && playhead.getSpeed() > 0.0F && playhead.getTime() >= before);
    show(forward);
    report(completes);
}

void TimelinePlayer3D::show(bool forward) {
    const float time = playhead.getTime();
    showClips(time);
    showSounds(time, forward);
    showProperties(time);
}

// Each animator shows the segment at the time, the first one before it starts and the last pose of a segment after it ends, at the time of the clip that the offset and the speed of the segment give, wrapped around the ends of the clip, where a time on an end shows the end of the clip.
void TimelinePlayer3D::showClips(float time) {
    const std::span<const Timeline3D::ClipTrack> tracks = timeline->getClips();
    for (ClipBinding& binding : bindings.clips) {
        const std::vector<Timeline3D::ClipSegment>& segments = tracks[binding.track].segments;
        if (segments.empty()) {
            continue;
        }

        const auto after = std::ranges::upper_bound(segments, time, {}, &Timeline3D::ClipSegment::start);
        const std::size_t index = after == segments.begin() ? 0 : static_cast<std::size_t>(after - segments.begin()) - 1;
        const Timeline3D::ClipSegment& segment = segments[index];
        const float inside = std::clamp(time - segment.start, 0.0F, segment.duration);
        const float length = binding.durations[index];
        const float played = segment.offset + inside * segment.speed;
        float clipTime = 0.0F;
        if (length > 0.0F) {
            clipTime = played - length * std::floor(played / length);
            if (clipTime == 0.0F && played != 0.0F) {
                clipTime = played > 0.0F ? length : 0.0F;
            }
        }

        if (binding.animator.getClip() != segment.clip) {
            binding.animator.setClip(segment.clip);
        }
        if (!binding.animator.isPaused()) {
            binding.animator.setPaused(true);
        }
        binding.animator.setTime(std::clamp(clipTime, 0.0F, length));
    }
}

// A sound starts once the time moves forward into its segment from outside it, and a time set or a move backward into a segment keeps it silent until the time leaves the segment.
void TimelinePlayer3D::showSounds(float time, bool forward) {
    const std::span<const Timeline3D::SoundSegment> segments = timeline->getSounds();
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const Timeline3D::SoundSegment& segment = segments[index];
        SoundBinding& binding = bindings.sounds[index];
        const bool inside = time >= segment.start && time < segment.start + segment.duration;
        if (!inside) {
            if (binding.state == SoundState::Playing) {
                binding.component.set("playing", core::Variant::fromBool(false));
            }
            binding.state = SoundState::Waiting;
            continue;
        }

        if (binding.state != SoundState::Waiting) {
            continue;
        }
        if (!forward && time > segment.start) {
            binding.state = SoundState::Passed;
            continue;
        }
        if (!forward) {
            continue;
        }

        if (!segment.sound.empty() && binding.component.get("sound").getString() != segment.sound) {
            binding.component.set("sound", core::Variant::fromString(segment.sound));
        }
        binding.component.set("playing", core::Variant::fromBool(false));
        binding.component.set("playing", core::Variant::fromBool(true));
        binding.state = SoundState::Playing;
    }
}

// A sound that the time is inside keeps silent until the time leaves its segment, since a sound of a node starts from its beginning.
void TimelinePlayer3D::stopSounds() {
    silenceSounds();
    const float time = playhead.getTime();
    const std::span<const Timeline3D::SoundSegment> segments = timeline->getSounds();
    for (std::size_t index = 0; index < segments.size(); ++index) {
        SoundBinding& binding = bindings.sounds[index];
        const Timeline3D::SoundSegment& segment = segments[index];
        const bool passed = time > segment.start && time < segment.start + segment.duration;
        binding.state = passed ? SoundState::Passed : SoundState::Waiting;
    }
}

void TimelinePlayer3D::silenceSounds() {
    for (SoundBinding& binding : bindings.sounds) {
        if (binding.state == SoundState::Playing && binding.component.isValid()) {
            binding.component.set("playing", core::Variant::fromBool(false));
        }
    }
}

// A track holds its first value before its first key and its last value after its last key, and writes only where the key or the share of the way to the next key changed.
void TimelinePlayer3D::showProperties(float time) {
    const std::span<const Timeline3D::PropertyTrack> tracks = timeline->getProperties();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Timeline3D::PropertyTrack& track = tracks[index];
        PropertyBinding& binding = bindings.properties[index];
        const auto after = std::ranges::upper_bound(track.keys, time, {}, &Timeline3D::Key::time);
        const std::size_t key = after == track.keys.begin() ? 0 : static_cast<std::size_t>(after - track.keys.begin()) - 1;
        const Timeline3D::Key& from = track.keys[key];
        const bool travels = key + 1 < track.keys.size() && time > from.time && from.interpolation == animation::Interpolation::Linear;
        const float share = travels ? math::Easing::apply(from.ease, (time - from.time) / (track.keys[key + 1].time - from.time)) : 0.0F;
        if (binding.writtenKey == key && binding.writtenShare == share) {
            continue;
        }

        const core::Variant value = travels ? core::VariantMath::mix(binding.values[key], binding.values[key + 1], share, binding.travel) : binding.values[key];
        switch (track.target) {
        case Timeline3D::Target::Position:
            binding.node.setPosition(value.getVec3());
            break;
        case Timeline3D::Target::Rotation:
            binding.node.setRotation(value.getQuat());
            break;
        case Timeline3D::Target::Scale:
            binding.node.setScale(value.getVec3());
            break;
        case Timeline3D::Target::Visible:
            binding.node.setVisible(value.getBool());
            break;
        case Timeline3D::Target::Component:
            binding.component.set(track.property, value);
            break;
        }
        binding.writtenKey = key;
        binding.writtenShare = share;
    }
}

void TimelinePlayer3D::report(bool completes) {
    emitting = true;
    try {
        const std::span<const animation::Event> events = timeline->getEvents();
        for (const std::size_t index : playhead.getPassed()) {
            eventFired.emit(events[index]);
        }
        if (completes) {
            completed.emit(animation::Event{.time = playhead.getTime(), .name = timeline->getName()});
        }
    } catch (...) {
        emitting = false;
        throw;
    }
    emitting = false;
}

} // namespace haylen::animation3d
