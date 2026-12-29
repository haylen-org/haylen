#include "haylen/net/WebTransport.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <functional>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::net {

std::shared_ptr<WebTransport> WebTransport::connect(platform::WebTransportsClient service, std::string address, Options settings) {
    checkAddress(address, settings.serverCertificateHashes);
    std::ranges::for_each(settings.headers, &WebTransport::checkHeader);
    checkKeepAlive(settings.keepAlive);
    if (!service.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(platform::WebTransportsClient::kAbsent));
    }

    std::shared_ptr<WebTransport> transport(new WebTransport(std::move(address)));
    transport->open(service, settings);
    return transport;
}

void WebTransport::checkAddress(std::string_view address, std::span<const std::string> serverCertificateHashes) {
    if (!address.starts_with("https://")) {
        throw std::invalid_argument(std::format("The WebTransport address \"{}\" must start with \"https://\".", address));
    }

    if (std::ranges::any_of(address, [](unsigned char character) { return character <= ' ' || character == 0x7F; })) {
        throw std::invalid_argument("The WebTransport address holds a space, a line break or another control character. Write it percent-encoded, such as \"%20\" for a space.");
    }

    for (const std::string& hash : serverCertificateHashes) {
        const bool hexadecimal = std::ranges::all_of(hash, [](char value) { return std::isxdigit(static_cast<unsigned char>(value)) != 0; });
        if (hash.size() != 64 || !hexadecimal) {
            throw std::invalid_argument(std::format("The certificate hash \"{}\" of a WebTransport session is not the 64 hexadecimal digits of a SHA-256 hash.", hash));
        }
    }
}

void WebTransport::checkKeepAlive(float seconds) {
    if (!(seconds >= 0.0F && seconds < kIdleTimeout)) {
        throw std::invalid_argument(std::format("The \"keepAlive\" of WebTransport is a time in seconds below {}, after which a silent connection ends, or 0 for none.", static_cast<int>(kIdleTimeout)));
    }
}

// A name is a token of HTTP, HTTP/3 carries none of the headers that manage a connection of HTTP/1, and a line break in a value would end it.
void WebTransport::checkHeader(const Header& header) {
    static constexpr std::string_view marks = "!#$%&'*+-.^_`|~";
    const bool token = !header.name.empty() && std::ranges::all_of(header.name, [](char value) { return std::isalnum(static_cast<unsigned char>(value)) != 0 || marks.find(value) != std::string_view::npos; });
    if (!token) {
        throw std::invalid_argument(std::format("The name \"{}\" of a WebTransport header holds characters that no header takes. Use letters, digits and dashes.", header.name));
    }

    static constexpr std::array<std::string_view, 7> refused{"connection", "host", "keep-alive", "proxy-connection", "te", "transfer-encoding", "upgrade"};
    std::string lowercase = header.name;
    std::ranges::transform(lowercase, lowercase.begin(), [](char value) { return static_cast<char>(std::tolower(static_cast<unsigned char>(value))); });
    if (std::ranges::find(refused, lowercase) != refused.end()) {
        throw std::invalid_argument(std::format("HTTP/3 carries no header \"{}\", which belongs to the connection. Remove it from the headers of the WebTransport session.", header.name));
    }

    if (header.value.find_first_of(std::string_view("\r\n\0", 3)) != std::string::npos) {
        throw std::invalid_argument(std::format("The value of the WebTransport header \"{}\" holds a line break or a zero byte.", header.name));
    }
}

WebTransport::WebTransport(std::string address) noexcept : url(std::move(address)) {}

WebTransport::~WebTransport() {
    release();
}

void WebTransport::open(const platform::WebTransportsClient& service, const Options& settings) {
    std::vector<std::string> names;
    names.reserve(settings.headers.size());
    std::vector<HaylenPlatformWebTransportsHeader> headers;
    headers.reserve(settings.headers.size());
    for (const Header& header : settings.headers) {
        std::string& name = names.emplace_back(header.name);
        std::ranges::transform(name, name.begin(), [](char value) { return static_cast<char>(std::tolower(static_cast<unsigned char>(value))); });
        headers.push_back(platform::WebTransportsClient::Header::toC({.name = name, .value = header.value}));
    }

    std::vector<HaylenString> hashes;
    hashes.reserve(settings.serverCertificateHashes.size());
    for (const std::string& hash : settings.serverCertificateHashes) {
        hashes.push_back(core::ContractValues::toC(hash));
    }

    std::function<void(const platform::WebTransportsClient::Event&)> report = [this](const platform::WebTransportsClient::Event& event) { hear(event); };
    connection = service.open({.url = url, .headers = headers, .serverCertificateHashes = hashes, .keepAlive = settings.keepAlive}, core::ContractCallback::make(std::move(report)));
    connected = true;
}

void WebTransport::checkOpen() const {
    if (state != State::Open) {
        throw Failure::makeError(Failure::Code::NotOpen, std::format("The WebTransport session with \"{}\" is not open.", url));
    }
}

std::shared_ptr<WebTransportStream> WebTransport::openStream(const StreamOptions& options) {
    checkOpen();
    const std::int64_t id = connection.openStream({.bidirectional = options.bidirectional});
    auto stream = std::make_shared<WebTransportStream>(weak_from_this(), id, options.bidirectional, false);
    streams.insert_or_assign(id, stream);
    return stream;
}

void WebTransport::sendDatagram(std::span<const std::byte> data) {
    checkOpen();
    if (data.size() > maxDatagramSize) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A datagram of {} bytes is larger than the {} bytes that one datagram of this WebTransport session carries. Send it on a stream.", data.size(), maxDatagramSize));
    }

    connection.sendDatagram(data);
}

