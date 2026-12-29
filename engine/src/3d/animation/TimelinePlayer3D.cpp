#include "haylen/3d/animation/TimelinePlayer3D.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/nodes/SoundComponent3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PropertyJson.hpp"

namespace haylen::animation3d {

void TimelinePlayer3D::describe(core::TypeBuilder<TimelinePlayer3D>& type) {
    type.name("TimelinePlayer3D");
}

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
    show();
    shownCamera = getCamera();
    // clang-format off
    static_cast<void>(timeline->onChecking([this](const Timeline3D& fresh) {
        if (showing) {
            throw std::logic_error("The timeline \"" + timeline->getName() + "\" cannot be replaced while one of its players shows it. Replace it once the update of the player ended.");
        }

        // A player whose root is gone shows nothing any more, so it holds back no change of the sequence that other players share.
        checked = root.isValid() ? bind(fresh) : Bindings{};
    }, {.owner = following.getLifetime()}));
    // clang-format on
    static_cast<void>(timeline->onReplaced([this] { follow(); }, {.owner = following.getLifetime()}));
    static_cast<void>(timeline->onFollowed([this] { reportCamera(); }, {.owner = following.getLifetime()}));
}

TimelinePlayer3D::~TimelinePlayer3D() {
    try {
        stopSounds();
    } catch (const std::exception& error) {
        core::Log::error("A timeline player ended and could not stop a sound that it played: {}", core::ExceptionText::describe(error));
    }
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
        const std::size_t index = found.properties.size();
        const PropertyBinding& binding = found.properties.emplace_back(bindProperty(track));
        if (track.target != Timeline3D::Target::Component) {
            continue;
        }

        const auto sharing = std::ranges::find(found.components, binding.component, &ComponentBinding::component);
        ComponentBinding& target = sharing != found.components.end() ? *sharing : found.components.emplace_back(ComponentBinding{.component = binding.component});
        target.tracks.push_back(index);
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
    const std::shared_ptr<const nodes::ComponentType> found = types->find(core::BuiltInName::write(type));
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
        throw std::invalid_argument("The \"" + track.component + "\" component has no property \"" + track.property + "\" that the timeline can write." + core::SimilarName::ask(track.property, binding.component.getType()->getValues().getProperties(), [](const core::TypeDescriptor::Property& known) { return !known.isReadOnly() ? std::string_view(known.getName()) : std::string_view(); }));
    }

    binding.property = property;
    const core::Variant::Kind kind = property->getKind();
    const bool travels = core::VariantMath::isAnimatable(kind) && kind != core::Variant::Kind::String && !property->isEnum();
    for (const Timeline3D::Key& key : track.keys) {
        binding.values.push_back(nodes::PropertyJson::read(track.component, *property, key.value));
    }

    // No value lies between a number and infinity, so a key without end takes a step to the next key and is reached by one.
    for (std::size_t index = 0; index < track.keys.size(); ++index) {
        const bool endless = isEndless(binding.values[index]) || (index + 1 < binding.values.size() && isEndless(binding.values[index + 1]));
        if ((!travels || endless) && track.keys[index].interpolation != animation::Interpolation::Step) {
            throw std::invalid_argument("The property \"" + track.property + "\" of the \"" + track.component + "\" component holds values that do not travel between keys. Give its keys the interpolation \"step\".");
        }
    }

    binding.travel = kind == core::Variant::Kind::Integer ? core::VariantMath::Interpolation::Integer : core::VariantMath::Interpolation::Linear;
    return binding;
}

bool TimelinePlayer3D::isEndless(const core::Variant& value) {
    using Kind = core::Variant::Kind;
    switch (value.getKind()) {
    case Kind::Number:
        return !std::isfinite(value.getNumber());
    case Kind::Vec2:
        return !value.getVec2().isFinite();
    case Kind::Vec3:
        return !value.getVec3().isFinite();
    case Kind::Vec4:
        return !value.getVec4().isFinite();
    case Kind::Dvec3:
        return !value.getDVec3().isFinite();
    case Kind::Quat: {
        const math::Quat rotation = value.getQuat();
        return !math::Vec4(rotation.x, rotation.y, rotation.z, rotation.w).isFinite();
    }
    default:
        return false;
    }
}

