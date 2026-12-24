#include "runtime/Config.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/JsonValidator.hpp"

namespace haylen::lua {

Config Config::fromJson(const haylen::core::Json& section) {
    haylen::core::JsonValidator::requireKnownKeys(section, {"autoloads", "reload", "executionBudget", "memoryBudget", "hashSeed"}, "the \"lua\" section of \"haylen.json\"");
    Config config;

    if (const auto autoloads = section.find("autoloads"); autoloads != section.end()) {
        const bool listsNames = autoloads->is_array() && std::ranges::all_of(*autoloads, &haylen::core::Json::is_string);
        if (!listsNames) {
            throw std::invalid_argument("The value of \"lua.autoloads\" in \"haylen.json\" must be a list of module names.");
        }

        config.autoloads = autoloads->get<std::vector<std::string>>();
        if (std::ranges::find(config.autoloads, std::string()) != config.autoloads.end()) {
            throw std::invalid_argument("The \"lua.autoloads\" list in \"haylen.json\" has an empty module name.");
        }
    }

    if (const auto reload = section.find("reload"); reload != section.end()) {
        const std::optional<Reload> mode = reload->is_string() ? haylen::core::EnumNames<haylen::lua::Config::Reload>::fromName(reload->get_ref<const std::string&>()) : std::nullopt;
        if (!mode) {
            throw std::invalid_argument("The \"lua.reload\" value " + reload->dump() + " in \"haylen.json\" is unknown. It is \"module\" or \"restart\".");
        }

        config.reload = *mode;
    }

    if (const auto seconds = section.find("executionBudget"); seconds != section.end()) {
        if (!isWithin(*seconds, kMinExecutionBudget, kMaxExecutionBudget)) {
            throw std::invalid_argument("The \"lua.executionBudget\" value in \"haylen.json\" must be a number of seconds from 0.1 to 600.");
        }

        config.executionBudget = std::chrono::milliseconds(std::llround(seconds->get<double>() * 1000.0));
    }

    if (const auto megabytes = section.find("memoryBudget"); megabytes != section.end()) {
        if (!isWithin(*megabytes, kMinMemoryBudget, kMaxMemoryBudget)) {
            throw std::invalid_argument("The \"lua.memoryBudget\" value in \"haylen.json\" must be a number of megabytes from 16 to 4096.");
        }

        config.memoryBudget = static_cast<std::uint64_t>(std::llround(megabytes->get<double>() * 1024.0 * 1024.0));
    }

    if (const auto seed = section.find("hashSeed"); seed != section.end()) {
        if (!seed->is_number_unsigned() || seed->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
            throw std::invalid_argument("The \"lua.hashSeed\" value in \"haylen.json\" must be a whole number from 0 to 4294967295.");
        }

        config.hashSeed = seed->get<std::uint32_t>();
    }

    return config;
}

Config Config::fromConfig(const haylen::core::AppConfig& config) {
    const auto section = config.sections.find(kSection);
    return section != config.sections.end() ? fromJson(section->second) : Config{};
}

haylen::core::Json Config::toJson() const {
    haylen::core::Json json{{"autoloads", autoloads}, {"reload", haylen::core::EnumNames<haylen::lua::Config::Reload>::name(reload)}, {"executionBudget", static_cast<double>(executionBudget.count()) / 1000.0}, {"memoryBudget", static_cast<double>(memoryBudget) / (1024.0 * 1024.0)}};
    if (hashSeed) {
        json["hashSeed"] = *hashSeed;
    }

    return json;
}

bool Config::isWithin(const haylen::core::Json& value, double minimum, double maximum) noexcept {
    return value.is_number() && value.get<double>() >= minimum && value.get<double>() <= maximum;
}

} // namespace haylen::lua
