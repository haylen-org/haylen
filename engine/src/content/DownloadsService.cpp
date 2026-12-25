#include "content/DownloadsService.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/content/ContentManager.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::content {

void DownloadsService::start(ContentManager& content, const core::Owners& value) noexcept {
    manager = &content;
    owners = value;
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
    stated = error ? error->getFailure() : core::Failure{.code = {}};
    return {.status = core::ContractEnums::convert<DownloadsClient::Status>(manager->getStatus(), "status"), .generation = manager->getGeneration(), .receivedBytes = progress.receivedBytes, .totalBytes = progress.totalBytes, .code = stated.code, .message = stated.message};
}

bool DownloadsService::isLocal(std::string_view path) {
    return answer([this, path] { return manager->isLocal(path); });
}

bool DownloadsService::isGroupLocal(std::string_view group) {
    try {
        return manager->isGroupLocal(group);
    } catch (const std::invalid_argument& refusal) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, refusal.what());
    }
}

void DownloadsService::prefetch(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished) {
    std::vector<std::string> wanted;
    std::ranges::transform(paths, std::back_inserter(wanted), [](HaylenString path) { return std::string(core::ContractValues::fromC(path)); });
    // clang-format off
    callbacks.begin(finished, *owners, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const core::Result<void, Error>& result) { finish(pending, result); };
        answer([&] { manager->prefetch(wanted, {}, done, alive.getLifetime()); });
    });
    // clang-format on
}

void DownloadsService::check(HaylenOwner owner, HaylenCallback checked) {
    // clang-format off
    callbacks.begin(checked, *owners, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const core::Result<std::optional<ContentManager::Update>, Error>& found) {
            if (!found.isOk()) {
                const core::Failure failure = found.getFailure().getFailure();
                callbacks.answer(pending, DownloadsClient::Checked{.code = failure.code, .message = failure.message});
                return;
            }

            const ContentManager::Update update = found.getValue().value_or(ContentManager::Update{});
            callbacks.answer(pending, DownloadsClient::Checked{.available = found.getValue().has_value(), .generation = update.generation, .downloadBytes = update.downloadBytes});
        };
        answer([&] { manager->check(done, alive.getLifetime()); });
    });
    // clang-format on
}

void DownloadsService::download(HaylenOwner owner, HaylenCallback finished) {
    // clang-format off
    callbacks.begin(finished, *owners, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const core::Result<void, Error>& result) { finish(pending, result); };
        answer([&] { manager->download({}, done, alive.getLifetime()); });
    });
    // clang-format on
}

void DownloadsService::finish(HaylenHandle pending, const core::Result<void, Error>& result) {
    const core::Failure failure = result.isOk() ? core::Failure{.code = {}} : result.getFailure().getFailure();
    callbacks.answer(pending, DownloadsClient::Finished{.code = failure.code, .message = failure.message});
}

void DownloadsService::apply() {
    answer([this] { manager->apply(); });
}

void DownloadsService::cancel() noexcept {
    manager->cancel();
}

} // namespace haylen::content
