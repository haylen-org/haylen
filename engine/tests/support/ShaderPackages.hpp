#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/ShaderPackageWriter.hpp"

namespace haylen::test {

// The contents of small shader packages that the tests of shaders change field by field and write, the way the Haylen shader compiler writes packages.
class ShaderPackages final {
  public:
    // The numbers of the targets as the format gives them.
    static constexpr std::uint8_t kMetalMacos = 0;
    static constexpr std::uint8_t kDxil = 4;
    static constexpr std::uint8_t kGlsl430 = 5;
    static constexpr std::uint8_t kGlsl300es = 6;
    static constexpr std::uint8_t kSpirv = 9;
    static constexpr std::uint8_t kPort = 10;

    ShaderPackages() = delete;

    // A package `small` with one program `sprite` with a uniform block, a texture, a sampler and their pair, for desktop GLSL and Metal, whose sources are the same text for both.
    [[nodiscard]] static graphics::ShaderPackageWriter::Contents small();

    // The package `small` with a third target, whose stages share one source of the code.
    [[nodiscard]] static graphics::ShaderPackageWriter::Contents withTarget(std::uint8_t target, std::vector<std::byte> code, std::vector<graphics::ShaderPackage::Binding> bindings);

    // The package `small` with more programs, `stage_0` and on, each for the target, by default desktop GLSL, which takes the place of Metal where the package lacks it, with a fragment stage of its own of 4 KiB that no compression makes smaller.
    [[nodiscard]] static graphics::ShaderPackageWriter::Contents withStages(std::size_t count, std::uint8_t target = kGlsl430);

    // A material whose every variant of `Material::kVariants` has the reflection of the layout with code of GLSL 4.30 that does nothing, as a shader of another version of the shader library would be.
    [[nodiscard]] static graphics::ShaderPackageWriter::Contents material(std::string_view name, const graphics::ShaderPackage::Layout& layout);

    [[nodiscard]] static std::vector<std::uint8_t> write(const graphics::ShaderPackageWriter::Contents& contents);

    // The decompressed index of a package, and the package with another index in its place, for the tests of hostile bytes that the writer never writes.
    [[nodiscard]] static std::vector<std::uint8_t> index(const std::vector<std::uint8_t>& package);
    [[nodiscard]] static std::vector<std::uint8_t> withIndex(const std::vector<std::uint8_t>& package, const std::vector<std::uint8_t>& index);
    [[nodiscard]] static std::vector<std::byte> bytes(std::string_view text);

  private:
    [[nodiscard]] static std::uint32_t readWord(const std::vector<std::uint8_t>& bytes, std::size_t offset);
    static void writeWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);
};

} // namespace haylen::test
