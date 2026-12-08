#include "platform/SdkShaders.hpp"

#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "haylen/io/Path.hpp"
#include "io/CompositePackage.hpp"
#include "platform/ExecutableFolder.hpp"

namespace haylen::platform {

std::optional<std::filesystem::path> SdkShaders::find() {
    const std::optional<std::filesystem::path> executable = ExecutableFolder::get();
    if (!executable) {
        return std::nullopt;
    }

    return find(*executable);
}

std::optional<std::filesystem::path> SdkShaders::find(const std::filesystem::path& bin) {
    const std::filesystem::path folder = bin.parent_path() / "share" / "haylen" / "shaders";
    std::error_code error;
    return std::filesystem::is_directory(folder / io::Path::kShadersDirectory, error) ? std::optional(folder) : std::nullopt;
}

std::shared_ptr<io::Package> SdkShaders::mount(std::shared_ptr<io::Package> package, const std::optional<std::filesystem::path>& sdk) {
    if (!sdk || !package->list(io::Path::kShadersDirectory).empty()) {
        return package;
    }

    const std::string name(package->getName());
    std::vector<std::shared_ptr<const io::Package>> layers{std::move(package), io::Package::openDirectory(*sdk)};
    return std::make_shared<io::CompositePackage>(name, std::move(layers));
}

} // namespace haylen::platform
