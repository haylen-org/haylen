#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

// Rewrites the JSON of a glTF file of the content of an app, as the bakers of the model tool do: it opens the file as it is, adds data in a buffer of its own, a `data:` URI, and writes the result as a GLB file that keeps its binary chunk or as a `.gltf` file.
class GltfFileWriter final {
  public:
    // Opens the file at `model` of the package, which the glTF reader already took.
    GltfFileWriter(const io::Package& package, std::string_view model);

    GltfFileWriter(const GltfFileWriter&) = delete;
    GltfFileWriter& operator=(const GltfFileWriter&) = delete;

    [[nodiscard]] core::Json& getJson() noexcept {
        return json;
    }

    // The size of the file as it was opened, in bytes.
    [[nodiscard]] std::size_t getSize() const noexcept {
        return original.size();
    }

    // Adds the vectors, such as points or normals, as an accessor of `VEC3` floats with their bounds in the new buffer and returns its index.
    [[nodiscard]] std::size_t addVectors(std::span<const math::Vec3> vectors);

    // Adds the new buffer and writes the file at `output` of the content of the app, through a temporary file that replaces it at once. Throws `std::runtime_error` when the file cannot be written.
    void write(const std::filesystem::path& app, std::string_view output);

  private:
    [[nodiscard]] std::vector<std::uint8_t> pack() const;

    // Appends a word of 32 bits in the little-endian order of the format.
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);

    std::vector<std::uint8_t> original;
    bool glb = false;

    // The binary chunk of a GLB file, which stays as it is, inside the bytes of the file.
    std::span<const std::uint8_t> binary;
    core::Json json;
    std::vector<std::uint8_t> data;
};

} // namespace haylen::tools::model
