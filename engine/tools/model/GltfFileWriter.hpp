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

// Rewrites the JSON of a glTF file of the content of an app, as the bakers of the model tool do: it opens the file as it is, adds data after the binary chunk of a GLB file, or in a buffer of its own, a `data:` URI, for a file without one, and writes the result in the form of the file.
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

    // Adds the vectors, such as points or normals, as an accessor of `VEC3` floats with their bounds and returns its index.
    [[nodiscard]] std::size_t addVectors(std::span<const math::Vec3> vectors);

    // Adds the corners of triangles as an accessor of indices, in 16 bits while the mesh has few enough vertices for them, and returns its index.
    [[nodiscard]] std::size_t addIndices(std::span<const std::uint32_t> corners, std::size_t vertices);

    // Completes the added data and writes the file at `output` of the content of the app, through a temporary file that replaces it at once. Throws `std::runtime_error` when the file cannot be written.
    void write(const std::filesystem::path& app, std::string_view output);
    void write(const std::filesystem::path& path);

  private:
    [[nodiscard]] std::vector<std::uint8_t> pack() const;

    // Adds a buffer view over the bytes that follow the data from `offset` on, and returns its index.
    [[nodiscard]] std::size_t addView(std::size_t offset);

    // The place in the binary chunk where the added data starts, on the four bytes that every accessor starts on.
    [[nodiscard]] std::size_t getDataStart() const noexcept;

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
