#include "runtime/EmbeddingService.hpp"

#include <cstddef>
#include <exception>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform {

bool EmbeddingService::launch(core::EmbeddingClient::Phase phase) noexcept {
    static_assert(static_cast<int>(core::EmbeddingClient::Phase::Early) == static_cast<int>(core::Kernel::Phase::Early));
    static_assert(static_cast<int>(core::EmbeddingClient::Phase::Platform) == static_cast<int>(core::Kernel::Phase::Platform));
    static_assert(static_cast<int>(core::EmbeddingClient::Phase::Ready) == static_cast<int>(core::Kernel::Phase::Ready));
    return Player::launchProcess(static_cast<core::Kernel::Phase>(phase));
}

// The player reads the command line as `main` hands it over, so the arguments live in strings of their own for the call.
void EmbeddingService::create(const core::EmbeddingClient::Options& options) {
    if (options.arguments.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The command line of the player needs the program as its first argument.");
    }

    std::vector<std::string> arguments;
    arguments.reserve(options.arguments.size());
    for (const HaylenString argument : options.arguments) {
        arguments.emplace_back(core::ContractValues::fromC(argument));
    }

    std::vector<char*> argv;
    argv.reserve(arguments.size());
    for (std::string& argument : arguments) {
        argv.push_back(argument.data());
    }

    const Player::Options allowed{.audioDevice = options.audioDevice, .keepsWindowAfterFailure = options.keepsWindowAfterFailure, .overlaysEveryPackage = options.overlaysEveryPackage, .canHaltFrames = options.canHaltFrames};
    Player::create(static_cast<int>(argv.size()), argv.data(), allowed);
}

void EmbeddingService::start() {
    Player::initialize();
}

void EmbeddingService::frame(double seconds) noexcept {
    BoundaryGuard::run(__func__, [seconds] { Player::frame(seconds); });
}

void EmbeddingService::suspend() noexcept {
    BoundaryGuard::run(__func__, [] { Player::setPaused(true); });
}

void EmbeddingService::resume() noexcept {
    BoundaryGuard::run(__func__, [] { Player::setPaused(false); });
}

void EmbeddingService::destroy() noexcept {
    BoundaryGuard::run(__func__, [] { Player::cleanup(); });
}

void EmbeddingService::shutdown() noexcept {
    Player::shutdownProcess();
}

// The service holds the callback before anything can fail, so a refused listener is released too.
void EmbeddingService::listen(HaylenCallback listener, const core::EmbeddingClient::ListenOptions& options) {
    core::ContractCallback callback(listener);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of the reports of the player needs a callback.");
    }

    core::LifetimesService& lifetimes = Player::getKernel().getLifetimes();
    const core::Lifetime owner = lifetimes.toLifetime(options.owner);
    listeners.push_back({.callback = lifetimes.releaseOnEnd(options.owner, std::move(callback)), .owner = owner});
}

std::int32_t EmbeddingService::getExitStatus() noexcept {
    return Player::getExitStatus();
}

// A listener that fails keeps no other listener from hearing the report, and no caller hears its failure, so the failure goes to the log. A report may come while another one is delivered, such as the stop of an app that a listener asks for, so the listeners that ended leave only between reports, and each report reaches the listeners that were there as it came.
void EmbeddingService::report(core::EmbeddingClient::ReportKind kind, std::string_view failure) noexcept {
    if (delivering == 0) {
        std::erase_if(listeners, [](const Listener& listener) { return listener.owner.isEnded() || !listener.callback->isPresent(); });
    }

    const core::EmbeddingClient::Report value{.kind = kind, .failure = failure};
    const HaylenCoreEmbeddingReport form = core::EmbeddingClient::Report::toC(value);
    const std::size_t count = listeners.size();
    ++delivering;
    for (std::size_t index = 0; index < count; ++index) {
        const Listener listener = listeners[index];
        if (listener.owner.isEnded() || !listener.callback->isPresent()) {
            continue;
        }

        try {
            listener.callback->invoke(form.header);
        } catch (const std::exception& error) {
            core::Log::error("A listener of the reports of the player failed: {}", core::ExceptionText::describe(error));
        }
    }

    --delivering;
}

} // namespace haylen::platform
