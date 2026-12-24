#include "3d/nodes/SoundComponent3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "audio/SoundData.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::nodes3d {

SoundComponent3D::SoundComponent3D(core::TypeRegistry& types, audio::MixerClient sound, assets::Manager& manager) : ComponentType(types.add<Settings>()), mixer(sound), assets(manager) {}

void SoundComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("SoundComponent3D");
    type.defaults();
    type.field<&Settings::sound>("sound", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::bus>("bus", {.flags = saved});
    type.field<&Settings::volume>("volume", {.flags = saved});
    type.field<&Settings::pitch>("pitch", {.flags = saved});
    type.field<&Settings::loop>("loop", {.flags = saved});
    type.field<&Settings::playing>("playing", {.flags = saved});
    type.field<&Settings::startAt>("startAt", {.flags = saved, .unit = "seconds"});
    type.field<&Settings::innerAngle>("innerAngle", {.flags = saved, .unit = "radians"});
    type.field<&Settings::outerAngle>("outerAngle", {.flags = saved, .unit = "radians"});
    type.field<&Settings::outerGain>("outerGain", {.flags = saved});
    type.field<&Settings::outerHighGain>("outerHighGain", {.flags = saved});
    type.field<&Settings::doppler>("doppler", {.flags = saved});
}

std::unique_ptr<nodes::ComponentPool> SoundComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this, mixer, assets);
}

std::optional<SoundComponent3D::Place> SoundComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    auto* pool = dynamic_cast<Pool*>(&place.pool);
    return pool != nullptr ? std::optional(Place{.pool = *pool, .index = place.index}) : std::nullopt;
}

SoundComponent3D::Pool::Pool(const SoundComponent3D& soundType, audio::MixerClient sound, assets::Manager& manager) : ComponentPool(soundType), mixer(sound), assets(manager) {}

SoundComponent3D::Pool::~Pool() {
    for (Entry& entry : entries) {
        stopVoice(entry);
    }
}

void SoundComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = Node3D::from(node)});
}

void SoundComponent3D::Pool::remove(std::size_t index) {
    stopVoice(entries[index]);
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void SoundComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    audio::Sound sound = entry.sound;
    if (settings.sound != entry.soundPath) {
        sound = settings.sound.empty() ? audio::Sound{} : audio::Sound(assets.load<std::shared_ptr<audio::SoundData>>("sound", settings.sound));
    }

    const HaylenHandle bus = findBus(settings.bus);
    audio::Mixer::requirePlayOptions({.volume = settings.volume, .pitch = settings.pitch, .loop = settings.loop, .startAt = settings.startAt, .emitter = makeEmitter(entry)});

    const bool changed = settings.sound != entry.soundPath || bus != entry.bus || settings.loop != entry.loop;
    entry.sound = std::move(sound);
    entry.soundPath = settings.sound;
    entry.bus = bus;
    entry.loop = settings.loop;
    if (!settings.playing) {
        ++entry.stops;
        endLoan(entry);
    }

    if (changed || !settings.playing) {
        stopVoice(entry);
        return;
    }

    if (entry.voice) {
        mixer.setVolume(*entry.voice, settings.volume);
        mixer.setPitch(*entry.voice, settings.pitch);
    }
}

SoundComponent3D::HeldSound SoundComponent3D::Pool::getHeldSound(std::size_t index) const {
    const Entry& entry = entries[index];
    return {.path = entry.soundPath, .sound = entry.sound, .startAt = entry.settings.startAt};
}

void SoundComponent3D::Pool::lend(std::size_t index, HeldSound held) {
    Entry& entry = entries[index];
    entry.loan = Loan{.path = entry.soundPath, .startAt = entry.settings.startAt, .held = std::move(held)};
}

// The app may have set the sound or the start since, and what it set stays, each for itself.
void SoundComponent3D::Pool::endLoan(Entry& entry) {
    if (!entry.loan) {
        return;
    }

    Loan loan = std::move(*entry.loan);
    entry.loan.reset();
    if (entry.settings.startAt == loan.startAt) {
        entry.settings.startAt = loan.held.startAt;
    }

    if (entry.soundPath == loan.path) {
        entry.settings.sound = loan.held.path;
        entry.soundPath = std::move(loan.held.path);
        entry.sound = std::move(loan.held.sound);
    }
}

// A copy plays from the start once its own node runs.
void SoundComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    const Entry& source = entries[index];
    entries.push_back({.settings = source.settings, .node = Node3D::from(node), .sound = source.sound, .soundPath = source.soundPath, .bus = source.bus, .loop = source.loop});
}

void SoundComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Entry& entry = entries[index];
        if (batch.active[index] == 0 || !entry.settings.playing || !entry.sound.isValid()) {
            stopVoice(entry);
            continue;
        }

        if (!entry.begun) {
            startVoice(entry);
            continue;
        }

        if (entry.voice && mixer.isActive(*entry.voice)) {
            mixer.setEmitter(*entry.voice, audio::MixerValues::fromEmitter(makeEmitter(entry)));
        }
    }
}

void SoundComponent3D::Pool::startVoice(Entry& entry) {
    entry.begun = true;
    audio::MixerClient::PlayOptions options = makeOptions(entry);
    const float duration = entry.sound.getDuration();
    if (options.startAt >= duration && duration > 0.0F) {
        if (!options.loop) {
            return;
        }
        options.startAt = std::fmod(options.startAt, duration);
    }

    const audio::SoundObject played(entry.sound);
    entry.voice = mixer.play(played.getClient(), options);
}

// A sound without Doppler stands still for the mixer, which otherwise measures its velocity from the motion of the node.
audio::Emitter SoundComponent3D::Pool::makeEmitter(const Entry& entry) {
    const Settings& settings = entry.settings;
    const audio::Emitter::Cone cone{.innerAngle = settings.innerAngle, .outerAngle = settings.outerAngle, .outerGain = settings.outerGain, .outerHighGain = settings.outerHighGain};
    const std::optional<math::Vec3> velocity = settings.doppler ? std::nullopt : std::optional(math::Vec3{});
    const math::Vec3 direction = entry.node.getWorldRotation().rotate(math::Vec3::forward());
    return {.space = audio::Emitter::Space::World, .position = entry.node.getWorldPosition(), .velocity = velocity, .direction = direction, .cone = cone};
}

audio::MixerClient::PlayOptions SoundComponent3D::Pool::makeOptions(const Entry& entry) {
    audio::MixerClient::PlayOptions options = audio::MixerValues::makePlayOptions(entry.bus);
    options.volume = entry.settings.volume;
    options.pitch = entry.settings.pitch;
    options.loop = entry.settings.loop;
    options.startAt = entry.settings.startAt;
    options.positional = true;
    options.emitter = audio::MixerValues::fromEmitter(makeEmitter(entry));
    return options;
}

HaylenHandle SoundComponent3D::Pool::findBus(const std::string& name) const {
    const std::optional<HaylenHandle> bus = audio::MixerValues::findBus(mixer, name);
    if (!bus) {
        throw std::invalid_argument(std::format("The audio bus \"{}\" of a \"sound3d\" component does not exist. Add the bus first or name another one.", name));
    }

    return *bus;
}

void SoundComponent3D::Pool::stopVoice(Entry& entry) {
    if (entry.voice) {
        mixer.stop(*entry.voice, 0.0F);
    }

    entry.voice.reset();
    entry.begun = false;
}

} // namespace haylen::nodes3d
