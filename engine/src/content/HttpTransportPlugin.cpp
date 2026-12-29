#include "content/HttpTransportPlugin.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/net/HttpInterceptorChain.hpp"

namespace haylen::content {

void HttpTransportPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.content.http");
    definition.setName("HTTP transport");
    definition.provide(TransportClient::kName, getObject());
    definition.require(net::HttpInterceptorChain::kService, chainObject);
}

void HttpTransportPlugin::start(core::Engine& engine) {
    http.emplace(engine.getJobs().getScheduler(), engine.getService<net::HttpInterceptorChain>().getHook(net::HttpInterceptorChain::Origin::Content));
}

void HttpTransportPlugin::stop(core::Engine&) {
    http.reset();
}

TransferClient HttpTransportPlugin::fetch(const TransportClient::Request& request, HaylenCallback events) {
    return std::make_unique<HttpTransfer>(*http, request, events).release()->getClient();
}

// The events of the download reach the callback while the transfer lives, since its release ends the lifetime that the download runs under.
HttpTransportPlugin::HttpTransfer::HttpTransfer(HttpTransport& transport, const TransportClient::Request& request, HaylenCallback events) : listener(events) {
    // clang-format off
    transfer = transport.fetch(toRequest(request), {
        .onStart = [this](const Transport::Start& start) {
            report({.kind = TransportClient::EventKind::Started, .resumed = start.resumed, .whole = start.whole, .validator = start.validator, .fileSize = start.fileSize.value_or(0)});
        },
        .onBytes = [this](std::span<const std::uint8_t> bytes) {
            report({.kind = TransportClient::EventKind::Received, .data = std::as_bytes(bytes)});
        },
        .onComplete = [this](const core::Result<void, Error>& result) {
            if (result.isOk()) {
                report({.kind = TransportClient::EventKind::Completed});
                return;
            }

            const Error& failure = result.getFailure();
            const std::string message = failure.what();
            const std::int32_t status = failure.getDetails().httpStatus.value_or(0);
            report({.kind = TransportClient::EventKind::Failed, .reason = toReason(failure.getCode()), .status = status, .message = message});
        },
    }, lifetime.getLifetime());
    // clang-format on
}

void HttpTransportPlugin::HttpTransfer::cancel() noexcept {
    transfer->cancel();
}

bool HttpTransportPlugin::HttpTransfer::isActive() noexcept {
    return transfer->isActive();
}

void HttpTransportPlugin::HttpTransfer::release() noexcept {
    lifetime.end();
    transfer->cancel();
    delete this;
}

Transport::Request HttpTransportPlugin::HttpTransfer::toRequest(const TransportClient::Request& request) {
    if (!(request.timeout > 0.0) || !std::isfinite(request.timeout)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The timeout of the download of \"{}\" needs to be a number of seconds above 0.", request.url));
    }

    return {
        .url = std::string(request.url),
        .offset = request.offset,
        .size = request.size == 0 ? std::nullopt : std::optional(request.size),
        .maximumSize = request.maximumSize,
        .fileSize = request.fileSize == 0 ? std::nullopt : std::optional(request.fileSize),
        .held = request.held,
        .validator = std::string(request.validator),
        .timeout = std::chrono::ceil<std::chrono::milliseconds>(std::chrono::duration<double>(request.timeout)),
    };
}

TransportClient::FailureReason HttpTransportPlugin::HttpTransfer::toReason(Error::Code code) noexcept {
    switch (code) {
    case Error::Code::Offline:
        return TransportClient::FailureReason::Offline;
    case Error::Code::Timeout:
        return TransportClient::FailureReason::Timeout;
    case Error::Code::Cancelled:
        return TransportClient::FailureReason::Cancelled;
    case Error::Code::TlsFailed:
        return TransportClient::FailureReason::Tls;
    case Error::Code::RangeUnsupported:
        return TransportClient::FailureReason::RangeUnsupported;
    case Error::Code::UnexpectedHttpStatus:
        return TransportClient::FailureReason::Status;
    case Error::Code::UpdateInterrupted:
        return TransportClient::FailureReason::Interrupted;
    default:
        return TransportClient::FailureReason::Network;
    }
}

void HttpTransportPlugin::HttpTransfer::report(const TransportClient::Event& event) const {
    const HaylenContentTransportEvent arguments = TransportClient::Event::toC(event);
    listener.invoke(arguments.header);
}

} // namespace haylen::content
