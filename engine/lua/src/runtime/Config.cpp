#include "runtime/Config.hpp"

#include <cmath>
#include <cstdint>
#include <format>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::lua {

Config Config::fromJson(const haylen::core::Json& section) {
    const haylen::core::JsonReader reader = haylen::core::JsonReader::fromSection(section, haylen::io::Path::kAppConfigFile, kSection);
    reader.requireObject(kSectionKeys);

    Config config;
    if (const std::optional<haylen::core::JsonReader> autoloads = reader.find("autoloads")) {
        config.autoloads = autoloads->readList<std::string>(&Config::readModuleName);
    }

    if (const std::optional<haylen::core::JsonReader> seconds = reader.find("executionBudget")) {
        config.executionBudget = std::chrono::milliseconds(std::llround(readWithin(*seconds, kMinExecutionBudget, kMaxExecutionBudget, "seconds") * 1000.0));
    }

    if (const std::optional<haylen::core::JsonReader> megabytes = reader.find("memoryBudget")) {
        config.memoryBudget = static_cast<std::uint64_t>(std::llround(readWithin(*megabytes, kMinMemoryBudget, kMaxMemoryBudget, "megabytes") * 1024.0 * 1024.0));
    }

    reader.readInto("reload", config.reload);
    reader.readInto("collector", config.collector);
    reader.readInto("hashSeed", config.hashSeed);
    return config;
}

Config Config::fromConfig(const haylen::core::AppConfig& config) {
    const auto section = config.sections.find(kSection);
    return section != config.sections.end() ? fromJson(section->second) : Config{};
}

haylen::core::Json Config::toJson() const {
    haylen::core::Json json{{"autoloads", autoloads}, {"reload", haylen::core::EnumNames<haylen::lua::Config::Reload>::name(reload)}, {"collector", haylen::core::EnumNames<haylen::lua::Config::Collector>::name(collector)}, {"executionBudget", static_cast<double>(executionBudget.count()) / 1000.0}, {"memoryBudget", static_cast<double>(memoryBudget) / (1024.0 * 1024.0)}};
    if (hashSeed) {
        json["hashSeed"] = *hashSeed;
    }

    return json;
}

std::string Config::readModuleName(const haylen::core::JsonReader& reader) {
    std::string name = reader.readText();
    if (name.empty()) {
        reader.fail("the name of a module");
    }

    return name;
}

double Config::readWithin(const haylen::core::JsonReader& reader, double minimum, double maximum, std::string_view unit) {
    const double number = reader.readNumber();
    if (number < minimum || number > maximum) {
        reader.fail(std::format("a number of {} from {} to {}", unit, minimum, maximum));
    }

    return number;
}

} // namespace haylen::lua
