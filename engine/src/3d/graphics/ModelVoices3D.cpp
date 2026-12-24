#include "3d/graphics/ModelVoices3D.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "audio/SoundGraphRenderer.hpp"
#include "audio/SoundGraphSet.hpp"
#include "audio/SoundGraphState.hpp"
#include "audio/SoundGraphStream.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The app may hold the sounds of a copy past the end of the mixer, which they then reach no more.
ModelVoices3D::~ModelVoices3D() {
    for (auto& [root, copy] : copies) {
        stopVoices(copy);
        copy.sounds->mixer = {};
    }
}

void ModelVoices3D::place(const Model3D& model, const nodes3d::Node3D& root, std::span<const nodes3d::Node3D> nodes, std::size_t scene) {
    const ModelRoot3D key = ModelRoot3D::of(root);
    const auto held = copies.find(key);
    if (held != copies.end()) {
        stopVoices(held->second);
    }

    const std::shared_ptr<const ModelData3D::Sounds>& sounds = model.getSounds();
    if (!sounds) {
        copies.erase(key);
        return;
    }

    if (held != copies.end()) {
        held->second.sounds->take(sounds);
    }

    Copy& copy = held != copies.end() ? held->second : copies.emplace(key, Copy{.root = root, .sounds = std::make_shared<ModelSounds3D>(sounds, mixer)}).first->second;
    if (!mixer.isPresent()) {
        return;
    }

    for (const std::size_t emitter : model.getScenes()[scene].emitters) {
        addVoice(copy, emitter, std::nullopt);
    }

    for (const std::size_t emitter : sounds->everywhere) {
        addVoice(copy, emitter, std::nullopt);
    }

    const std::span<const ModelData3D::Node> files = model.getNodes();
    for (std::size_t node = 0; node < files.size() && node < nodes.size(); ++node) {
        if (files[node].emitter && nodes[node].isValid()) {
            addVoice(copy, *files[node].emitter, nodes[node]);
        }
    }
}

void ModelVoices3D::addVoice(Copy& copy, std::size_t emitter, const std::optional<nodes3d::Node3D>& node) const {
    const ModelData3D::Sounds& sounds = *copy.sounds->model;
    const std::uint32_t rate = mixer.getFormat().sampleRate;
    const audio::SoundGraphRenderer feeds(*sounds.set, emitter, rate);
    if (feeds.getSources().empty() && !feeds.hasOscillator()) {
        return;
    }

    Voice voice{.emitter = emitter, .node = node, .sound = audio::SoundObject(audio::SoundGraphStream::makeSound(copy.sounds->state, emitter, rate)), .oscillates = feeds.hasOscillator()};
    voice.sources.assign(feeds.getSources().begin(), feeds.getSources().end());
    voice.priority = voice.sources.empty() ? audio::Mixer::kDefaultPriority : std::uint8_t{0};
    for (const std::size_t source : voice.sources) {
        voice.priority = std::max(voice.priority, sounds.sources[source].priority);
    }

    copy.voices.push_back(std::move(voice));
}

void ModelVoices3D::stopVoices(Copy& copy) const {
    for (const Voice& voice : copy.voices) {
        if (voice.handle) {
            mixer.stop(*voice.handle, 0.0F);
        }
    }

    copy.voices.clear();
}

void ModelVoices3D::update() {
    // clang-format off
    std::erase_if(copies, [this](auto& entry) {
        Copy& copy = entry.second;
        if (copy.root.isValid()) {
            return false;
        }

        stopVoices(copy);
        return true;
    });
    // clang-format on

    for (auto& [root, copy] : copies) {
        for (Voice& voice : copy.voices) {
            updateVoice(copy, voice);
        }
    }
}

// A voice that ended starts again only once something played one of its sources since, so one that made room for a voice of a higher priority stays silent.
void ModelVoices3D::updateVoice(const Copy& copy, Voice& voice) const {
    const nodes3d::Node3D& holder = voice.node ? *voice.node : copy.root;
    const bool enabled = holder.isValid() && holder.isWorldEnabled();
    if (!voice.handle || !mixer.isActive(*voice.handle)) {
        voice.handle.reset();
        if (enabled) {
            startVoice(copy, voice);
        }

        return;
    }

    if (voice.paused == enabled) {
        voice.paused = !enabled;
        if (enabled) {
            mixer.resume(*voice.handle);
        } else {
            mixer.pause(*voice.handle);
        }
    }

    const ModelSounds3D& sounds = *copy.sounds;
    const float volume = sounds.model->emitters[voice.emitter].gain * sounds.volume;
    if (volume != voice.volume) {
        voice.volume = volume;
        mixer.setVolume(*voice.handle, volume);
    }

    if (sounds.busHandle != voice.bus) {
        voice.bus = sounds.busHandle;
        mixer.setVoiceBus(*voice.handle, voice.bus);
    }

    if (enabled && voice.node && sounds.model->emitters[voice.emitter].place) {
        mixer.setEmitter(*voice.handle, audio::MixerValues::fromEmitter(makeEmitter(copy, voice)));
    }
}

