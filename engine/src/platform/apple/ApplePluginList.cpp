#include "platform/apple/ApplePluginList.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::platform {

std::vector<ApplePluginList::Plugin> ApplePluginList::read(const std::filesystem::path& folder) {
    const std::unique_ptr<io::Package> files = io::Package::openDirectory(folder);
    if (!files->exists(kFile)) {
        return {};
    }

    const std::string text = files->readText(kFile);
    std::vector<Plugin> plugins;
    try {
        const core::Json list = core::JsonValidator::parse(text, kFile);
        for (const core::Json& entry : list.at("plugins")) {
            plugins.push_back(readPlugin(entry));
        }
    } catch (const core::Json::exception& failure) {
        const std::string subject = std::format("The list of the plugins of the app \"{}\"", kFile);
        throw std::runtime_error(core::JsonValidator::describe(failure, text, subject) + " Build the app again with \"haylen app build\".");
    } catch (const std::invalid_argument& failure) {
        throw std::runtime_error(std::string(failure.what()) + " Build the app again with \"haylen app build\".");
    }

    return plugins;
}

ApplePluginList::Plugin ApplePluginList::readPlugin(const core::Json& entry) {
    std::optional<std::string> className;
    if (entry.contains("class")) {
        className = entry.at("class").get<std::string>();
    }

    std::vector<PluginManifest::AppleScene> scenes;
    for (const core::Json& scene : entry.at("scenes")) {
        scenes.push_back({.role = scene.at("role").get<std::string>(), .delegateClass = scene.at("delegateClass").get<std::string>(), .sceneClass = scene.at("sceneClass").get<std::string>()});
    }

    return {.id = entry.at("id").get<std::string>(), .className = std::move(className), .scenes = std::move(scenes), .parameters = entry.at("parameters").get<core::Json::object_t>()};
}

} // namespace haylen::platform
