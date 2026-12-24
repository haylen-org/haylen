#include "content/ContractTransport.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::content {

ContractTransport::~ContractTransport() {
    for (const std::shared_ptr<Download>& download : downloads) {
        release(*download);
    }
}

std::shared_ptr<Transport::Transfer> ContractTransport::fetch(Request request, Callbacks callbacks, core::Lifetime owner) {
    auto download = std::make_shared<Download>(Download{.url = request.url, .callbacks = std::move(callbacks), .owner = std::move(owner), .deadline = std::chrono::steady_clock::now() + request.timeout.value_or(getTimeout(request.size.value_or(request.maximumSize))), .transfer = {}, .failure = {}, .completed = false, .ending = {}});
    downloads.push_back(download);
    std::function<void(const TransportClient::Event&)> listener = [this, download](const TransportClient::Event& event) { report(download, event); };
    try {
        download->transfer = client.fetch(ask(request), core::ContractCallback::make(std::move(listener)));
    } catch (const core::ContractError& refusal) {
        Error failure(Error::Code::NetworkFailed, "The transport of the content refused the download of \"" + download->url + "\": " + refusal.what());
        jobs.postToFrame([this, download, failure = std::move(failure)] { complete(download, failure); }, lifetime.getLifetime());
    }

    download->ending = download->owner.onEnd([this, download] { abandon(download); });

    return std::make_shared<ContractTransfer>(download);
}

void ContractTransport::ContractTransfer::cancel() {
    if (download->transfer.isPresent() && !download->completed) {
        download->transfer.cancel();
    }
}

bool ContractTransport::ContractTransfer::isActive() const {
    return download->transfer.isPresent() && !download->completed && download->transfer.isActive();
}

TransportClient::Request ContractTransport::ask(const Request& request) {
    // A server may answer a range with the whole file, so the provider gets the time that the whole file takes, and `update` ends a range that takes longer than its own bytes.
    const std::chrono::milliseconds timeout = request.timeout.value_or(getTimeout(request.fileSize.value_or(request.size.value_or(request.maximumSize))));
    return {
        .url = request.url,
        .offset = request.offset,
        .size = request.size.value_or(0),
        .maximumSize = request.maximumSize,
        .fileSize = request.fileSize.value_or(0),
        .held = request.held,
        .validator = request.validator,
        .timeoutMilliseconds = static_cast<std::uint64_t>(timeout.count()),
    };
}

void ContractTransport::update() {
    const auto now = std::chrono::steady_clock::now();
    const std::vector<std::shared_ptr<Download>> running = downloads;
    for (const std::shared_ptr<Download>& download : running) {
        if (!download->completed && !download->failure && !download->whole && now > download->deadline && download->transfer.isPresent()) {
            download->failure = Error(Error::Code::NetworkTimeout, "The download of \"" + download->url + "\" took too long.");
            download->transfer.cancel();
        }
    }
}

// Nothing reaches a caller whose owner ended or after the download completed, and the bytes of a download that failed on the side of the caller stop there.
void ContractTransport::report(const std::shared_ptr<Download>& download, const TransportClient::Event& event) {
    if (download->owner.isEnded() || download->completed) {
        return;
    }

    switch (event.kind) {
    case TransportClient::EventKind::Started:
        download->whole = event.whole;
        download->callbacks.onStart({.resumed = event.resumed, .whole = event.whole, .validator = std::string(event.validator), .fileSize = event.fileSize == 0 ? std::nullopt : std::optional(event.fileSize)});
        return;
    case TransportClient::EventKind::Received:
        receive(*download, event);
        return;
    case TransportClient::EventKind::Completed:
        complete(download, std::exchange(download->failure, std::nullopt));
        return;
    case TransportClient::EventKind::Failed:
        complete(download, download->failure ? std::exchange(download->failure, std::nullopt) : std::optional(describe(event)));
        return;
    }
}

// A caller that cannot take the bytes, such as a store without room, cancels the download and keeps its own reason, which the download completes with.
void ContractTransport::receive(Download& download, const TransportClient::Event& event) {
    if (download.failure) {
        return;
    }

    const std::span<const std::byte> data = event.data;
    try {
        download.callbacks.onBytes(std::span(reinterpret_cast<const std::uint8_t*>(data.data()), data.size()));
    } catch (const Error& failure) {
        download.failure = failure;
    } catch (const std::exception& failure) {
        download.failure = Error(Error::Code::NetworkFailed, "The download of \"" + download.url + "\" stopped: " + core::ExceptionText::describe(failure));
    }

    if (download.failure && download.transfer.isPresent()) {
        download.transfer.cancel();
    }
}

void ContractTransport::complete(const std::shared_ptr<Download>& download, std::optional<Error> failure) {
    if (download->completed) {
        return;
    }

    download->completed = true;
    releaseLater(download);
    const std::function<void(core::Result<void, Error>)> onComplete = std::move(download->callbacks.onComplete);
    download->callbacks = {};
    onComplete(failure ? core::Result<void, Error>(std::move(*failure)) : core::Result<void, Error>());
}

void ContractTransport::abandon(const std::shared_ptr<Download>& download) {
    if (download->completed) {
        return;
    }

    download->completed = true;
    if (download->transfer.isPresent()) {
        download->transfer.cancel();
    }

    releaseLater(download);
}

void ContractTransport::releaseLater(const std::shared_ptr<Download>& download) {
    // clang-format off
    jobs.postToFrame([this, download] {
        release(*download);
        std::erase(downloads, download);
    }, lifetime.getLifetime());
    // clang-format on
}

// The callbacks of a caller may hold the transfer that holds the download, so they leave here, once none of them runs any more, or a download that never completed would keep itself and what they hold.
void ContractTransport::release(Download& download) noexcept {
    download.ending.disconnect();
    download.callbacks = {};
    if (const TransferClient transfer = std::exchange(download.transfer, {}); transfer.isPresent()) {
        transfer.release();
    }
}

Error ContractTransport::describe(const TransportClient::Event& event) {
    const std::string message(event.message);
    switch (event.reason) {
    case TransportClient::FailureReason::Offline:
        return {Error::Code::NetworkOffline, message};
    case TransportClient::FailureReason::Timeout:
        return {Error::Code::NetworkTimeout, message};
    case TransportClient::FailureReason::Cancelled:
        return {Error::Code::NetworkCancelled, message};
    case TransportClient::FailureReason::Tls:
        return {Error::Code::TlsFailed, message};
    case TransportClient::FailureReason::RangeUnsupported:
        return {Error::Code::RangeUnsupported, message};
    case TransportClient::FailureReason::Status:
        return {Error::Code::UnexpectedHttpStatus, message, {.httpStatus = event.status}};
    case TransportClient::FailureReason::Interrupted:
        return {Error::Code::UpdateInterrupted, message};
    case TransportClient::FailureReason::Network:
        break;
    }

    return {Error::Code::NetworkFailed, message};
}

} // namespace haylen::content
