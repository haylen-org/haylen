#pragma once

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "haylen/audio/Emitter.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// An emitter of `KHR_audio_emitter`, which plays its sources, or what the audio graphs that feed it make in their place, everywhere at once or from the node that names it.
struct GltfAudioEmitter3D {
    // How a positional emitter fades around its node, which faces along the negative `z` axis: its cone, and its falloff in meters, whose longest distance is infinite unless the file gives one.
    struct Positional {
        audio::Emitter::Cone cone{};
        audio::Emitter::Falloff falloff{.maxDistance = std::numeric_limits<float>::infinity()};
    };

    std::string name{};
    float gain = 1.0F;
    std::vector<std::size_t> sources{};

    // None for a global emitter.
    std::optional<Positional> positional{};
    core::Json extras{};
    core::Json extensions{};
};

} // namespace haylen::gltf
