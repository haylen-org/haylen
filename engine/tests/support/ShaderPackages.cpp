#include "support/ShaderPackages.hpp"

#include <algorithm>
#include <utility>

#include "haylen/2d/graphics/Material.hpp"

namespace haylen::test {

graphics::ShaderPackageWriter::Contents ShaderPackages::small() {
    graphics::ShaderPackage::Layout layout{
        .attributes = {{.location = 0, .name = "corner", .type = "vec2"}},
        .blocks = {{.name = "params", .stage = 1, .slot = 1, .size = 16, .members = {{.name = "tint", .type = "vec4", .count = 1, .offset = 0}}}},
        .textures = {{.name = "mask", .stage = 1, .slot = 1, .type = 0, .sampleType = 0}},
        .samplers = {{.name = "mask_sampler", .stage = 1, .slot = 1, .type = 0}},
        .pairs = {{.stage = 1, .texture = 1, .sampler = 1, .name = "mask_mask_sampler"}},
        .outputs = 1,
    };
    graphics::ShaderPackage::Interface metal{.vertex = {.entry = "main0"}, .fragment = {.entry = "main0"}, .blocks = {{.slot = 1, .set = 0, .binding = 1}}, .textures = {{.slot = 1, .set = 0, .binding = 1}}, .samplers = {{.slot = 1, .set = 0, .binding = 1}}};
    graphics::ShaderPackage::Interface glsl{.vertex = {.entry = "main"}, .fragment = {.entry = "main"}, .blockNames = {{1, "params"}}};
    graphics::ShaderPackage::Program sprite{.name = "sprite", .program = "sprite"};
    sprite.codes.push_back({.target = kMetalMacos, .vertex = 0, .fragment = 0, .interface = 0});
    sprite.codes.push_back({.target = kGlsl430, .vertex = 1, .fragment = 1, .interface = 1});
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
    contents.programs[0].codes.push_back({.target = target, .vertex = source, .fragment = source, .interface = contents.interfaces.size() - 1});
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

    for (std::size_t variant = 0; variant < graphics2d::Material::kVariants.size(); ++variant) {
        graphics::ShaderPackage::Program made{.name = std::string(name), .program = std::string(name)};
        made.codes.push_back({.target = kGlsl430, .vertex = 0, .fragment = 0, .interface = 0});
        for (const std::string_view feature : graphics2d::Material::getFeatures(variant)) {
            const auto found = std::ranges::find(contents.features, feature, &graphics::ShaderPackage::Feature::name);
            made.key |= std::uint64_t{1} << static_cast<std::size_t>(found - contents.features.begin());
            made.name += "_" + std::string(feature);
        }

        contents.programs.push_back(std::move(made));
    }

    return contents;
}

std::vector<std::uint8_t> ShaderPackages::write(const graphics::ShaderPackageWriter::Contents& contents) {
    return graphics::ShaderPackageWriter::write(contents);
}

std::vector<std::byte> ShaderPackages::bytes(std::string_view text) {
    std::vector<std::byte> converted(text.size());
    std::ranges::transform(text, converted.begin(), [](char character) { return static_cast<std::byte>(character); });
    return converted;
}

} // namespace haylen::test
