#pragma once

#include "haylen/3d/gltf/AudioGraph.hpp"
#include "haylen/audio/SoundGraph.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Writes one audio graph of `KHR_audio_graph` as the JSON of a glTF file, the way back of `AudioGraphParser`. The fields of the graph win over the JSON that they came from, whose keys that the graph does not hold stay as they are.
class AudioGraphWriter final {
  public:
    // The JSON of a graph over the JSON `source` that the file gave it, or over none. A graph that holds only its problem comes back as the file gave it.
    [[nodiscard]] static core::Json write(const AudioGraph& audio, const core::Json& source);

  private:
    static void writeNode(const audio::SoundGraph::Node& node, core::Json& object);
    static void writeParameters(const audio::SoundGraph::Node& node, core::Json& parameters);
    static void writePort(audio::SoundGraph::Port port, const char* key, core::Json& object);
};

} // namespace haylen::gltf
