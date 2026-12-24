#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "3d/graphics/ModelRoot3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelSounds3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::graphics3d {

// The voices of the mixer that the emitters of the copies of models sound through, one for each emitter that a copy places: an emitter of a node sounds from it and stays paused while the node is disabled, and one of the scene sounds everywhere. A voice plays while a source or an oscillator feeds its emitter. An app that leaves out the audio keeps the sources of its copies without a sound.
class ModelVoices3D final {
  public:
    explicit ModelVoices3D(audio::MixerClient sound) noexcept : mixer(sound) {}
    ~ModelVoices3D();

    ModelVoices3D(const ModelVoices3D&) = delete;
    ModelVoices3D& operator=(const ModelVoices3D&) = delete;

    // Places the emitters of a model for a copy of it, whose root the tree holds, with the node of the tree of each node of the file and the scene that the copy shows. A copy that hot reload changes places them again and keeps its volume, its bus and what its sources did.
    void place(const Model3D& model, const nodes3d::Node3D& root, std::span<const nodes3d::Node3D> nodes, std::size_t scene);

    // Starts the voices whose emitters sound, moves each one to its node and ends those of the copies that left.
    void update();

    // The sounds of the copy of the root, or null for a copy of a model without sounds.
    [[nodiscard]] std::shared_ptr<ModelSounds3D> getSounds(const ModelRoot3D& root) const;

    // The value of a property of a source or of a node of an audio graph in the copy of the root, where a boolean is 0 or 1 and a duration without an end is 0. A copy without the object reads 0 and changes nothing, and a value that the property never takes leaves it as it is and returns `false`.
    [[nodiscard]] float read(const ModelRoot3D& root, const gltf::GltfAnimationPointer3D& pointer) const;
    bool write(const ModelRoot3D& root, const gltf::GltfAnimationPointer3D& pointer, float value);

  private:
    // The voice of an emitter with its node, or none for an emitter without a place, the sound that it plays, the sources that feed it with the priority of the highest of them, whether an oscillator feeds it too, and what the mixer holds of it: the plays of its sources as it started, or none before, its volume, its bus and whether it is paused.
    struct Voice {
        std::size_t emitter = 0;
        std::optional<nodes3d::Node3D> node{};
        audio::SoundObject sound{};
        std::vector<std::size_t> sources{};
        std::uint8_t priority = 0;
        bool oscillates = false;
        std::optional<HaylenHandle> handle{};
        std::optional<std::uint64_t> plays{};
        float volume = 1.0F;
        HaylenHandle bus{};
        bool paused = false;
    };

    struct Copy {
        nodes3d::Node3D root;
        std::shared_ptr<ModelSounds3D> sounds;
        std::vector<Voice> voices{};
    };

    void addVoice(Copy& copy, std::size_t emitter, const std::optional<nodes3d::Node3D>& node) const;
    void stopVoices(Copy& copy) const;
    void updateVoice(const Copy& copy, Voice& voice) const;
    void startVoice(const Copy& copy, Voice& voice) const;
    [[nodiscard]] static audio::Emitter makeEmitter(const Copy& copy, const Voice& voice);
    [[nodiscard]] static bool holds(const audio::SoundGraphState& state, const gltf::GltfAnimationPointer3D& pointer) noexcept;

    audio::MixerClient mixer;
    std::unordered_map<ModelRoot3D, Copy, ModelRoot3D::Hash> copies;
};

} // namespace haylen::graphics3d