void ModelVoices3D::startVoice(const Copy& copy, Voice& voice) const {
    const ModelSounds3D& sounds = *copy.sounds;
    std::uint64_t plays = 0;
    bool feeds = voice.oscillates;
    for (const std::size_t index : voice.sources) {
        const audio::SoundGraphState::Source source = sounds.state->getSource(index);
        plays += source.plays;
        feeds = feeds || source.status == audio::SoundGraphState::Status::Playing;
    }

    if (!feeds || voice.plays == plays) {
        return;
    }

    // The bus may have left the mixer since the last voice started, or come back as another one of its name.
    copy.sounds->busHandle = sounds.findBus(sounds.bus);
    const ModelData3D::Sounds::Emitter& emitter = sounds.model->emitters[voice.emitter];
    audio::MixerClient::PlayOptions options = audio::MixerValues::makePlayOptions(sounds.busHandle);
    options.volume = emitter.gain * sounds.volume;
    options.priority = voice.priority;
    if (voice.node && emitter.place) {
        options.positional = true;
        options.emitter = audio::MixerValues::fromEmitter(makeEmitter(copy, voice));
    }

    voice.handle = mixer.play(voice.sound.getClient(), options);
    voice.plays = plays;
    voice.volume = options.volume;
    voice.bus = options.bus;
    voice.paused = false;
}

// An emitter of glTF faces along the negative `z` axis of its node, as the emitters of the mixer face forward.
audio::Emitter ModelVoices3D::makeEmitter(const Copy& copy, const Voice& voice) {
    audio::Emitter emitter = *copy.sounds->model->emitters[voice.emitter].place;
    emitter.position = voice.node->getWorldPosition();
    emitter.direction = voice.node->getWorldRotation().rotate(math::Vec3::forward());
    return emitter;
}

std::shared_ptr<ModelSounds3D> ModelVoices3D::getSounds(const ModelRoot3D& root) const {
    const auto found = copies.find(root);
    return found != copies.end() ? found->second.sounds : nullptr;
}

bool ModelVoices3D::holds(const audio::SoundGraphState& state, const gltf::GltfAnimationPointer3D& pointer) noexcept {
    const audio::SoundGraphSet& set = state.getSet();
    if (pointer.object == gltf::GltfAnimationPointer3D::Object::AudioSource) {
        return pointer.index < set.sources.size();
    }

    return pointer.graph < set.graphs.size() && pointer.index < set.graphs[pointer.graph].nodes.size();
}

float ModelVoices3D::read(const ModelRoot3D& root, const gltf::GltfAnimationPointer3D& pointer) const {
    using Property = gltf::GltfAnimationPointer3D::Property;
    const std::shared_ptr<ModelSounds3D> sounds = getSounds(root);
    if (!sounds || !holds(*sounds->state, pointer)) {
        return 0.0F;
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::AudioNode) {
        const audio::SoundGraphState::Parameters node = sounds->state->getParameters({.graph = pointer.graph, .node = pointer.index});
        switch (pointer.property) {
        case Property::AudioBypass:
            return node.bypass ? 1.0F : 0.0F;
        case Property::AudioDelayTime:
            return node.delayTime;
        case Property::AudioFrequency:
            return node.frequency;
        case Property::AudioQualityFactor:
            return node.qualityFactor;
        case Property::AudioDetune:
            return node.detune;
        default:
            return node.gain;
        }
    }

    const audio::SoundGraphSet::Playback playback = sounds->state->getSource(pointer.index).playback;
    switch (pointer.property) {
    case Property::AudioLoopStart:
        return playback.loopStart;
    case Property::AudioLoopEnd:
        return playback.loopEnd;
    case Property::AudioOffset:
        return playback.offset;
    case Property::AudioWhen:
        return playback.when;
    case Property::AudioDuration:
        return playback.duration.value_or(0.0F);
    default:
        return playback.playbackRate;
    }
}

// The gain of a shelf or a peak filter counts in decibels and a detune in cents, which both go below 0.
bool ModelVoices3D::write(const ModelRoot3D& root, const gltf::GltfAnimationPointer3D& pointer, float value) {
    using Property = gltf::GltfAnimationPointer3D::Property;
    const std::shared_ptr<ModelSounds3D> sounds = getSounds(root);
    const bool negative = pointer.property == Property::AudioDetune || pointer.property == Property::AudioGain;
    if (!sounds || !holds(*sounds->state, pointer) || !std::isfinite(value) || (value < 0.0F && !negative)) {
        return false;
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::AudioNode) {
        const audio::SoundGraphState::NodePlace place{.graph = pointer.graph, .node = pointer.index};
        audio::SoundGraphState::Parameters node = sounds->state->getParameters(place);
        switch (pointer.property) {
        case Property::AudioBypass:
            node.bypass = value >= 0.5F;
            break;
        case Property::AudioDelayTime:
            node.delayTime = value;
            break;
        case Property::AudioFrequency:
            node.frequency = value;
            break;
        case Property::AudioQualityFactor:
            node.qualityFactor = value;
            break;
        case Property::AudioDetune:
            node.detune = value;
            break;
        default:
            node.gain = value;
            break;
        }

        sounds->state->setParameters(place, node);
        return true;
    }

    audio::SoundGraphSet::Playback playback = sounds->state->getSource(pointer.index).playback;
    switch (pointer.property) {
    case Property::AudioLoopStart:
        playback.loopStart = value;
        break;
    case Property::AudioLoopEnd:
        playback.loopEnd = value;
        break;
    case Property::AudioOffset:
        playback.offset = value;
        break;
    case Property::AudioWhen:
        playback.when = value;
        break;
    case Property::AudioDuration:
        playback.duration = value;
        break;
    default:
        playback.playbackRate = value;
        break;
    }

    sounds->state->setPlayback(pointer.index, playback);
    return true;
}

} // namespace haylen::graphics3d
