#include "content/DownloadsService.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <vector>

#include "core/ContractEnums.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

void DownloadsService::start(ContentManager& content, const core::LifetimesService& owners) noexcept {
    manager = &content;
    lifetimes = &owners;
}

void DownloadsService::stop() {
    alive.end();
    callbacks.clear();
}

template <typename Call> decltype(auto) DownloadsService::answer(const Call& call) {
    try {
        return call();
    } catch (const std::invalid_argument& refusal) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, refusal.what());
    } catch (const std::logic_error& refusal) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, refusal.what());
    }
}

DownloadsClient::State DownloadsService::getState() {
    const std::optional<Error>& error = manager->getError();
    const ContentManager::Progress& progress = manager->getProgress();
    message = error ? error->what() : "";
    return {.status = core::ContractEnums::convert<DownloadsClient::Status>(manager->getStatus(), "status"), .generation = manager->getGeneration(), .receivedBytes = progress.receivedBytes, .totalBytes = progress.totalBytes, .message = message};
}

bool DownloadsService::isLocal(std::string_view path) {
    return answer([this, path] { return manager->isLocal(path); });
}

void DownloadsService::prefetch(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished) {
    std::vector<std::string> wanted;
    std::ranges::transform(paths, std::back_inserter(wanted), [](HaylenString path) { return std::string(core::ContractValues::fromC(path)); });
    // clang-format off
    callbacks.begin(finished, *lifetimes, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const std::optional<Error>& error) { callbacks.answer(pending, DownloadsClient::Finished{.message = error ? error->what() : ""}); };
        answer([&] { manager->prefetch(wanted, {}, done, alive.getLifetime()); });
    });
    // clang-format on
}

void DownloadsService::check(HaylenOwner owner, HaylenCallback checked) {
    // clang-format off
    callbacks.begin(checked, *lifetimes, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const std::optional<ContentManager::Update>& found, const std::optional<Error>& error) {
            const ContentManager::Update update = found.value_or(ContentManager::Update{});
            callbacks.answer(pending, DownloadsClient::Checked{.available = found.has_value(), .generation = update.generation, .downloadBytes = update.downloadBytes, .message = error ? error->what() : ""});
        };
        answer([&] { manager->check(done, alive.getLifetime()); });
    });
    // clang-format on
}

void DownloadsService::download(HaylenOwner owner, HaylenCallback finished) {
    // clang-format off
    callbacks.begin(finished, *lifetimes, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const std::optional<Error>& error) { callbacks.answer(pending, DownloadsClient::Finished{.message = error ? error->what() : ""}); };
        answer([&] { manager->download({}, done, alive.getLifetime()); });
    });
    // clang-format on
}

void DownloadsService::apply() {
    answer([this] { manager->apply(); });
}

void DownloadsService::cancel() noexcept {
    manager->cancel();
}

} // namespace haylen::content
