#include "platform/PluginManifest.hpp"

#include <cstdint>
#include <ranges>
#include <stdexcept>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::platform {

PluginManifest PluginManifest::read(const io::Package& package, std::string_view id) {
    const std::string path = io::Path::plugin(id, io::Path::kPluginManifestFile);
    const core::Json manifest = core::JsonValidator::parse(package.readText(path), path);
    if (!manifest.is_object()) {
        throw std::runtime_error("The file \"" + path + "\" of the package is not a JSON object.");
    }

    checkContract(manifest, path);

    const auto version = manifest.find("version");
    if (version == manifest.end() || !version->is_string()) {
        throw std::runtime_error("The file \"" + path + "\" of the package has no version.");
    }

    PluginManifest read;
    read.version = version->get<std::string>();
    read.dependencies = readDependencies(manifest, path);
    read.defaults = readDefaults(manifest, path);
    read.sections = readSectionNames(manifest, path);
    return read;
}

std::vector<std::string> PluginManifest::readConfigSections(const core::PluginSet& plugins, const io::Package& package) {
    std::vector<std::string> names;
    for (const std::string_view name : plugins.getConfigSections()) {
        names.emplace_back(name);
    }

    for (const std::string& id : core::AppConfig::readPlugins(package) | std::views::keys) {
        const PluginManifest manifest = read(package, id);
        names.insert(names.end(), manifest.sections.begin(), manifest.sections.end());
    }

    return names;
}

const std::string& PluginManifest::getVersion() const noexcept {
    return version;
}

const std::vector<std::string>& PluginManifest::getDependencies() const noexcept {
    return dependencies;
}

const core::Json& PluginManifest::getDefaults() const noexcept {
    return defaults;
}

const std::vector<std::string>& PluginManifest::getSections() const noexcept {
    return sections;
}

std::vector<std::string> PluginManifest::readSectionNames(const core::Json& manifest, const std::string& path) {
    const auto declared = manifest.find("sections");
    if (declared == manifest.end()) {
        return {};
    }

    if (!declared->is_object()) {
        throw std::runtime_error("The \"sections\" of \"" + path + "\" in the package is not an object of the sections of \"haylen.json\" that the plugin reads, each with its JSON Schema.");
    }

    std::vector<std::string> names;
    for (const auto& item : declared->items()) {
        names.push_back(item.key());
    }

    return names;
}

// The contract is the version of the plugin contract of Haylen that the plugin was written for, a whole number from 1.
void PluginManifest::checkContract(const core::Json& manifest, const std::string& path) {
    const auto contract = manifest.find("contract");
    if (contract == manifest.end() || core::JsonNumber::toWhole(*contract).value_or(0) < 1) {
        throw std::runtime_error("The file \"" + path + "\" of the package has no \"contract\", the version of the plugin contract of Haylen that the plugin was written for, such as 1.");
    }
}

std::vector<std::string> PluginManifest::readDependencies(const core::Json& manifest, const std::string& path) {
    const auto declared = manifest.find("dependencies");
    if (declared == manifest.end()) {
        return {};
    }

    if (!declared->is_object()) {
        throw std::runtime_error("The \"dependencies\" of \"" + path + "\" in the package is not an object of plugin ids with the oldest version that the plugin works with, such as {\"cloud\": \"1.2\"}.");
    }

    std::vector<std::string> ids;
    for (const auto& [id, version] : declared->items()) {
        if (!version.is_string()) {
            throw std::runtime_error("The dependency \"" + id + "\" of \"" + path + "\" in the package has no version, such as \"1.2\".");
        }

        ids.push_back(id);
    }

    return ids;
}

core::Json PluginManifest::readDefaults(const core::Json& manifest, const std::string& path) {
    core::Json values = core::Json::object();
    const auto declared = manifest.find("parameters");
    if (declared == manifest.end()) {
        return values;
    }

    if (!declared->is_object()) {
        throw std::runtime_error("The \"parameters\" of \"" + path + "\" in the package is not an object of parameters by name.");
    }

    for (const auto& [name, parameter] : declared->items()) {
        if (!parameter.is_object()) {
            throw std::runtime_error("The parameter \"" + name + "\" of \"" + path + "\" in the package is not an object with its \"type\" and \"description\".");
        }

        if (parameter.contains("default")) {
            values[name] = parameter.at("default");
        }
    }

    return values;
}

} // namespace haylen::platform
