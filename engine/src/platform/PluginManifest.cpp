#include "platform/PluginManifest.hpp"

#include <cstdint>
#include <stdexcept>
#include <utility>

#include "core/EnvironmentText.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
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
    return read;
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

        // The value of a secret parameter never reaches the package, so its default names only the variable that the build reads.
        const auto secret = parameter.find("secret");
        const bool isSecret = secret != parameter.end() && secret->is_boolean() && secret->get<bool>();
        if (parameter.contains("default") && !isSecret) {
            core::Json value = parameter.at("default");
            core::EnvironmentText::settle(value, path);
            values[name] = std::move(value);
        }
    }

    return values;
}

} // namespace haylen::platform
