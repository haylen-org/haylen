#include "content/ContractPackSource.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "core/ContractAnswer.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::content {

ContractPackSource::~ContractPackSource() {
    client.release();
}

void ContractPackSource::acquire(const std::string& pack, std::function<void(const Progress&)> progress, Delivery done) {
    // clang-format off
    const auto hearProgress = [progress = std::move(progress)](const PackSourceClient::Event& event) {
        if (event.kind != PackSourceClient::EventKind::Progress) {
            return false;
        }

        progress({.receivedBytes = event.receivedBytes, .totalBytes = event.totalBytes});
        return true;
    };
    core::ContractAnswer<PackSourceClient::Event>::ask(jobs, {.name = "The source"}, owner, [pack, done = std::move(done)](const core::Result<const PackSourceClient::Event*>& answer) {
        const PackSourceClient::Event* const event = answer.isOk() ? answer.getValue() : nullptr;
        if (event == nullptr || event->kind == PackSourceClient::EventKind::Failed) {
            const core::Failure failure = event != nullptr ? core::ContractFailure::read(event->code, std::string(event->message)) : answer.getFailure();
            done(Error(Error::Code::StoreAssetUnavailable, "The source of packs failed to deliver the pack \"" + pack + "\". " + failure.message, {.sourceCode = failure.code}));
            return;
        }

        const bool delivered = event->kind == PackSourceClient::EventKind::Delivered;
        done(delivered ? std::optional(std::filesystem::path(event->folder)) : std::nullopt);
    }, [this, &pack](HaylenCallback events) { client.acquire(pack, events); }, hearProgress);
    // clang-format on
}

} // namespace haylen::content
