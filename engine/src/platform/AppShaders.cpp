#include "platform/AppShaders.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "content/ReleasePackage.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "io/CompositePackage.hpp"
#include "io/FolderPackage.hpp"
#include "platform/SdkShaders.hpp"

namespace haylen::platform {

AppShaders::AppShaders(std::shared_ptr<const core::Engine::ShaderHost> offered) noexcept : around(std::move(offered)) {}

std::shared_ptr<io::Package> AppShaders::mount(std::shared_ptr<io::Package> package) {
    source = Source::Own;
    if (!package->list(io::Path::kShadersDirectory).empty() || std::dynamic_pointer_cast<content::ReleasePackage>(package) != nullptr) {
        return package;
    }

    if (around != nullptr) {
        source = Source::Around;
        const std::string name(package->getName());
        std::vector<std::shared_ptr<const io::Package>> layers{std::move(package), around->packages};
        return std::make_shared<io::CompositePackage>(name, std::move(layers));
    }

    const std::optional<std::filesystem::path> sdk = SdkShaders::find();
    source = sdk ? Source::Sdk : Source::Own;
    return SdkShaders::mount(std::move(package), sdk);
}

const core::Engine::ShaderHost* AppShaders::getHost() const noexcept {
    return source == Source::Around ? around.get() : nullptr;
}

std::shared_ptr<const core::Engine::ShaderHost> AppShaders::offer(std::shared_ptr<const io::Package> package, const core::AppConfig& config) const {
    if (around != nullptr) {
        return around;
    }

    if (source == Source::Sdk || package->list(io::Path::kShadersDirectory).empty()) {
        return nullptr;
    }

    const auto written = config.sections.find("graphics3d");
    core::Json settings = written != config.sections.end() ? written->second : core::Json::object();
    auto packages = std::make_shared<io::FolderPackage>(std::move(package), std::string(io::Path::kShadersDirectory));
    return std::make_shared<core::Engine::ShaderHost>(core::Engine::ShaderHost{.app = config.name, .settings = std::move(settings), .packages = std::move(packages)});
}

} // namespace haylen::platform
