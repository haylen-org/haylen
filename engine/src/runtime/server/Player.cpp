#include "runtime/server/Player.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <thread>
#include <utility>

#include "content/FolderStoreFiles.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/Event.hpp"
#include "io/CompositePackage.hpp"
#include "platform/ExecutableFolder.hpp"
#include "runtime/EmbeddingService.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/ProcessorCheck.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/headless/Device.hpp"
#include "runtime/headless/SystemEvents.hpp"
#include "runtime/server/EnvironmentVariables.hpp"
#include "runtime/server/HealthServer.hpp"
#include "runtime/server/Metrics.hpp"
#include "runtime/server/StopSignals.hpp"
#include "runtime/server/TickClock.hpp"

namespace haylen::platform::server {

int Player::main(int argc, char** argv) {
    if (!ProcessorCheck::require()) {
        return 1;
    }

    const std::vector<std::string_view> commandLine(argv + 1, argv + argc);
    try {
        const Options options = Options::parse(commandLine, &EnvironmentVariables::read);
        if (options.help) {
            std::fputs(kUsage.data(), stdout);
            return 0;
        }

        return run(options);
    } catch (const std::invalid_argument& error) {
        std::fprintf(stderr, "%s\n%s", error.what(), kUsage.data());
        return 2;
    }
}

int Player::run(const Options& options) {
    try {
        return play(options);
    } catch (const std::exception& exception) {
        core::Log::error("{}", core::ExceptionText::describe(exception));
        return 1;
    }
}

// The device plays the ticks of the player the way a platform plays frames, until the app quits, an error stops it outside development or the stop signals end it. The health server answers between the ticks, on the frame thread.
int Player::play(const Options& options) {
    core::Log::setFormat(options.logFormat);

    headless::Device device(options.dataDirectory);
    const auto signals = std::make_shared<StopSignals>();
    Process::Runtime runtime = device.getRuntime();
    runtime.name = "server";
    runtime.windowLaunchReason = kLaunchReason;
    // clang-format off
    runtime.openBundledPackage = [data = options.dataDirectory] {
        return openBundledPackage(data);
    };
    runtime.provide = [provide = runtime.provide, signals](RuntimePlugin& plugin) {
        provide(plugin);
        plugin.addCapability(signals);
    };
    runtime.pickFrameRate = [&options](int asked) {
        return getTickRate(options, asked);
    };
    // clang-format on

    // Whether the app that plays drew its first complete frame. A later frame that still loads something leaves the players of the server where they are, while another app starts anew.
    bool played = false;
    Process process(runtime);
    signals->listen();
    EmbeddingService& embedding = process.getEmbedding();
    if (!platform::Player::loadPlugins(options.plugins.value_or(std::filesystem::path{})) || !embedding.launch(core::EmbeddingClient::Phase::Early) || !embedding.launch(core::EmbeddingClient::Phase::Platform)) {
        return embedding.getExitStatus();
    }

    Metrics metrics(std::chrono::steady_clock::now());
    std::optional<HealthServer> health;
    if (options.healthPort) {
        // clang-format off
        health.emplace(options.healthHost, *options.healthPort, [&metrics](std::string_view path) {
            return metrics.answer(path, std::chrono::steady_clock::now());
        });
        // clang-format on
        core::Log::info("The health checks of the server answer on port {}.", health->getPort());
    }

    const std::vector<std::string> commandLine = getCommandLine(options);
    std::vector<HaylenString> arguments;
    arguments.reserve(commandLine.size());
    for (const std::string& argument : commandLine) {
        arguments.push_back(core::ContractValues::toC(std::string_view(argument)));
    }

    // clang-format off
    embedding.listen(core::ContractCallback::make<core::EmbeddingClient::Report>([&played](const core::EmbeddingClient::Report& report) {
        if (report.kind == core::EmbeddingClient::ReportKind::Started || report.kind == core::EmbeddingClient::ReportKind::Stopped) {
            played = false;
        }
    }), {.owner = process.getKernel().getOwner()});
    // clang-format on

    embedding.create({.arguments = arguments, .canHaltFrames = true, .unseen = true});
    embedding.start();

    const bool development = options.development || options.developmentServer.has_value();
    int handledSignals = 0;
    bool stopped = false;
    std::optional<std::chrono::steady_clock::time_point> stopDeadline;
    TickClock clock(std::chrono::steady_clock::now());
    while (!device.isClosed()) {
        // The first stop signal asks the app to quit and the second one stops the server at once.
        const int received = signals->getCount();
        if (received > handledSignals) {
            handledSignals = received;
            if (stopDeadline) {
                core::Log::warning("The server stops at once, since it received a second stop signal.");
                stopped = true;
                break;
            }

            core::Log::info("The server stops once the app quits, within {} seconds.", options.stopSeconds);
            metrics.setStopping();
            process.postEvent({.type = Event::Type::QuitRequested});
            stopDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(options.stopSeconds);
        }

        if (stopDeadline && std::chrono::steady_clock::now() >= *stopDeadline) {
            core::Log::warning("The app did not quit within {} seconds of the stop signal, so the server stops it.", options.stopSeconds);
            stopped = true;
            break;
        }

        // No person reads the error screen of a server, so an error ends it outside development, where a fix that reloads resumes the app.
        const core::Engine* engine = platform::Player::getEngine();
        const bool failed = engine != nullptr && engine->getError() != nullptr;
        if (failed && !development) {
            break;
        }

        played = engine != nullptr && (played || engine->isFrameComplete());
        metrics.setPlaying(played && !failed);

        const int rate = getTickRate(options, device.getFrameRate());
        const auto period = std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(1.0 / rate));
        metrics.setTickRate(rate);

        const auto started = std::chrono::steady_clock::now();
        headless::SystemEvents::deliver();
        embedding.frame(1.0 / rate);
        if (health) {
            health->poll();
        }

        const auto ended = std::chrono::steady_clock::now();
        const TickClock::Tick tick = clock.end(ended, period);
        metrics.recordTick(ended - started, tick.late);
        metrics.addSkipped(tick.skipped);

        std::this_thread::sleep_until(clock.getNext());
    }