void WebTransport::close(std::uint32_t code, std::string_view reason) {
    if (reason.size() > kMaxReasonSize) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("The reason of a WebTransport session that closes holds at most {} bytes, and this one holds {}.", kMaxReasonSize, reason.size()));
    }

    if (state == State::Closing || state == State::Closed) {
        return;
    }

    connection.close(code, reason);
    state = State::Closing;
    waiting.clear();
    waiting.add({.kind = platform::WebTransportsClient::EventKind::Closed, .closeCode = code}, std::as_bytes(std::span(reason.data(), reason.size())));
}

// The connection reports from inside its own calls, so everything it reports waits for the pump, where the listeners may let the session go.
void WebTransport::hear(const platform::WebTransportsClient::Event& event) {
    const bool textual = event.kind == platform::WebTransportsClient::EventKind::Failed || event.kind == platform::WebTransportsClient::EventKind::Closed;
    const std::span<const std::byte> data = textual ? std::as_bytes(std::span(event.message)) : event.data;
    waiting.add({.kind = event.kind, .stream = event.stream, .bidirectional = event.bidirectional, .failure = Failure::readCode(event.code), .closeCode = event.closeCode, .maxDatagramSize = event.maxDatagramSize, .roundTrip = event.roundTrip}, data);
}

// What the listeners add while they run waits for the next pump. A session that the app closed reports only its end.
bool WebTransport::pump() {
    if (state == State::Closed) {
        return false;
    }

    const std::shared_ptr<WebTransport> held = shared_from_this();
    std::swap(waiting, reading);
    const bool delivered = !reading.events.empty();
    core::FailureList failures;
    for (std::size_t index = 0; index < reading.events.size() && state != State::Closed; ++index) {
        const Entry& event = reading.events[index];
        if (state != State::Closing || event.kind == platform::WebTransportsClient::EventKind::Closed) {
            deliver(event, std::span(reading.bytes).subspan(event.offset, event.size), failures);
        }
    }

    reading.clear();
    bufferedAmount = connected ? connection.getBufferedAmount() : 0;
    failures.raise();
    return delivered;
}

void WebTransport::deliver(const Entry& event, std::span<const std::byte> data, core::FailureList& failures) {
    const std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
    switch (event.kind) {
    case platform::WebTransportsClient::EventKind::Opened:
        state = State::Open;
        maxDatagramSize = event.maxDatagramSize;
        failures.add(opened.emitCollecting());
        return;
    case platform::WebTransportsClient::EventKind::StreamOpened: {
        const auto stream = std::make_shared<WebTransportStream>(weak_from_this(), event.stream, event.bidirectional, true);
        streams.insert_or_assign(event.stream, stream);
        failures.add(streamOpened.emitCollecting(stream));
        return;
    }
    case platform::WebTransportsClient::EventKind::Received:
    case platform::WebTransportsClient::EventKind::Finished:
    case platform::WebTransportsClient::EventKind::Reset:
    case platform::WebTransportsClient::EventKind::Stopped:
        deliverStream(event, data, failures);
        return;
    case platform::WebTransportsClient::EventKind::Datagram:
        failures.add(datagramReceived.emitCollecting(data));
        return;
    case platform::WebTransportsClient::EventKind::Measured:
        roundTrip = event.roundTrip;
        return;
    case platform::WebTransportsClient::EventKind::Failed:
        failures.add(failed.emitCollecting(Failure{.code = event.failure, .message = text}));
        return;
    case platform::WebTransportsClient::EventKind::Closed:
        end(event.closeCode, text, failures);
        return;
    }
}

// Events of a stream that this side gave up find no stream, so nothing of it reaches the app.
void WebTransport::deliverStream(const Entry& event, std::span<const std::byte> data, core::FailureList& failures) {
    const auto found = streams.find(event.stream);
    if (found == streams.end()) {
        return;
    }

    const std::shared_ptr<WebTransportStream> stream = found->second;
    switch (event.kind) {
    case platform::WebTransportsClient::EventKind::Received:
        failures.add(stream->received.emitCollecting(data));
        return;
    case platform::WebTransportsClient::EventKind::Finished:
        stream->readable = false;
        failures.add(stream->finished.emitCollecting());
        break;
    case platform::WebTransportsClient::EventKind::Reset:
        stream->readable = false;
        failures.add(stream->aborted.emitCollecting(event.closeCode));
        break;
    default:
        stream->endWriting(WebTransportStream::Writing::Stopped);
        failures.add(stream->stopped.emitCollecting(event.closeCode));
        break;
    }

    removeEnded(*stream);
}

void WebTransport::end(std::uint32_t code, std::string_view reason, core::FailureList& failures) {
    state = State::Closed;
    release();
    failures.add(closed.emitCollecting(code, reason));
    dropListeners();
}

void WebTransport::release() noexcept {
    if (std::exchange(connected, false)) {
        connection.release();
    }
}

void WebTransport::removeEnded(WebTransportStream& stream) {
    if (stream.readable || stream.writable) {
        return;
    }

    stream.end();
    streams.erase(stream.id);
}

void WebTransport::detach() noexcept {
    release();
    state = State::Closed;
    waiting.clear();
    dropListeners();
}

void WebTransport::dropListeners() noexcept {
    for (const auto& [id, stream] : streams) {
        stream->end();
    }

    streams.clear();
    opened.clear();
    streamOpened.clear();
    datagramReceived.clear();
    failed.clear();
    closed.clear();
}

void WebTransport::Entries::add(Entry entry, std::span<const std::byte> data) {
    entry.offset = bytes.size();
    entry.size = data.size();
    bytes.insert(bytes.end(), data.begin(), data.end());
    events.push_back(entry);
}

void WebTransport::Entries::clear() noexcept {
    events.clear();
    bytes.clear();
}

} // namespace haylen::net
