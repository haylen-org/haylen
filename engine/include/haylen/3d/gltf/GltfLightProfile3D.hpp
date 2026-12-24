#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfBuffer3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// A light profile of `EXT_lights_ies`, the text of an IES file of LM-63 that tells how a point light spreads its light, held as the file stores it, in a buffer view, a file beside the document or a `data:` URI, and read into a profile only when it is asked for.
struct GltfLightProfile3D {
    // The media type that the extension takes for the text of an IES file.
    static constexpr std::string_view kMimeType = "application/x-ies-lm-63";

    std::string name{};
    GltfBuffer3D::Storage storage = GltfBuffer3D::Storage::BufferView;
    std::optional<std::size_t> bufferView{};

    // The URI as the file writes it and the path of the profile in the content folder of the package, for a profile in a file beside the document.
    std::string uri{};
    std::string path{};

    // The bytes of a profile in a file or a `data:` URI, which the reader loaded. A profile in a buffer view reads its bytes from its buffer.
    std::vector<std::uint8_t> data{};
    core::Json extras{};
    core::Json extensions{};
};

} // namespace haylen::gltf