    embedding.destroy();
    if (stopped || !device.getErrorReports().empty()) {
        return 1;
    }

    return embedding.getExitStatus();
}

// The release of a server ships next to the executable, in the folder `app` with the shards of the packs in `packs`, and a development build may ship its package as `app.zip` instead. The content store of the release lives in the data folder of the server.
std::shared_ptr<io::Package> Player::openBundledPackage(const std::filesystem::path& dataDirectory) {
    const std::optional<std::filesystem::path> folder = ExecutableFolder::get();
    if (!folder) {
        throw std::runtime_error("The server could not find the folder of its executable, where the app ships. Name the folder or the zip file of the app to play.");
    }

    const content::Bootstrap* bootstrap = content::Bootstrap::find();
    if (bootstrap == nullptr && !std::filesystem::is_directory(*folder / "app")) {
        return io::Package::open(*folder / "app.zip");
    }

    std::shared_ptr<io::Package> files = io::Package::openFolder(*folder / "app");
    if (std::filesystem::is_directory(*folder / "packs")) {
        files = std::make_shared<io::CompositePackage>("app", std::vector<std::shared_ptr<const io::Package>>{files, io::Package::openFolder(*folder / "packs")});
    }

    // clang-format off
    return content::BundledPackage::open(std::move(files), bootstrap, [dataDirectory](std::string_view identifier) {
        return std::make_unique<content::FolderStoreFiles>(dataDirectory / "content" / std::string(identifier));
    });
    // clang-format on
}

// The player reads the package, the development session and the arguments of the app from a command line, as the desktop player does, while the process loaded the libraries of the plugins before it launched.
std::vector<std::string> Player::getCommandLine(const Options& options) {
    std::vector<std::string> commandLine{"haylen-server"};
    if (options.package) {
        commandLine.push_back(options.package->string());
    }

    if (options.development) {
        commandLine.emplace_back("--dev");
    }

    if (options.developmentServer) {
        commandLine.emplace_back("--dev-server");
        commandLine.push_back(*options.developmentServer);
    }

    commandLine.emplace_back("--");
    commandLine.insert(commandLine.end(), options.arguments.begin(), options.arguments.end());
    return commandLine;
}

// The tick rate of the options wins over the frame rate that the app asks for in `window.frameRate`.
int Player::getTickRate(const Options& options, int appFrameRate) noexcept {
    if (options.tickRate) {
        return *options.tickRate;
    }

    return appFrameRate > 0 ? appFrameRate : kDefaultTickRate;
}

} // namespace haylen::platform::server