// A shorter sequence moves the time to its end, and the player keeps whether it finished.
void TimelinePlayer3D::follow() {
    stopSounds();
    bindings = std::move(*checked);
    checked.reset();
    animation::Playhead::State state = playhead.save();
    const float duration = timeline->getDuration();
    state.duration = duration;
    state.phase = std::min(state.phase, state.loop == animation::Loop::PingPong ? 2.0F * duration : duration);
    playhead.restore(state);
    if (root.isValid()) {
        show();
    }
}

void TimelinePlayer3D::setTime(float value) {
    if (!(value >= 0.0F && value <= timeline->getDuration())) {
        throw std::invalid_argument(std::format("The time of a timeline player must lie within its timeline, from 0 to {} seconds.", timeline->getDuration()));
    }

    playhead.setTime(value);
    stopSounds();
    show();
    reportCamera();
}

void TimelinePlayer3D::setSpeed(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed of a timeline player must be a finite number.");
    }

    playhead.setSpeed(value);
}

void TimelinePlayer3D::play() {
    paused = false;
    if (playhead.isFinished()) {
        playhead.start(timeline->getDuration());
        stopSounds();
        show();
        reportCamera();
    }
}

void TimelinePlayer3D::pause() {
    paused = true;
    stopSounds();
}

void TimelinePlayer3D::stop() {
    paused = true;
    playhead.start(timeline->getDuration());
    stopSounds();
    show();
    reportCamera();
}

nodes3d::Node3D TimelinePlayer3D::getCamera() const {
    const std::span<const Timeline3D::CameraCut> cuts = timeline->getCameras();
    if (cuts.empty() || !root.isValid()) {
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
        stopSounds();
        return;
    }

    const float moved = deltaSeconds * playhead.getSpeed();
    const bool completes = playhead.move(moved, timeline->getEvents());
    show();
    playSounds(moved, playhead.getWraps() != 0.0);
    report(completes);
}

// The clip that an animator starts may key a track of a plugin, which may run code of the app while it tells its rest.
void TimelinePlayer3D::show() {
    if (!root.isValid()) {
        throw std::logic_error("The root node of the timeline player was destroyed, so the player has no nodes to show the sequence on.");
    }

    const float time = playhead.getTime();
    const bool nested = std::exchange(showing, true);
    try {
        showClips(time);
        showProperties(time);
    } catch (...) {
        showing = nested;
        throw;
    }
    showing = nested;
}

// A time on an end of the clip shows the end of the clip, and the time wraps around the ends past them.
float TimelinePlayer3D::findClipTime(const Timeline3D::ClipSegment& segment, float length, float time) noexcept {
    if (!(length > 0.0F)) {
        return 0.0F;
    }

    const float inside = std::clamp(time - segment.start, 0.0F, segment.duration);
    const float played = segment.offset + (inside * segment.speed);
    const float wrapped = played - (length * std::floor(played / length));
    if (wrapped == 0.0F && played > 0.0F) {
        return length;
    }

    return std::clamp(wrapped, 0.0F, length);
}

// Each animator shows the segment at the time, the first one before it starts and the last pose of a segment after it ends, and crossfades into it over its overlap with the segment before it. The animator plays no clip on by itself, so it shows what the sequence shows until the next update.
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
        const float clipTime = findClipTime(segment, binding.durations[index], time);
        Animator3D& animator = binding.animator;
        const Timeline3D::ClipSegment* previous = index > 0 ? &segments[index - 1] : nullptr;
        const float previousEnd = previous != nullptr ? previous->start + previous->duration : 0.0F;
        if (previous != nullptr && time < previousEnd) {
            animator.crossfade(segment.clip, {.seconds = previousEnd - segment.start, .curve = segment.ease, .elapsed = time - segment.start, .time = clipTime, .from = previous->clip, .fromTime = findClipTime(*previous, binding.durations[index - 1], time)});
        } else {
            if (animator.getClip() != segment.clip || animator.isCrossfading()) {
                animator.crossfade(segment.clip, {});
            }
            animator.setTime(clipTime);
        }

        if (!animator.isPaused()) {
            animator.setPaused(true);
        }
    }
}

// A sequence that turns at its ends plays backward in the second half of its cycle.
bool TimelinePlayer3D::isForward() const noexcept {
    const bool returning = playhead.getLoop() == animation::Loop::PingPong && playhead.save().phase > playhead.getDuration();
    return (playhead.getSpeed() > 0.0F) != returning;
}

