#include "3d/nodes/SoundComponent3D.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "audio/SoundData.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::nodes3d {

SoundComponent3D::SoundComponent3D(core::TypeRegistry& types, audio::Audio& sound, assets::Manager& manager) : ComponentType(types.add<Settings>()), audio(sound), assets(manager) {}

void SoundComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("SoundComponent3D");
    type.defaults();
    type.field<&Settings::sound>("sound", {.flags = saved});
    type.field<&Settings::bus>("bus", {.flags = saved});
    type.field<&Settings::volume>("volume", {.flags = saved});
    type.field<&Settings::pitch>("pitch", {.flags = saved});
    type.field<&Settings::loop>("loop", {.flags = saved});
    type.field<&Settings::playing>("playing", {.flags = saved});
    type.field<&Settings::innerAngle>("innerAngle", {.flags = saved, .unit = "radians"});
    type.field<&Settings::outerAngle>("outerAngle", {.flags = saved, .unit = "radians"});
    type.field<&Settings::outerGain>("outerGain", {.flags = saved});
    type.field<&Settings::outerHighGain>("outerHighGain", {.flags = saved});
    type.field<&Settings::doppler>("doppler", {.flags = saved});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> SoundComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<NodeTree3D&>(tree), audio, assets);
}

SoundComponent3D::Pool::Pool(const SoundComponent3D& soundType, NodeTree3D& owner, audio::Audio& sound, assets::Manager& manager) : ComponentPool(soundType), tree(owner), audio(sound), assets(manager) {}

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

    audio::Mixer& mixer = audio.getMixer();
    const std::optional<audio::Mixer::BusId> bus = mixer.findBus(settings.bus);
    if (!bus) {
        throw std::invalid_argument(std::format("The audio bus \"{}\" of a \"sound3d\" component does not exist. Add the bus first or name another one.", settings.bus));
    }

    Entry checked = entry;
    checked.bus = *bus;
    audio::Mixer::requirePlayOptions(makeOptions(checked));
    audio::Mixer::requireEmitter(makeEmitter(checked));

    const bool changed = settings.sound != entry.soundPath || *bus != entry.bus || settings.loop != entry.loop;
    entry.sound = std::move(sound);
    entry.soundPath = settings.sound;
    entry.bus = *bus;
    entry.loop = settings.loop;
    if (changed) {
        stopVoice(entry);
        return;
    }

    if (entry.voice) {
        mixer.setVolume(*entry.voice, settings.volume);
        mixer.setPitch(*entry.voice, settings.pitch);
    }
}

// A copy plays from the start once its own node runs.
void SoundComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    const Entry& source = entries[index];
    entries.push_back({.settings = source.settings, .node = Node3D::from(node), .sound = source.sound, .soundPath = source.soundPath, .bus = source.bus, .loop = source.loop});
}

void SoundComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    tree.update();
    audio::Mixer& mixer = audio.getMixer();
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Entry& entry = entries[index];
        if (batch.active[index] == 0 || !entry.settings.playing || !entry.sound.isValid()) {
            stopVoice(entry);
            continue;
        }

        if (!entry.begun) {
            entry.voice = mixer.play(entry.sound, makeOptions(entry));
            entry.begun = true;
            continue;
        }

        if (entry.voice && mixer.isActive(*entry.voice)) {
            mixer.setEmitter(*entry.voice, makeEmitter(entry));
        }
    }
}

// A sound without Doppler stands still for the mixer, which otherwise measures its velocity from the motion of the node.
audio::Emitter SoundComponent3D::Pool::makeEmitter(const Entry& entry) {
    const Settings& settings = entry.settings;
    const audio::Emitter::Cone cone{.innerAngle = settings.innerAngle, .outerAngle = settings.outerAngle, .outerGain = settings.outerGain, .outerHighGain = settings.outerHighGain};
    const std::optional<math::Vec3> velocity = settings.doppler ? std::nullopt : std::optional(math::Vec3{});
    const math::Vec3 direction = entry.node.getWorldRotation().rotate(math::Vec3::forward());
    return {.space = audio::Emitter::Space::World, .position = entry.node.getWorldPosition(), .velocity = velocity, .direction = direction, .cone = cone};
}

audio::Mixer::PlayOptions SoundComponent3D::Pool::makeOptions(const Entry& entry) {
    return {.bus = entry.bus, .volume = entry.settings.volume, .pitch = entry.settings.pitch, .loop = entry.settings.loop, .emitter = makeEmitter(entry)};
}

void SoundComponent3D::Pool::stopVoice(Entry& entry) {
    if (entry.voice) {
        audio.getMixer().stop(*entry.voice);
    }

    entry.voice.reset();
    entry.begun = false;
}

} // namespace haylen::nodes3d
