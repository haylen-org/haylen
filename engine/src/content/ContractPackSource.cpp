#include "content/ContractPackSource.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

#include "haylen/content/Error.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::content {

ContractPackSource::~ContractPackSource() {
    client.release();
}

// The callback answers the delivery once, so a source that reports after its last event reaches no one.
void ContractPackSource::acquire(const std::string& pack, std::function<void(const Progress&)> progress, Delivery done) {
    auto answer = std::make_shared<Delivery>(std::move(done));
    // clang-format off
    std::function<void(const PackSourceClient::Event&)> listener = [pack, progress = std::move(progress), answer](const PackSourceClient::Event& event) {
        if (!*answer) {
            return;
        }

        switch (event.kind) {
        case PackSourceClient::EventKind::Progress:
            progress({.receivedBytes = event.receivedBytes, .totalBytes = event.totalBytes});
            return;
        case PackSourceClient::EventKind::Delivered:
            std::exchange(*answer, nullptr)(std::filesystem::path(event.folder), std::nullopt);
            return;
        case PackSourceClient::EventKind::Absent:
            std::exchange(*answer, nullptr)(std::nullopt, std::nullopt);
            return;
        case PackSourceClient::EventKind::Failed:
            std::exchange(*answer, nullptr)(std::nullopt, Error(Error::Code::StoreAssetUnavailable, "The source of packs failed to deliver the pack \"" + pack + "\". " + std::string(event.message)));
            return;
        }
    };
    // clang-format on

    try {
        client.acquire(pack, core::ContractCallback::make(std::move(listener)));
    } catch (const core::ContractError& refusal) {
        if (*answer) {
            std::exchange(*answer, nullptr)(std::nullopt, Error(Error::Code::StoreAssetUnavailable, "The source of packs refused to deliver the pack \"" + pack + "\": " + refusal.what()));
        }
    }
}

} // namespace haylen::content