// The sounds that end stop before the others start, since the segments of one node share its component.
void TimelinePlayer3D::playSounds(float moved, bool wrapped) {
    const float time = playhead.getTime();
    const bool sounds = isForward() && !playhead.isFinished();
    const std::span<const Timeline3D::SoundSegment> segments = timeline->getSounds();
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const float inside = time - segments[index].start;
        if (!sounds || wrapped || inside < 0.0F || inside >= segments[index].duration) {
            stopSound(bindings.sounds[index]);
        }
    }
    if (!sounds) {
        return;
    }

    for (std::size_t index = 0; index < segments.size(); ++index) {
        const float inside = time - segments[index].start;
        if (!bindings.sounds[index].playing && inside >= 0.0F && inside < segments[index].duration) {
            startSound(segments[index], bindings.sounds[index], inside > std::abs(moved) ? inside : 0.0F);
        }
    }
}

// A sound whose start the time passed in this update plays from the offset of its segment, so the frame that starts it cuts nothing off its beginning, and one that the time entered further in plays from the point that it would have reached at its pitch.
// The component stops first, so it holds the sound and the start of the app again when an earlier segment or another player lent it others.
void TimelinePlayer3D::startSound(const Timeline3D::SoundSegment& segment, SoundBinding& binding, float inside) {
    nodes::Component& component = binding.component;
    component.set("playing", core::Variant::fromBool(false));
    binding.held = readSound(component);
    nodes3d::SoundComponent3D::HeldSound held;
    if (const auto sound = nodes3d::SoundComponent3D::find(component)) {
        held = sound->pool.getHeldSound(sound->index);
    }

    if (!segment.sound.empty() && binding.held.path != segment.sound) {
        component.set("sound", core::Variant::fromString(segment.sound));
    }

    const double pitch = component.get("pitch").getNumber();
    component.set("startAt", core::Variant::fromNumber(segment.offset + (inside * pitch)));
    component.set("playing", core::Variant::fromBool(true));
    binding.lent = readSound(component);
    binding.playing = true;
    if (const auto sound = nodes3d::SoundComponent3D::find(component)) {
        sound->pool.lend(sound->index, std::move(held));
        binding.stops = sound->pool.getStops(sound->index);
    }
}

// A sound of the engine takes the sound and the start of the app back as it stops, and one that another player or the app began again since is theirs and plays on. A type of a plugin that takes the place of the sounds of the engine tells nothing of this, so its sounds always stop and get both back here.
void TimelinePlayer3D::stopSound(SoundBinding& binding) {
    if (!binding.playing) {
        return;
    }

    binding.playing = false;
    nodes::Component& component = binding.component;
    if (!component.isValid()) {
        return;
    }

    if (const auto sound = nodes3d::SoundComponent3D::find(component)) {
        if (sound->pool.getStops(sound->index) == binding.stops) {
            component.set("playing", core::Variant::fromBool(false));
        }
        return;
    }

    component.set("playing", core::Variant::fromBool(false));
    const HeldSound now = readSound(component);
    if (now.path == binding.lent.path) {
        component.set("sound", core::Variant::fromString(binding.held.path));
    }
    if (now.startAt == binding.lent.startAt) {
        component.set("startAt", core::Variant::fromNumber(binding.held.startAt));
    }
}

TimelinePlayer3D::HeldSound TimelinePlayer3D::readSound(const nodes::Component& component) {
    return {.path = std::string(component.get("sound").getString()), .startAt = static_cast<float>(component.get("startAt").getNumber())};
}

void TimelinePlayer3D::stopSounds() {
    for (SoundBinding& binding : bindings.sounds) {
        stopSound(binding);
    }
}

// A track holds its first value before its first key and its last value after its last key, and writes only where the key or the share of the way to the next key changed.
void TimelinePlayer3D::showProperties(float time) {
    const std::span<const Timeline3D::PropertyTrack> tracks = timeline->getProperties();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Timeline3D::PropertyTrack& track = tracks[index];
        PropertyBinding& binding = bindings.properties[index];
        const KeyPlace place = findPlace(track, time);
        if (track.target == Timeline3D::Target::Component || binding.written == place) {
            continue;
        }

        const core::Variant value = readValue(binding, place);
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
            break;
        }
        binding.written = place;
    }

    for (const ComponentBinding& target : bindings.components) {
        showComponent(target, time);
    }
}

