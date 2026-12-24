#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "audio/SoundGraphSet.hpp"
#include "haylen/3d/gltf/GltfAudioClip3D.hpp"
#include "haylen/3d/gltf/GltfAudioEmitter3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Sound.hpp"

namespace haylen::graphics3d {

// Reads the sounds, the sources and the emitters of `KHR_audio_emitter` with the graphs of `KHR_audio_graph` between them into the sounds of a model. A short sound decodes whole and a long one streams from its encoded bytes.
class GltfSounds3D final {
  public:
    struct Result {
        // Null for a file whose sounds nothing could play.
        std::shared_ptr<const ModelData3D::Sounds> sounds{};

        // A sentence for each sound that does not decode, which stays silent, and for each graph that breaks a rule of its extension, which the emitters that it feeds play without.
        std::vector<std::string> notes{};
    };

    [[nodiscard]] static Result read(const gltf::GltfDocument3D& document, const audio::Decoders& decoders);

  private:
    // The longest sound in seconds that decodes whole.
    static constexpr float kLongestDecoded = 10.0F;

    // The rate of the frame that stands in for a sound that does not decode.
    static constexpr std::uint32_t kSilentRate = 48000;

    [[nodiscard]] static audio::Sound readClip(const gltf::GltfDocument3D& document, const audio::Decoders& decoders, std::size_t clip, std::vector<std::string>& notes);
    static void readSources(const gltf::GltfDocument3D& document, const std::vector<audio::Sound>& clips, ModelData3D::Sounds& sounds, audio::SoundGraphSet& set);
    static void readEmitters(const gltf::GltfDocument3D& document, ModelData3D::Sounds& sounds, audio::SoundGraphSet& set);
    static void readGraphs(const gltf::GltfDocument3D& document, ModelData3D::Sounds& sounds, audio::SoundGraphSet& set, std::vector<std::string>& notes);

    // Gives what the last nodes of a graph without outputs make to an emitter.
    static void addOutputs(audio::SoundGraph& graph, std::size_t emitter);

    // An emitter of the mixer without its place, with the cone and the distances in the ranges that the mixer takes.
    [[nodiscard]] static audio::Emitter makePlace(const gltf::GltfAudioEmitter3D::Positional& positional) noexcept;
};

} // namespace haylen::graphics3d
