#pragma once

#include <filesystem>
#include <memory>
#include <optional>

#include "haylen/gpu/Api.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::platform {

// The full shader packages of 3D that the SDK keeps for its players in `share/haylen/shaders/haylen-shaders`, next to the folder `bin` that holds the desktop player and the headless player, in an installed SDK and in the tree that builds them alike. A folder or a zip file that a player runs from a path, or that an app in the player launches or embeds, and that holds no folder `haylen-shaders` of its own, as the folder of an app in development, plays with them, while a built app always carries its own folder with the variants that its features of 3D keep.
class SdkShaders final {
  public:
    SdkShaders() = delete;

    // The packages that the SDK keeps for the player that runs, for the graphics API that it draws through: those that a page downloads, as `PageShaders` tells, or those of the folder that `find` tells, or null for a player that sits in no SDK that keeps them.
    [[nodiscard]] static std::shared_ptr<const io::Package> open(gpu::Api api);

    // The folder that holds `haylen-shaders` for the player that runs, or nothing when the player sits in no SDK that keeps them.
    [[nodiscard]] static std::optional<std::filesystem::path> find();

    // The folder that holds `haylen-shaders` for a player in the folder `bin`, or nothing when the folder next to it keeps none.
    [[nodiscard]] static std::optional<std::filesystem::path> find(const std::filesystem::path& bin);

    // The package as it is when it holds the folder `haylen-shaders` or no SDK folder is given, and otherwise the package with the packages of the folder under `haylen-shaders`, keeping the folder and the location of the package.
    [[nodiscard]] static std::shared_ptr<io::Package> mount(std::shared_ptr<io::Package> package, const std::optional<std::filesystem::path>& sdk);

    // The package with the packages that `open` returned, or as it is for null.
    [[nodiscard]] static std::shared_ptr<io::Package> mount(std::shared_ptr<io::Package> package, std::shared_ptr<const io::Package> sdk);
};

} // namespace haylen::platform
