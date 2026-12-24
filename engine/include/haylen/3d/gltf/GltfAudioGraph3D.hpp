#pragma once

#include <string>

#include "haylen/audio/SoundGraph.hpp"

namespace haylen::gltf {

// An audio graph of `KHR_audio_graph` between the audio sources and the emitters of the document. A graph that breaks a rule of the extension holds only its name and the sentence that says which one, and the rest of the model stays as it is.
struct GltfAudioGraph3D {
    audio::SoundGraph graph{};
    std::string problem{};
};

} // namespace haylen::gltf
