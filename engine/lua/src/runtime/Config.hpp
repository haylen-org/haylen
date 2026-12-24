#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::core {
struct AppConfig;
class JsonReader;
} // namespace haylen::core

namespace haylen::lua {

// The settings of the Lua of an app, from the `lua` section of `haylen.json`, which the core keeps as it is for the Lua application to read: the autoloads, how a changed module applies in development, the execution budget of development and the seed of the hashes of strings.
struct Config {
    // A changed module reloads in place with the state of the app, or restarts the app. Changes that cannot apply in place restart it either way.
    enum class Reload : std::uint8_t {
        Module,
        Restart,
    };

    // Lua modules that load before the first scene and live for the whole app.
    std::vector<std::string> autoloads;

    Reload reload = Reload::Module;

    // The time that the code of an app in development may run in each entry of the host, such as one frame, before the engine cancels the app.
    std::chrono::milliseconds executionBudget{5000};

    // The bytes that the Lua state of an app in development may hold before the engine cancels the app.
    std::uint64_t memoryBudget = std::uint64_t{1024} * 1024 * 1024;

    // The seed of the hashes of strings, which sets the order that `pairs` visits string keys in, so every Lua state with the same seed visits them in the same order on every machine. Without one, each Lua state takes a seed of its own.
    std::optional<std::uint32_t> hashSeed;

    // The section of `haylen.json` that holds the settings.
    static constexpr std::string_view kSection = "lua";

    // The keys that the section takes.
    static constexpr std::array<std::string_view, 5> kSectionKeys{"autoloads", "reload", "executionBudget", "memoryBudget", "hashSeed"};

    // The bounds of `lua.executionBudget` in seconds.
    static constexpr double kMinExecutionBudget = 0.1;
    static constexpr double kMaxExecutionBudget = 600.0;

    // The bounds of `lua.memoryBudget` in megabytes.
    static constexpr double kMinMemoryBudget = 16.0;
    static constexpr double kMaxMemoryBudget = 4096.0;

    // Reads every present field of the section and validates it. Throws `std::invalid_argument` with the offending field on bad values.
    [[nodiscard]] static Config fromJson(const haylen::core::Json& section);

    // Reads the section that the configuration of the app kept, or the defaults when `haylen.json` has none.
    [[nodiscard]] static Config fromConfig(const haylen::core::AppConfig& config);
    [[nodiscard]] haylen::core::Json toJson() const;

  private:
    [[nodiscard]] static std::string readModuleName(const haylen::core::JsonReader& reader);
    [[nodiscard]] static double readWithin(const haylen::core::JsonReader& reader, double minimum, double maximum, std::string_view unit);
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::Config::Reload> : EnumTable<haylen::lua::Config::Reload> {
    static constexpr std::array<Entry, 2> kNames{{{"module", Value::Module}, {"restart", Value::Restart}}};
};

} // namespace haylen::core
