#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Features3D.hpp"

namespace haylen::tools::content {

// Writes the shader packages of 3D that an app carries in the folder `haylen-shaders` of its package, from the full packages of the SDK: every package that the features of 3D of the app need, each with the variants whose features the app declares, and none for an app whose list is empty. An app without the key carries every package as it is. A Debug and a Release build of the app strip alike.
class ShaderStripper final {
  public:
    // A package of 3D: the variants it keeps of all of them and its bytes, against those of the full package of the SDK, 0 kept for a package that the app leaves out.
    struct Package {
        std::string name;
        std::size_t keptVariants = 0;
        std::size_t variants = 0;
        std::uint64_t bytes = 0;
        std::uint64_t fullBytes = 0;
    };

    ShaderStripper() = delete;

    // Measures the packages and writes them into the folder `haylen-shaders` under the output, which loses the packages of earlier runs that the features leave out, or only measures them without an output. Throws `std::invalid_argument` for an SDK folder without a package of 3D, which names the command that builds the SDK.
    [[nodiscard]] static std::vector<Package> strip(const std::filesystem::path& sdk, const graphics3d::Features3D& features, const std::optional<std::filesystem::path>& output);

  private:
    [[nodiscard]] static std::vector<std::uint8_t> readFile(const std::filesystem::path& path);
    static void writeFile(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes);
};

} // namespace haylen::tools::content
