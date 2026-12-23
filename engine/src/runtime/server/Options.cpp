#include "runtime/server/Options.hpp"

#include <charconv>
#include <format>
#include <stdexcept>

#include "haylen/core/EnumNames.hpp"

namespace haylen::platform::server {

Options Options::parse(std::span<const std::string_view> commandLine, const Environment& environment) {
    Options options;
    readEnvironment(options, environment);

    for (std::size_t index = 0; index < commandLine.size(); ++index) {
        const std::string_view argument = commandLine[index];
        if (argument == "--") {
            options.arguments.assign(commandLine.begin() + static_cast<std::ptrdiff_t>(index) + 1, commandLine.end());
            break;
        }

        if (argument == "--help") {
            options.help = true;
            continue;
        }

        if (argument == "--dev") {
            options.development = true;
            continue;
        }

        if (!argument.starts_with("--")) {
            if (options.package) {
                throw std::invalid_argument(std::format("The server plays one app, so it takes one folder or zip file, and \"{}\" is a second one.", argument));
            }

            options.package = std::filesystem::path(argument);
            continue;
        }

        if (index + 1 == commandLine.size()) {
            throw std::invalid_argument(std::format("The option \"{}\" takes a value. Write it after the option.", argument));
        }

        const std::string_view value = commandLine[++index];
        if (argument == "--dev-server") {
            options.developmentServer = std::string(value);
        } else if (argument == "--plugins") {
            options.plugins = std::filesystem::path(value);
        } else if (argument == "--data") {
            options.dataDirectory = std::filesystem::path(value);
        } else if (argument == "--tick-rate") {
            options.tickRate = readNumber(value, argument, 1, kMaxTickRate);
        } else if (argument == "--health-host") {
            options.healthHost = std::string(value);
        } else if (argument == "--health-port") {
            options.healthPort = readNumber(value, argument, 1, 65535);
        } else if (argument == "--stop-seconds") {
            options.stopSeconds = readNumber(value, argument, 0, kMaxStopSeconds);
        } else if (argument == "--log-format") {
            options.logFormat = readFormat(value, argument);
        } else {
            throw std::invalid_argument(std::format("The server has no option \"{}\". Run \"haylen-server --help\" to list its options.", argument));
        }
    }

    return options;
}

void Options::readEnvironment(Options& options, const Environment& environment) {
    if (const std::optional<std::string> data = environment("HAYLEN_SERVER_DATA")) {
        options.dataDirectory = std::filesystem::path(*data);
    }

    if (const std::optional<std::string> rate = environment("HAYLEN_SERVER_TICK_RATE")) {
        options.tickRate = readNumber(*rate, "HAYLEN_SERVER_TICK_RATE", 1, kMaxTickRate);
    }

    if (const std::optional<std::string> host = environment("HAYLEN_SERVER_HEALTH_HOST")) {
        options.healthHost = *host;
    }

    if (const std::optional<std::string> port = environment("HAYLEN_SERVER_HEALTH_PORT")) {
        options.healthPort = readNumber(*port, "HAYLEN_SERVER_HEALTH_PORT", 1, 65535);
    }

    if (const std::optional<std::string> seconds = environment("HAYLEN_SERVER_STOP_SECONDS")) {
        options.stopSeconds = readNumber(*seconds, "HAYLEN_SERVER_STOP_SECONDS", 0, kMaxStopSeconds);
    }

    if (const std::optional<std::string> format = environment("HAYLEN_SERVER_LOG_FORMAT")) {
        options.logFormat = readFormat(*format, "HAYLEN_SERVER_LOG_FORMAT");
    }
}

int Options::readNumber(std::string_view text, std::string_view name, int lowest, int highest) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc() || end != text.data() + text.size() || value < lowest || value > highest) {
        throw std::invalid_argument(std::format("The value of \"{}\" is \"{}\", and it takes a whole number from {} to {}.", name, text, lowest, highest));
    }

    return value;
}

core::Log::Format Options::readFormat(std::string_view text, std::string_view name) {
    const std::optional<core::Log::Format> format = core::EnumNames<core::Log::Format>::fromName(text);
    if (!format) {
        throw std::invalid_argument(std::format("The value of \"{}\" is \"{}\", and it takes \"text\" or \"jsonLines\".", name, text));
    }

    return *format;
}

} // namespace haylen::platform::server
