#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfBuffer3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// An entry of the `audio` list of `KHR_audio_emitter`, a sound held encoded as the file stores it, in a buffer view, a file beside the document or a `data:` URI, which the decoders of the audio read by its first bytes.
struct GltfAudioClip3D {
    std::string name{};
    GltfBuffer3D::Storage storage = GltfBuffer3D::Storage::BufferView;
    std::optional<std::size_t> bufferView{};

    // The URI as the file writes it and the path of the sound in the content folder of the package, for a sound in a file beside the document.
    std::string uri{};
    std::string path{};

    // The media type as the file names it, such as `audio/mpeg`, or empty for a sound without one.
    std::string mimeType{};

    // The bytes of a sound in a file or a `data:` URI, which the reader loaded. A sound in a buffer view reads its bytes from its buffer.
    std::vector<std::uint8_t> data{};
    core::Json extras{};
    core::Json extensions{};
};

} // namespace haylen::gltf
