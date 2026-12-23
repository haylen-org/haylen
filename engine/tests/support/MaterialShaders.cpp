#include "support/MaterialShaders.hpp"

#include <algorithm>
#include <memory>

#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderPackageWriter.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

std::vector<std::uint8_t> MaterialShaders::read(const std::string& name) {
    return TestFiles::read(TestPaths::getTestShaders() / (name + ".shader"));
}

std::vector<std::uint8_t> MaterialShaders::withGrownLibraryBlock(const std::vector<std::uint8_t>& package, const std::string& block, std::uint32_t bytes) {
    const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(package);
    graphics::ShaderPackageWriter::Contents contents = graphics::ShaderPackageWriter::keep(*read, [](const graphics::ShaderPackage::Program&) { return true; });
    for (graphics::ShaderPackage::Layout& layout : contents.layouts) {
        for (graphics::ShaderPackage::Block& declared : layout.blocks) {
            declared.size += declared.name == block ? bytes : 0U;
        }
    }

    return graphics::ShaderPackageWriter::write(contents);
}

std::vector<std::uint8_t> MaterialShaders::without(const std::vector<std::uint8_t>& package, std::string_view leftOut, const std::optional<std::vector<std::string_view>>& graphFeatures) {
    const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(package);
    // clang-format off
    graphics::ShaderPackageWriter::Contents contents = graphics::ShaderPackageWriter::keep(*read, [&read, leftOut](const graphics::ShaderPackage::Program& program) {
        const std::vector<std::string_view> names = read->getFeatureNames(program.key);
        return std::ranges::find(names, leftOut) == names.end();
    });
    // clang-format on
    contents.graphFeatures = graphFeatures;
    return graphics::ShaderPackageWriter::write(contents);
}

const std::vector<std::uint8_t>& MaterialShaders::tint() {
    static const std::vector<std::uint8_t> package = read("tint");
    return package;
}

const std::vector<std::uint8_t>& MaterialShaders::softTone() {
    static const std::vector<std::uint8_t> package = read("soft-tone");
    return package;
}

const std::vector<std::uint8_t>& MaterialShaders::rawPattern() {
    static const std::vector<std::uint8_t> package = read("raw-pattern");
    return package;
}

const std::vector<std::uint8_t>& MaterialShaders::postScanlines() {
    static const std::vector<std::uint8_t> package = read("post-scanlines");
    return package;
}

} // namespace haylen::test
