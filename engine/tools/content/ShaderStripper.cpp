#include "content/ShaderStripper.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>

#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderPackageWriter.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::tools::content {

std::vector<ShaderStripper::Package> ShaderStripper::strip(const std::filesystem::path& sdk, const graphics3d::Features3D& features, const std::optional<std::vector<std::uint8_t>>& targets, const std::optional<std::filesystem::path>& output) {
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

        // A package without the key of the app, or whose every variant the features of the app keep, keeps every variant, and otherwise it keeps those whose features the app declares, in the languages of the app. A package that the app needs whole stays as the SDK holds it.
        // clang-format off
        const auto declares = [&](const graphics::ShaderPackage::Program& program) {
            return !features.isDeclared() || !features.findMissing(full->getFeatureNames(program.key)).has_value();
        };
        written.keptVariants = static_cast<std::size_t>(std::ranges::count_if(full->getPrograms(), [&](const graphics::ShaderPackage::Program& program) {
            return declares(program) && std::ranges::any_of(program.codes, [&](const graphics::ShaderPackage::Code& code) { return !isLeftOut(code.target, targets); });
        }));
        // clang-format on
        if (written.keptVariants != written.variants || holdsOther(*full, targets)) {
            bytes = graphics::ShaderPackageWriter::strip(*full, declares, targets);
        }

        if (folder) {
            writeFile(*folder / std::format("{}.shader", name), bytes);
        }

        written.bytes = bytes.size();
        packages.push_back(std::move(written));
    }

    return packages;
}

void ShaderStripper::trim(const std::filesystem::path& file, const std::optional<std::vector<std::uint8_t>>& targets) {
    const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(readFile(file));
    if (holdsOther(*package, targets)) {
        writeFile(file, graphics::ShaderPackageWriter::strip(*package, [](const graphics::ShaderPackage::Program&) { return true; }, targets));
    }
}

bool ShaderStripper::isLeftOut(std::uint8_t target, const std::optional<std::vector<std::uint8_t>>& targets) {
    return targets && std::ranges::find(*targets, target) == targets->end();
}

bool ShaderStripper::holdsOther(const graphics::ShaderPackage& package, const std::optional<std::vector<std::uint8_t>>& targets) {
    return std::ranges::any_of(package.getTargets(), [&targets](std::uint8_t target) { return isLeftOut(target, targets); });
}

std::vector<std::uint8_t> ShaderStripper::readFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream) {
        throw std::invalid_argument(std::format("The shader package \"{}\" does not exist. Build the SDK again with \"haylen sdk build\" and then the app.", path.generic_string()));
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(stream.tellg()));
    stream.seekg(0);
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!stream) {
        throw std::runtime_error(std::format("The shader package \"{}\" could not be read. Build the SDK again with \"haylen sdk build\" and then the app.", path.generic_string()));
    }

    return bytes;
}

void ShaderStripper::writeFile(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream) {
        throw std::runtime_error(std::format("The shader package \"{}\" could not be written.", path.generic_string()));
    }
}

} // namespace haylen::tools::content
