#include "support/ShaderPackages.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include <zstd.h>

#include "haylen/2d/graphics/Material2D.hpp"
#include "support/TestFiles.hpp"

namespace haylen::test {

graphics::ShaderPackageWriter::Contents ShaderPackages::small() {
    graphics::ShaderPackage::Layout layout{
        .attributes = {{.location = 0, .name = "corner", .type = "vec2"}},
        .blocks = {{.name = "params", .stages = graphics::ShaderPackage::kFragmentStageBit, .slot = 1, .size = 16, .members = {{.name = "tint", .type = "vec4", .count = 1, .offset = 0}}}},
        .textures = {{.name = "mask", .stage = 1, .slot = 1, .type = 0, .sampleType = 0}},
        .samplers = {{.name = "mask_sampler", .stage = 1, .slot = 1, .type = 0}},
        .pairs = {{.stage = 1, .texture = 1, .sampler = 1, .name = "mask_mask_sampler"}},
        .outputs = 1,
    };
    graphics::ShaderPackage::Interface metal{.vertex = {.entry = "main0"}, .fragment = {.entry = "main0"}, .blocks = {{.slot = 1, .set = 0, .binding = 1}}, .textures = {{.slot = 1, .set = 0, .binding = 1}}, .samplers = {{.slot = 1, .set = 0, .binding = 1}}};
    graphics::ShaderPackage::Interface glsl{.vertex = {.entry = "main"}, .fragment = {.entry = "main"}, .blockNames = {{1, "params"}}};
    graphics::ShaderPackage::Program sprite{.name = "sprite", .program = "sprite"};
    sprite.codes.push_back({.target = kMetalMacos, .vertex = 0, .fragment = 0, .interfaceIndex = 0});
    sprite.codes.push_back({.target = kGlsl430, .vertex = 1, .fragment = 1, .interfaceIndex = 1});
    return {
        .name = "small",
        .targets = {kMetalMacos, kGlsl430},
        .sources = {{.target = kMetalMacos, .code = bytes("void main() {}")}, {.target = kGlsl430, .code = bytes("void main() {}")}},
        .layouts = {std::move(layout)},
        .interfaces = {std::move(metal), std::move(glsl)},
        .programs = {std::move(sprite)},
    };
}

graphics::ShaderPackageWriter::Contents ShaderPackages::withTarget(std::uint8_t target, std::vector<std::byte> code, std::vector<graphics::ShaderPackage::Binding> bindings) {
    graphics::ShaderPackageWriter::Contents contents = small();
    contents.targets.push_back(target);
    contents.sources.push_back({.target = target, .code = std::move(code)});
    contents.interfaces.push_back({.vertex = {.entry = "main"}, .fragment = {.entry = "main"}, .blocks = {bindings[0]}, .textures = {bindings[1]}, .samplers = {bindings[2]}});
    const std::size_t source = contents.sources.size() - 1;
    contents.programs[0].codes.push_back({.target = target, .vertex = source, .fragment = source, .interfaceIndex = contents.interfaces.size() - 1});
    return contents;
}

graphics::ShaderPackageWriter::Contents ShaderPackages::withStages(std::size_t count, std::uint8_t target) {
    constexpr std::size_t kStageBytes = 4096;
    graphics::ShaderPackageWriter::Contents contents = small();
    // A target that the package lacks takes the place of Metal, so the package always holds two languages with a source of their own each.
    if (std::ranges::find(contents.targets, target) == contents.targets.end()) {
        contents.targets.front() = target;
        contents.sources.front().target = target;
        contents.programs.front().codes.front().target = target;
    }

    const auto place = static_cast<std::size_t>(std::ranges::find(contents.targets, target) - contents.targets.begin());
    // Parts of the same bytes belong to every language, so the source of the target differs from the one of the other target.
    contents.sources[place].code = bytes("void main() { return; }");
    for (std::size_t stage = 0; stage < count; ++stage) {
        const std::vector<std::uint8_t> code = TestFiles::randomBytes(kStageBytes, stage + 1);
        const std::span<const std::byte> noise = std::as_bytes(std::span(code));
        contents.sources.push_back({.target = target, .code = {noise.begin(), noise.end()}});
        graphics::ShaderPackage::Program program{.name = contents.names.emplace_back("stage_" + std::to_string(stage)), .program = "sprite"};
        program.codes.push_back({.target = target, .vertex = place, .fragment = contents.sources.size() - 1, .interfaceIndex = place});
        contents.programs.push_back(std::move(program));
    }

    return contents;
}

graphics::ShaderPackageWriter::Contents ShaderPackages::material(std::string_view name, const graphics::ShaderPackage::Layout& layout) {
    graphics::ShaderPackageWriter::Contents contents{
        .name = std::string(name),
        .features = {{.name = "batch", .defines = {"HAYLEN_BATCH"}}, {.name = "text", .defines = {"HAYLEN_TEXT"}}, {.name = "mesh", .defines = {"HAYLEN_MESH"}}, {.name = "shape", .defines = {"HAYLEN_SHAPE"}}, {.name = "lit", .defines = {"HAYLEN_LIT"}}},
        .targets = {kGlsl430},
        .sources = {{.target = kGlsl430, .code = bytes("void main() {}")}},
        .layouts = {layout},
        .interfaces = {{.vertex = {.entry = "main"}, .fragment = {.entry = "main"}}},
    };
    for (const graphics::ShaderPackage::Block& block : layout.blocks) {
        contents.interfaces[0].blockNames.emplace_back(block.slot, block.name);
    }

    for (const graphics::ShaderPackage::StorageBuffer& buffer : layout.storageBuffers) {
        contents.interfaces[0].storageBuffers.push_back({.slot = buffer.slot, .set = 0, .binding = buffer.slot});
    }

    const std::string_view program = contents.names.emplace_back(name);
    for (std::size_t variant = 0; variant < graphics2d::Material2D::kVariants.size(); ++variant) {
        graphics::ShaderPackage::Program made{.program = program};
        made.codes.push_back({.target = kGlsl430, .vertex = 0, .fragment = 0, .interfaceIndex = 0});
        std::string variantName(name);
        for (const std::string_view feature : graphics2d::Material2D::getFeatures(variant)) {
            const auto found = std::ranges::find(contents.features, feature, &graphics::ShaderPackage::Feature::name);
            made.key |= std::uint64_t{1} << static_cast<std::size_t>(found - contents.features.begin());
            variantName += "_" + std::string(feature);
        }

        made.name = contents.names.emplace_back(std::move(variantName));
        contents.programs.push_back(std::move(made));
    }

    return contents;
}

std::vector<std::uint8_t> ShaderPackages::write(const graphics::ShaderPackageWriter::Contents& contents) {
    return graphics::ShaderPackageWriter::write(contents);
}

// The header holds the size of the compressed index at byte 12 and its decompressed length at byte 16, each in four bytes, the lowest first.
std::vector<std::uint8_t> ShaderPackages::index(const std::vector<std::uint8_t>& package) {
    const std::uint32_t packed = readWord(package, 12);
    const std::uint32_t length = readWord(package, 16);
    std::vector<std::uint8_t> decoded(length);
    const std::size_t written = ZSTD_decompress(decoded.data(), decoded.size(), package.data() + graphics::ShaderPackage::kHeaderSize, packed);
    if (ZSTD_isError(written) != 0U || written != length) {
        throw std::runtime_error("The index of the test shader package does not decompress.");
    }

    return decoded;
}

std::vector<std::uint8_t> ShaderPackages::withIndex(const std::vector<std::uint8_t>& package, const std::vector<std::uint8_t>& index) {
    const std::uint32_t packed = readWord(package, 12);
    std::vector<std::uint8_t> compressed(ZSTD_compressBound(index.size()));
    const std::size_t size = ZSTD_compress(compressed.data(), compressed.size(), index.data(), index.size(), 1);
    if (ZSTD_isError(size) != 0U) {
        throw std::runtime_error("The index of the test shader package does not compress.");
    }

    std::vector<std::uint8_t> changed(package.begin(), package.begin() + 12);
    writeWord(changed, static_cast<std::uint32_t>(size));
    writeWord(changed, static_cast<std::uint32_t>(index.size()));
    changed.insert(changed.end(), compressed.begin(), compressed.begin() + static_cast<std::ptrdiff_t>(size));
    changed.insert(changed.end(), package.begin() + graphics::ShaderPackage::kHeaderSize + packed, package.end());
    return changed;
}

std::uint32_t ShaderPackages::readWord(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    std::uint32_t value = 0;
    for (std::size_t shift = 0; shift < 4; ++shift) {
        value |= static_cast<std::uint32_t>(bytes.at(offset + shift)) << (8 * shift);
    }

    return value;
}

void ShaderPackages::writeWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::size_t shift = 0; shift < 4; ++shift) {
        bytes.push_back(static_cast<std::uint8_t>(value >> (8 * shift)));
    }
}

std::vector<std::byte> ShaderPackages::bytes(std::string_view text) {
    std::vector<std::byte> converted(text.size());
    std::ranges::transform(text, converted.begin(), [](char character) { return static_cast<std::byte>(character); });
    return converted;
}

} // namespace haylen::test
