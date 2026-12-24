#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// A range of bytes of a buffer, which accessors read their elements from and images their encoded bytes.
struct GltfBufferView3D {
    // What the GPU binds the bytes as, which a file may name for the vertex and the index data.
    enum class Target : std::uint8_t {
        ArrayBuffer,
        ElementArrayBuffer,
    };

    // The stream of the extension `EXT_meshopt_compression` or `KHR_meshopt_compression` that the bytes of the view decode from: `count` elements of `byteStride` bytes, compressed in a range of a buffer by the codec of its mode and decoded through its filter.
    struct Compression {
        enum class Mode : std::uint8_t {
            Attributes,
            Triangles,
            Indices,
        };

        enum class Filter : std::uint8_t {
            None,
            Octahedral,
            Quaternion,
            Exponential,
            Color,
        };

        std::string extension;
        std::size_t buffer = 0;
        std::uint64_t byteOffset = 0;
        std::uint64_t byteLength = 0;
        std::uint32_t byteStride = 0;
        std::uint64_t count = 0;
        Mode mode = Mode::Attributes;
        Filter filter = Filter::None;
    };

    std::string name;
    std::size_t buffer = 0;
    std::uint64_t byteOffset = 0;
    std::uint64_t byteLength = 0;
    std::optional<std::uint32_t> byteStride;
    std::optional<Target> target;
    std::optional<Compression> compression;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfBufferView3D::Target> : EnumTable<haylen::gltf::GltfBufferView3D::Target> {
    static constexpr std::array<Entry, 2> kNames{{{"arrayBuffer", Value::ArrayBuffer}, {"elementArrayBuffer", Value::ElementArrayBuffer}}};
};

template <> struct EnumNames<haylen::gltf::GltfBufferView3D::Compression::Mode> : EnumTable<haylen::gltf::GltfBufferView3D::Compression::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"attributes", Value::Attributes}, {"triangles", Value::Triangles}, {"indices", Value::Indices}}};
};

template <> struct EnumNames<haylen::gltf::GltfBufferView3D::Compression::Filter> : EnumTable<haylen::gltf::GltfBufferView3D::Compression::Filter> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"octahedral", Value::Octahedral}, {"quaternion", Value::Quaternion}, {"exponential", Value::Exponential}, {"color", Value::Color}}};
};

} // namespace haylen::core
