#include "platform/LaunchOptions.hpp"

#include <filesystem>
#include <string>
#include <string_view>

#include "platform/FileUrl.hpp"

namespace haylen::platform {

// Options of the player start with two dashes, other options with two dashes are left to the system without a value, and everything after `--` belongs to the app.
LaunchOptions LaunchOptions::parse(int argc, char** argv) {
    LaunchOptions options;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument = argv[index];
        const bool hasValue = index + 1 < argc;
        if (argument == "--") {
            options.arguments.assign(argv + index + 1, argv + argc);
            break;
        }

        if (argument == "--dev") {
            options.development = true;
        } else if (argument == "--dev-server" && hasValue) {
            options.development = true;
            options.developmentServer = argv[++index];
        } else if (argument == "--native" && hasValue) {
            options.nativeFolders.emplace_back(argv[++index]);
        } else if (argument == "--licenses" && hasValue) {
            options.licenses = argv[++index];
        } else if (argument == "--plugins" && hasValue) {
            options.plugins = argv[++index];
        } else if (argument == "--graphics-api" && hasValue) {
            options.graphicsApi = argv[++index];
        } else if (argument == "--link" && hasValue) {
            options.link = argv[++index];
        } else if (argument == "--file" && hasValue) {
            const std::string_view file = argv[++index];
            options.link = FileUrl::fromPath(std::filesystem::path(std::u8string(file.begin(), file.end())));
        } else if (argument.starts_with('-') && !argument.starts_with("--") && hasValue) {
            options.ignored.emplace_back(argument);
            ++index;
        } else if (!argument.starts_with('-') && options.package.empty()) {
            options.package = argument;
        } else {
            options.ignored.emplace_back(argument);
        }
    }

    return options;
}

} // namespace haylen::platform
