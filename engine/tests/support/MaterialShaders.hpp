#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::test {

// The shaders of apps that the tests of shaders, materials and tone mappings read, which the build compiles from the sources of `engine/tests/data/shaders` with the pinned shader compiler, as it compiles the shaders of the engine.
class MaterialShaders final {
  public:
    // The package of the source `shaders/<name>.glsl` of the test data.
    [[nodiscard]] static std::vector<std::uint8_t> read(const std::string& name);

    // The compiled package as a former version of the shader library would have compiled it, whose block of the library of the name holds more bytes in every program.
    [[nodiscard]] static std::vector<std::uint8_t> withGrownLibraryBlock(const std::vector<std::uint8_t>& package, const std::string& block, std::uint32_t bytes);

    // The package as a build that leaves out the variants with the feature writes it, with the list of a material graph, if any.
    [[nodiscard]] static std::vector<std::uint8_t> without(const std::vector<std::uint8_t>& package, std::string_view leftOut, const std::optional<std::vector<std::string_view>>& graphFeatures);

    // The material of 2D of the test data, `shaders/tint.glsl`, with uniform blocks of every kind of member, a texture of its own and properties for inspectors.
    [[nodiscard]] static const std::vector<std::uint8_t>& tint();

    // The tone mapping of 3D of the test data, `shaders/soft-tone.glsl`, which takes each channel of light x to 1 - exp(-x times the first of the tone settings of the camera).
    [[nodiscard]] static const std::vector<std::uint8_t>& softTone();

    // The raw shader of 3D of the test data, `shaders/raw-pattern.glsl`, whose vertices move along x by the uniform `test_push` and whose color is the uniform `test_tint` times the texture `test_texture`, drawn with the normal of its mesh.
    [[nodiscard]] static const std::vector<std::uint8_t>& rawPattern();

    // The post material of 3D of the test data, `shaders/post-scanlines.glsl`, which darkens every other row of pixels by the uniform `strength` and multiplies the image by the uniform `tint` and the texture `pattern`.
    [[nodiscard]] static const std::vector<std::uint8_t>& postScanlines();
};

} // namespace haylen::test
