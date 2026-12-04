#include "content/ShaderStripper.hpp"

#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>

#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderPackageWriter.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::content {

std::vector<ShaderStripper::Package> ShaderStripper::strip(const std::filesystem::path& sdk, const graphics3d::Features3D& features, const std::optional<std::filesystem::path>& output) {
    std::optional<std::filesystem::path> folder;
    if (output) {
        folder = *output / io::Path::kShadersDirectory;
        std::filesystem::remove_all(*folder);
        std::filesystem::create_directories(*folder);
    }

    std::vector<Package> packages;
    for (const auto& [name, needed] : graphics3d::Features3D::kPackages) {
        const std::filesystem::path source = sdk / io::Path::kShadersDirectory / std::format("{}.shader", name);
        std::vector<std::uint8_t> bytes = readFile(source);
        const std::shared_ptr<const graphics::ShaderPackage> full = graphics::ShaderPackage::read(bytes);
        Package written{.name = std::string(name), .variants = full->getPrograms().size(), .fullBytes = bytes.size()};
        if (features.findMissingPackage(name)) {
            packages.push_back(std::move(written));
            continue;
        }

        // A package without the key of the app stays as the SDK holds it, and otherwise it keeps the variants whose features the app declares.
        if (features.isDeclared()) {
            // clang-format off
            const graphics::ShaderPackageWriter::Contents kept = graphics::ShaderPackageWriter::keep(graphics::ShaderPackageWriter::read(*full), [&](const graphics::ShaderPackage::Program& program) {
                const std::vector<std::string_view> names = full->getFeatureNames(program.key);
                return !features.findMissing(names).has_value();
            });
            // clang-format on
            written.keptVariants = kept.programs.size();
            bytes = graphics::ShaderPackageWriter::write(kept);
        } else {
            written.keptVariants = written.variants;
        }

        if (folder) {
            writeFile(*folder / std::format("{}.shader", name), bytes);
        }

        written.bytes = bytes.size();
        packages.push_back(std::move(written));
    }

    return packages;
}

std::vector<std::uint8_t> ShaderStripper::readFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw std::invalid_argument(std::format("The SDK holds no shader package of 3D \"{}\". Build the SDK again with \"haylen sdk build\".", path.generic_string()));
    }

    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

void ShaderStripper::writeFile(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream) {
        throw std::runtime_error(std::format("The shader package \"{}\" could not be written.", path.generic_string()));
    }
}

} // namespace haylen::content
