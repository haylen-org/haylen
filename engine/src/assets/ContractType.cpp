#include "assets/ContractType.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "io/LentPackageReader.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::assets {

ContractType::ContractType(TypeClient type) : client(type) {
    const TypeClient::Description description = client.describe();
    name = std::string(description.name);
    reloads = description.reloads;
    if (!isTypeName(name)) {
        throw std::invalid_argument("The asset type \"" + name + "\" of a plugin needs a name that starts with the id of its plugin and a dot, followed by a name in \"camelCase\", such as \"audio-sofa.hrtfSet\".");
    }

    client.listExtensions(HaylenSink{.write = &ContractType::collectExtension, .user = &extensions});
    client.listOptions(HaylenSink{.write = &ContractType::collectOption, .user = &options});
    for (const std::string& extension : extensions) {
        if (extension.size() < 2 || !extension.starts_with('.')) {
            throw std::invalid_argument("The extension \"" + extension + "\" of the asset type \"" + name + "\" is not one dot followed by a name, such as \".sofa\".");
        }
    }
}

// The manager refuses the options that the type does not list and the options that every load keeps for itself, so the type checks only the values of its options as it decodes.
ContractType::Description ContractType::describe() const {
    Description description;
    description.name = name;
    description.extensions = extensions;
    description.options = options;
    description.normalize = [](const core::Json& given) { return given; };
    description.decode = [type = client](Manager::Request& request) { return decode(type, request); };
    // clang-format off
    description.finalize = [](std::shared_ptr<ContractAsset> asset, const Manager::Request&) {
        asset->getClient().finalize();
        return asset;
    };
    // clang-format on
    description.dependencies = [](const std::shared_ptr<ContractAsset>& asset, const Manager::Request&) { return listDependencies(*asset); };
    if (reloads) {
        description.reload = [](const std::shared_ptr<ContractAsset>& asset, Manager::Request& request) { reload(*asset, request); };
    }

    return description;
}

void ContractType::collectExtension(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const TypeClient::Extension extension = TypeClient::Extension::fromC(*static_cast<const HaylenAssetsTypeExtension*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(extension.text);
    });
    // clang-format on
}

void ContractType::collectOption(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const TypeClient::Option option = TypeClient::Option::fromC(*static_cast<const HaylenAssetsTypeOption*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(option.name);
    });
    // clang-format on
}

void ContractType::collectDependency(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const AssetClient::Dependency dependency = AssetClient::Dependency::fromC(*static_cast<const HaylenAssetsAssetDependency*>(item));
        static_cast<std::vector<Manager::Dependency>*>(user)->push_back({.type = std::string(dependency.type), .path = std::string(dependency.path), .options = core::Json::object()});
    });
    // clang-format on
}

// The name is the id of a plugin, words of lowercase letters, digits and dashes joined by dots, then a dot and a name in `camelCase`, and only the engine takes the prefix `haylen.`.
bool ContractType::isTypeName(std::string_view text) noexcept {
    const std::size_t dot = text.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 == text.size() || text.starts_with("haylen.")) {
        return false;
    }

    const std::string_view plugin = text.substr(0, dot);
    const std::string_view type = text.substr(dot + 1);
    const bool pluginLetters = std::ranges::all_of(plugin, [](char letter) { return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '-' || letter == '.'; });
    const bool typeLetters = std::ranges::all_of(type, [](char letter) { return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9'); });
    return pluginLetters && typeLetters && plugin.front() >= 'a' && plugin.front() <= 'z' && type.front() >= 'a' && type.front() <= 'z';
}

AssetClient::Request ContractType::ask(const Manager::Request& request) {
    return {.path = request.path, .options = core::VariantJson::fromJson(request.options)};
}

io::PackageReaderClient ContractType::lend(std::vector<std::uint8_t> bytes) {
    auto content = std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
    return io::LentPackageReader::lend(std::make_shared<io::MemoryReader>(std::move(content)));
}

// Options whose values the type refuses fail the load as options do, and every other failure keeps its sentence, which the manager reports as a file that does not read.
std::shared_ptr<ContractAsset> ContractType::decode(TypeClient type, Manager::Request& request) {
    const AssetClient::Request asked = ask(request);
    try {
        const AssetClient asset = type.decode(lend(std::move(request.bytes)), asked);
        return std::make_shared<ContractAsset>(asset, request.type, request.path);
    } catch (const core::ContractError& failure) {
        if (failure.getResult() == HAYLEN_RESULT_INVALID) {
            throw LoadError(LoadError::Problem::Options, failure.what());
        }

        throw;
    }
}

std::vector<Manager::Dependency> ContractType::listDependencies(const ContractAsset& asset) {
    std::vector<Manager::Dependency> dependencies;
    asset.getClient().listDependencies(HaylenSink{.write = &ContractType::collectDependency, .user = &dependencies});
    return dependencies;
}

void ContractType::reload(const ContractAsset& asset, Manager::Request& request) {
    const AssetClient::Request asked = ask(request);
    asset.getClient().reload(lend(std::move(request.bytes)), asked);
}

} // namespace haylen::assets
