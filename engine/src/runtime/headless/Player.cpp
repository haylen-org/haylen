#include "runtime/headless/Player.hpp"

#include <charconv>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/EmbeddingService.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/Device.hpp"

namespace haylen::platform::headless {

std::optional<Player::Options> Player::parse(int argc, char** argv) {
    Options options;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument = argv[index];
        if (argument == "--") {
            options.arguments.assign(argv + index + 1, argv + argc);
            break;
        }

        if (argument == "--dev") {
            options.development = true;
        } else if (argument == "--plugins" && index + 1 < argc) {
            options.plugins = argv[++index];
        } else if (argument == "--frames" && index + 1 < argc) {
            const std::string_view count = argv[++index];
            long long value = 0;
            if (std::from_chars(count.data(), count.data() + count.size(), value).ptr != count.data() + count.size() || value <= 0) {
                return std::nullopt;
            }

            options.frames = value;
        } else if (options.package.empty() && !argument.starts_with("--")) {
            options.package = argument;
        } else {
            return std::nullopt;
        }
    }

    if (options.package.empty()) {
        return std::nullopt;
    }

    return options;
}

int Player::run(const Options& options) {
    try {
        return play(options);
    } catch (const std::exception& exception) {
        core::Log::error("{}", exception.what());
        return 1;
    }
}

// The device plays the frames of the player the way a platform does, until its window closes, and an app that cannot recover from its error ends the run, since no person reads its error screen. The apps keep their user data in a folder of each app under the folder that the run names, or under the temporary directory of the system.
int Player::play(const Options& options) {
    Device device(options.dataDirectory.value_or(std::filesystem::temp_directory_path() / "haylen-headless"));
    Process process(device.getRuntime());
    EmbeddingService& embedding = process.getEmbedding();
    if (!platform::Player::loadPlugins(options.plugins.value_or(std::filesystem::path{})) || !embedding.launch(core::EmbeddingClient::Phase::Early) || !embedding.launch(core::EmbeddingClient::Phase::Platform)) {
        return embedding.getExitStatus();
    }

    const std::vector<std::string> commandLine = getCommandLine(options);
    std::vector<HaylenString> arguments;
    arguments.reserve(commandLine.size());
    for (const std::string& argument : commandLine) {
        arguments.push_back(core::ContractValues::toC(std::string_view(argument)));
    }

    embedding.create({.arguments = arguments, .canHaltFrames = true});
    embedding.start();

    long long frame = 0;
    auto next = std::chrono::steady_clock::now();
    while (!device.isClosed()) {
        if (options.frames && frame >= *options.frames) {
            core::Log::error("The app did not quit within {} frames.", *options.frames);
            return 1;
        }

        const core::Engine* engine = platform::Player::getEngine();
        if (engine != nullptr && engine->getError() != nullptr && !engine->isRecoverable()) {
            break;
        }

        embedding.frame(std::chrono::duration<double>(kFrameTime).count());

        ++frame;
        next += kFrameTime;
        std::this_thread::sleep_until(next);
    }

    embedding.destroy();
    return device.getErrorReports().empty() ? embedding.getExitStatus() : 1;
}

// The player reads the package, the development session and the arguments of the app from a command line, as the desktop player does, while the process loaded the libraries of the plugins before it launched.
std::vector<std::string> Player::getCommandLine(const Options& options) {
    std::vector<std::string> commandLine{"haylen-headless", options.package.string()};
    if (options.development) {
        commandLine.emplace_back("--dev");
    }

    commandLine.emplace_back("--");
    commandLine.insert(commandLine.end(), options.arguments.begin(), options.arguments.end());
    return commandLine;
}

} // namespace haylen::platform::headless
