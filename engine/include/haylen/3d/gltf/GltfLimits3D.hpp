#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace haylen::gltf {

// The most that one glTF file may ask the reader to hold, so a hostile file never exhausts memory or time.
struct GltfLimits3D {
    std::uint64_t maxJsonBytes = std::uint64_t{64} << 20U;
    std::size_t maxJsonDepth = 128;

    // How many nodes lie on the way from a root to a node, both counted, so code that walks a tree of nodes never recurses without bound.
    std::size_t maxNodeDepth = 256;

    // The sets of joints and weights of the vertices of one primitive, with four joints in each set.
    std::size_t maxJointSets = 32;

    // The bytes of every buffer together, and of the values that one accessor gives when it is read.
    std::uint64_t maxBufferBytes = std::uint64_t{1} << 30U;

    // The bytes of the values that one read decodes and checks, so accessors that hold zeros and data that several of them share never add up without bound.
    std::uint64_t maxValueBytes = std::uint64_t{4} << 30U;
    std::uint64_t maxDataUriBytes = std::uint64_t{32} << 20U;
    std::uint64_t maxImageBytes = std::uint64_t{256} << 20U;
    std::uint64_t maxAudioBytes = std::uint64_t{256} << 20U;
    std::uint64_t maxLightProfileBytes = std::uint64_t{16} << 20U;
    std::uint64_t maxShaderBytes = std::uint64_t{64} << 20U;

    // The bytes of the images, sounds, light profiles and shaders in files beside the document together, a file once for each time that the document names it.
    std::uint64_t maxFileBytes = std::uint64_t{4} << 30U;

    // The objects of every list of the document together.
    std::size_t maxObjects = std::size_t{1} << 21U;

    // Calls a function with the name and the value of every limit, by which the options of Lua and of a load of an asset set them.
    template <typename Read> constexpr void visit(Read read) {
        read("maxJsonBytes", maxJsonBytes);
        read("maxJsonDepth", maxJsonDepth);
        read("maxNodeDepth", maxNodeDepth);
        read("maxJointSets", maxJointSets);
        read("maxBufferBytes", maxBufferBytes);
        read("maxValueBytes", maxValueBytes);
        read("maxDataUriBytes", maxDataUriBytes);
        read("maxImageBytes", maxImageBytes);
        read("maxAudioBytes", maxAudioBytes);
        read("maxLightProfileBytes", maxLightProfileBytes);
        read("maxShaderBytes", maxShaderBytes);
        read("maxFileBytes", maxFileBytes);
        read("maxObjects", maxObjects);
    }

    [[nodiscard]] static constexpr std::array<std::string_view, 13> getNames() {
        std::array<std::string_view, 13> names{};
        std::size_t place = 0;
        GltfLimits3D{}.visit([&names, &place](const char* name, std::uint64_t) { names[place++] = name; });
        return names;
    }
};

} // namespace haylen::gltf
