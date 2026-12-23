#include "haylen/net/WebTransportStream.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/net/Failure.hpp"
#include "haylen/net/WebTransport.hpp"

namespace haylen::net {

WebTransportStream::WebTransportStream(std::weak_ptr<WebTransport> owner, std::int64_t value, bool twoWay, bool remote) noexcept : transport(std::move(owner)), id(value), bidirectional(twoWay), readable(twoWay || remote), writable(twoWay || !remote), writing(writable ? Writing::Open : Writing::ReadOnly) {}

void WebTransportStream::write(std::span<const std::byte> data) {
    const std::shared_ptr<WebTransport> open = findOpenTransport();
    if (!open) {
        throw Failure::makeError(Failure::Code::NotOpen, "The WebTransport session of the stream is not open.");
    }

    switch (writing) {
    case Writing::Open:
        open->connection.write(id, data);
        return;
    case Writing::ReadOnly:
        throw std::logic_error("The server alone writes on this WebTransport stream. Open a stream of this side to send bytes.");
    case Writing::Finished:
        throw Failure::makeError(Failure::Code::NotOpen, "This WebTransport stream was finished, so nothing more is written on it.");
    case Writing::Reset:
        throw Failure::makeError(Failure::Code::NotOpen, "This WebTransport stream was reset, so nothing more is written on it.");
    case Writing::Stopped:
        return;
    }
}

void WebTransportStream::finish() {
    const std::shared_ptr<WebTransport> open = findOpenTransport();
    if (!open || writing != Writing::Open) {
        return;
    }

    open->connection.finishStream(id);
    endWriting(Writing::Finished);
    open->removeEnded(*this);
}

void WebTransportStream::reset(std::uint32_t code) {
    const std::shared_ptr<WebTransport> open = findOpenTransport();
    if (!open || (!readable && !writable)) {
        return;
    }

    open->connection.resetStream(id, code);
    readable = false;
    endWriting(Writing::Reset);
    open->removeEnded(*this);
}

std::shared_ptr<WebTransport> WebTransportStream::findOpenTransport() const {
    std::shared_ptr<WebTransport> held = transport.lock();
    return held && held->getState() == WebTransport::State::Open ? held : nullptr;
}

void WebTransportStream::endWriting(Writing reason) noexcept {
    if (std::exchange(writable, false)) {
        writing = reason;
    }
}

void WebTransportStream::end() noexcept {
    readable = false;
    writable = false;
    received.clear();
    finished.clear();
    aborted.clear();
    stopped.clear();
}

} // namespace haylen::net