// Two properties that bound each other, such as the angles of a cone, may pass through a pair that does not go together while only one of them is written, so the component checks its values once all of them are there. That check may run code of the app, which may move this player, so the writes stay out of its reach.
void TimelinePlayer3D::showComponent(const ComponentBinding& target, float time) {
    const std::span<const Timeline3D::PropertyTrack> tracks = timeline->getProperties();
    std::vector<PropertyWrite> taken = std::exchange(writes, {});
    taken.clear();
    for (const std::size_t index : target.tracks) {
        PropertyBinding& binding = bindings.properties[index];
        const KeyPlace place = findPlace(tracks[index], time);
        if (binding.written != place) {
            taken.push_back({.binding = &binding, .place = place});
        }
    }
    if (taken.empty()) {
        writes = std::move(taken);
        return;
    }

    core::FrameThread::check("The nodes of a scene change");
    const nodes::Node& owner = target.component.getNode();
    const core::TypeDescriptor& fields = target.component.getType()->getValues();
    const nodes::ComponentStore::Place found = owner.getTree().getComponents().locate(owner, *target.component.getType());
    void* object = found.pool.getValues(found.index);
    for (PropertyWrite& write : taken) {
        write.previous = fields.read(object, *write.binding->property);
    }

    try {
        for (const PropertyWrite& write : taken) {
            fields.write(object, *write.binding->property, readValue(*write.binding, write.place));
        }
        found.pool.apply(found.index);
    } catch (...) {
        for (const PropertyWrite& write : taken) {
            fields.write(object, *write.binding->property, write.previous);
        }
        found.pool.apply(found.index);
        throw;
    }

    for (const PropertyWrite& write : taken) {
        write.binding->written = write.place;
    }
    writes = std::move(taken);
}

TimelinePlayer3D::KeyPlace TimelinePlayer3D::findPlace(const Timeline3D::PropertyTrack& track, float time) {
    const auto after = std::ranges::upper_bound(track.keys, time, {}, &Timeline3D::Key::time);
    const std::size_t key = after == track.keys.begin() ? 0 : static_cast<std::size_t>(after - track.keys.begin()) - 1;
    const Timeline3D::Key& from = track.keys[key];
    const bool travels = key + 1 < track.keys.size() && time > from.time && from.interpolation == animation::Interpolation::Linear;
    return {.key = key, .share = travels ? math::Easing::apply(from.ease, (time - from.time) / (track.keys[key + 1].time - from.time)) : 0.0F};
}

core::Variant TimelinePlayer3D::readValue(const PropertyBinding& binding, const KeyPlace& place) {
    return place.share != 0.0F ? core::VariantMath::mix(binding.values[place.key], binding.values[place.key + 1], place.share, binding.travel) : binding.values[place.key];
}

void TimelinePlayer3D::report(bool completes) {
    // A listener may set the time, stop the player or replace the sequence, so the events and the end stay those of the update, copied before the first listener runs.
    const float end = playhead.getTime();
    const std::span<const std::size_t> passed = playhead.getPassed();
    const std::size_t count = passed.size();
    if (reporting.size() < count) {
        reporting.resize(count);
    }
    for (std::size_t index = 0; index < count; ++index) {
        reporting[index] = timeline->getEvents()[passed[index]];
    }
    if (completes) {
        ending = {.time = end, .name = timeline->getName()};
    }

    emitting = true;
    try {
        reportCamera();
        for (std::size_t index = 0; index < count; ++index) {
            eventFired.emit(reporting[index]);
        }
        if (completes) {
            completed.emit(ending);
        }
    } catch (...) {
        emitting = false;
        throw;
    }
    emitting = false;
}

// A listener that moves the time while it hears a change leaves the change that it makes to this report.
void TimelinePlayer3D::reportCamera() {
    if (cuttingCamera || !root.isValid()) {
        return;
    }

    cuttingCamera = true;
    try {
        for (nodes3d::Node3D camera = getCamera(); camera != shownCamera; camera = getCamera()) {
            shownCamera = camera;
            cameraCut.emit({.time = playhead.getTime(), .camera = std::move(camera)});
        }
    } catch (...) {
        cuttingCamera = false;
        throw;
    }
    cuttingCamera = false;
}

} // namespace haylen::animation3d
