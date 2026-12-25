#include "runtime/headless/Player.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <exception>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "platform/LaunchOptions.hpp"
#include "runtime/EmbeddingService.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/DataFolder.hpp"
#include "runtime/headless/Device.hpp"

namespace haylen::platform::headless {

// The count of the frames is the one option of this player alone, and the rest of the command line is the one of every player, whose reader knows its options.
std::optional<Player::Options> Player::parse(std::vector<std::string> commandLine) {
    Options options;
    const auto separator = std::ranges::find(commandLine, "--");
    const auto frames = std::find(commandLine.begin(), separator, "--frames");
    if (frames != separator) {
        const auto count = std::next(frames);
        long long value = 0;
        if (count == separator || std::from_chars(count->data(), count->data() + count->size(), value).ptr != count->data() + count->size() || value <= 0) {
            return std::nullopt;
        }

        options.frames = value;
        commandLine.erase(frames, std::next(count));
    }

    std::vector<char*> arguments;
    arguments.reserve(commandLine.size());
    for (std::string& argument : commandLine) {
        arguments.push_back(argument.data());
    }

    const LaunchOptions launch = LaunchOptions::parse(static_cast<int>(arguments.size()), arguments.data());
    if (launch.package.empty() || !launch.ignored.empty()) {
        return std::nullopt;
    }

    options.plugins = launch.plugins;
    options.commandLine = std::move(commandLine);
    return options;
}

int Player::run(const Options& options) {
    try {
        return play(options);
    } catch (const std::exception& exception) {
        core::Log::error("{}", core::ExceptionText::describe(exception));
        return 1;
    }
}

// The device plays the frames of the player the way a platform does, until its window closes, and an app that cannot recover from its error ends the run, since no person reads its error screen. The apps keep their user data in a folder of each app under the folder that the run names, or under the one of the user in the temporary directory of the system.
int Player::play(const Options& options) {
    Device device(options.dataDirectory ? *options.dataDirectory : DataFolder::open());
    Process process(device.getRuntime());
    EmbeddingService& embedding = process.getEmbedding();
    if (!platform::Player::loadPlugins(options.plugins) || !embedding.launch(core::EmbeddingClient::Phase::Early) || !embedding.launch(core::EmbeddingClient::Phase::Platform)) {
        return embedding.getExitStatus();
    }

    std::vector<HaylenString> arguments;
    arguments.reserve(options.commandLine.size());
    for (const std::string& argument : options.commandLine) {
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

        static_cast<void>(device.refresh());

        ++frame;
        next += Device::kRefresh;
        std::this_thread::sleep_until(next);
    }

    embedding.destroy();
    return device.getErrorReports().empty() ? embedding.getExitStatus() : 1;
}

} // namespace haylen::platform::headless
