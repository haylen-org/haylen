#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::test {

// Builds the glTF files that tests change one rule at a time: a triangle with positions, normals and indices in the binary chunk of a GLB file, and the GLB file of any JSON and binary chunk, so a test of a rule names only what it breaks.
class GltfFiles final {
  public:
    // A document and the bytes of its binary chunk.
    struct File {
        core::Json document;
        std::vector<std::uint8_t> binary;
    };

    // The folder of the package of the test files of `engine/tests/data/gltf`, whose content folder holds them.
    [[nodiscard]] static std::filesystem::path getFolder();

    // The test files as the files of an app package in memory, by their paths in the package.
    [[nodiscard]] static std::map<std::string, std::string> getPackageFiles();

    // A triangle of three vertices at (0, 0, 0), (1, 0, 0) and (0, 1, 0) facing positive `z`, in buffer views 0 for positions, 1 for normals and 2 for unsigned short indices, read by accessors 0, 1 and 2 of the one primitive of mesh 0, which node 0 of scene 0 places.
    [[nodiscard]] static File triangle();

    // Three gaussian splats of degree 0 at the corners of that triangle through `KHR_gaussian_splatting` in display sRGB, as one primitive of points without indices whose rotations, scales, opacities and coefficients of degree 0 read from accessors 3 to 6: unit rotations, scales of 0.1, 0.2 and 0.3 meters, opacities of 1, 0.5 and 0.25, and red, green and blue.
    [[nodiscard]] static File splats();

    // A primitive of points through `KHR_gaussian_splatting_compression_spz_2`, whose file of SPZ lies in buffer view 3 and whose one attribute, the positions of accessor 3, tells how many splats it holds and reads no buffer view.
    [[nodiscard]] static File compressedSplats(std::span<const std::uint8_t> spz, std::size_t count);

    // That triangle with its positions packed through the extension `TEST_packed_points`, whose data names in `bufferView` three signed bytes for each point in steps of `scale` meters, while accessor 0 reads no buffer view until a reader of the extension fills it.
    [[nodiscard]] static File packedPoints();

    // The corners of that triangle as a primitive of points with the octree of `HAYLEN_point_octree`, whose table of one node lies in buffer view 3 and whose cube is the unit cube.
    [[nodiscard]] static File pointOctree();

    // Splits a GLB file into its document and its binary chunk, so a test changes them and packs them again.
    [[nodiscard]] static File unpack(std::span<const std::uint8_t> glb);

    // Packs a document and its binary chunk as a GLB file, with the JSON padded by spaces and the binary chunk by zeros, and without a binary chunk when the bytes are empty.
    [[nodiscard]] static std::vector<std::uint8_t> glb(const core::Json& document, std::span<const std::uint8_t> binary);
    [[nodiscard]] static std::vector<std::uint8_t> glb(const File& file);

    // Appends floats or unsigned shorts to the binary chunk, padded to four bytes, and returns the offset they start at.
    static std::uint32_t append(std::vector<std::uint8_t>& binary, std::span<const float> values);
    static std::uint32_t append(std::vector<std::uint8_t>& binary, std::span<const std::uint16_t> values);

    // Appends floats to the binary chunk of a file with a buffer view and an accessor of `count` elements of `type` that read them, and returns the index of the accessor.
    static std::size_t addAccessor(File& file, std::span<const float> values, std::string_view type, std::size_t count);

  private:
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);
    static void pad(std::vector<std::uint8_t>& bytes, std::uint8_t fill);
};

} // namespace haylen::test
