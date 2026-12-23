#include "support/ContentServer.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <format>
#include <fstream>
#include <system_error>
#include <thread>
#include <tuple>
#include <utility>

#include "support/HttpHead.hpp"

namespace haylen::test {

ContentServer::ContentServer(std::filesystem::path servedFolder) : folder(std::move(servedFolder)), server([this](LoopbackPeer& peer) { serveConnection(peer); }) {}

// An answer that stalls notices that the server stops and ends its wait.
ContentServer::~ContentServer() {
    stopping = true;
}

std::string ContentServer::getUrl() const {
    return server.getUrl("http", "/");
}

void ContentServer::touch(const std::string& path) {
    std::scoped_lock lock(mutex);
    ++versions[path];
}

void ContentServer::setStatus(const std::string& path, int status) {
    std::scoped_lock lock(mutex);
    statuses[path] = status;
}

void ContentServer::dropAfter(std::uint64_t bytes, int times) noexcept {
    dropBytes = bytes;
    drops = times;
}

std::vector<ContentServer::Exchange> ContentServer::getExchanges() const {
    std::scoped_lock lock(mutex);
    std::vector<Exchange> copies;
    for (const std::shared_ptr<Exchange>& exchange : exchanges) {
        copies.push_back(*exchange);
    }

    return copies;
}

std::uint64_t ContentServer::getSentBytes() const {
    std::scoped_lock lock(mutex);
    std::uint64_t total = 0;
    for (const std::shared_ptr<Exchange>& exchange : exchanges) {
        total += exchange->bytes;
    }

    return total;
}

void ContentServer::clearExchanges() {
    std::scoped_lock lock(mutex);
    exchanges.clear();
}

std::string ContentServer::getValidator(const std::string& path) {
    std::scoped_lock lock(mutex);
    return std::format("\"{}-{}\"", path.size(), versions[path]);
}

// Records an answer before its first byte leaves, so a client that holds a byte of it always finds it among the exchanges.
std::shared_ptr<ContentServer::Exchange> ContentServer::record(Exchange exchange) {
    std::scoped_lock lock(mutex);
    return exchanges.emplace_back(std::make_shared<Exchange>(std::move(exchange)));
}

void ContentServer::addBytes(Exchange& exchange, std::uint64_t bytes) {
    std::scoped_lock lock(mutex);
    exchange.bytes += bytes;
}

// Reads the bounds of a single range of bytes, "first-last" or "first-", and refuses anything else.
bool ContentServer::readRange(std::string_view spec, std::uint64_t& first, std::uint64_t& last) {
    const std::size_t dash = spec.find('-');
    if (dash == std::string_view::npos) {
        return false;
    }

    const std::from_chars_result start = std::from_chars(spec.data(), spec.data() + dash, first);
    if (start.ec != std::errc{} || start.ptr != spec.data() + dash) {
        return false;
    }

    if (dash + 1 == spec.size()) {
        return true;
    }

    const std::from_chars_result end = std::from_chars(spec.data() + dash + 1, spec.data() + spec.size(), last);
    return end.ec == std::errc{} && end.ptr == spec.data() + spec.size();
}

std::string_view ContentServer::getReason(int status) {
    switch (status) {
    case 200:
        return "OK";
    case 206:
        return "Partial Content";
    case 400:
        return "Bad Request";
    case 404:
        return "Not Found";
    case 416:
        return "Range Not Satisfiable";
    case 500:
        return "Internal Server Error";
    default:
        return "Status";
    }
}

// A request may carry a body, which the server reads and leaves aside, since it serves files alone.
void ContentServer::serveConnection(LoopbackPeer& peer) {
    while (const std::optional<std::string> head = peer.readUntil("\r\n\r\n")) {
        const std::string length = HttpHead::findField(*head, "Content-Length").value_or("0");
        std::size_t bodySize = 0;
        std::ignore = std::from_chars(length.data(), length.data() + length.size(), bodySize);
        if (!peer.readExactly(bodySize) || !serve(peer, *head)) {
            return;
        }
    }
}

bool ContentServer::serve(LoopbackPeer& peer, const std::string& head) {
    const int answering = ++concurrent;
    for (int most = mostConcurrent.load(); answering > most && !mostConcurrent.compare_exchange_weak(most, answering);) {}
    const bool carriesNext = respond(peer, head);
    --concurrent;
    return carriesNext;
}

bool ContentServer::respond(LoopbackPeer& peer, const std::string& head) {
    const std::string target = HttpHead::getTarget(head);
    const std::string range = HttpHead::findField(head, "Range").value_or("");
    const std::string ifRange = HttpHead::findField(head, "If-Range").value_or("");
    const std::string path = target.substr(1, target.find('?') == std::string::npos ? std::string::npos : target.find('?') - 1);
    Exchange exchange{.path = path};
    {
        std::scoped_lock lock(mutex);
        if (const auto found = statuses.find(path); found != statuses.end()) {
            exchange.status = found->second;
        }
    }
    const std::filesystem::path file = folder / path;
    if (exchange.status == 0 && !std::filesystem::is_regular_file(file)) {
        exchange.status = 404;
    }

    if (exchange.status != 0) {
        const int status = record(std::move(exchange))->status;
        return peer.write(std::format("HTTP/1.1 {} {}\r\nContent-Length: 0\r\n\r\n", status, getReason(status)));
    }

    const std::uint64_t size = std::filesystem::file_size(file);
    const std::string validator = getValidator(path);
    std::uint64_t first = 0;
    std::uint64_t last = size == 0 ? 0 : size - 1;
    bool partial = false;
    if (range.starts_with("bytes=") && !ignoresRanges && !live && (ifRange.empty() || ifRange == validator)) {
        if (!readRange(std::string_view(range).substr(6), first, last)) {
            ADD_FAILURE() << "The content server received the range \"" << range << "\", which is no single range of bytes.";
            exchange.status = 400;
            record(std::move(exchange));
            return peer.write("HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n");
        }

        if (first >= size) {
            exchange.status = 416;
            record(std::move(exchange));
            return peer.write(std::format("HTTP/1.1 416 Range Not Satisfiable\r\nContent-Range: bytes */{}\r\nContent-Length: 0\r\n\r\n", size));
        }

        last = std::min(last, size - 1);
        partial = true;
        exchange.first = first;
        exchange.last = last;
    }

    Answer answer{.status = partial ? 206 : 200};
    answer.offset = shiftsRanges && partial ? first + 1 : first;
    answer.length = size == 0 ? 0 : last - answer.offset + 1;
    answer.fields = std::format("ETag: {}{}\r\nAccept-Ranges: bytes\r\n", weak ? "W/" : "", validator);
    if (partial) {
        answer.fields += std::format("Content-Range: bytes {}-{}/{}\r\n", answer.offset, last, size);
    }

    if (live) {
        answer.fields += "Connection: close\r\n";
    }

    exchange.status = answer.status;
    const bool drop = answer.length > dropBytes.load() && drops.load() > 0 && drops.fetch_sub(1) > 0;
    if (drop) {
        answer.fields += "Connection: close\r\n";
    }

    const std::uint64_t limit = drop ? std::min(answer.length, dropBytes.load()) : answer.length;
    const bool whole = sendFile(peer, file, answer, limit, *record(std::move(exchange)));

    // A body that ends early closes its connection, so the client sees it end, as the body of a live answer ends.
    return whole && !drop && !live;
}

bool ContentServer::sendFile(LoopbackPeer& peer, const std::filesystem::path& file, const Answer& answer, std::uint64_t limit, Exchange& exchange) {
    std::ifstream stream(file, std::ios::binary);
    stream.seekg(static_cast<std::streamoff>(answer.offset));
    if (!stream) {
        ADD_FAILURE() << "The content server could not read \"" << file.string() << "\".";
        std::ignore = peer.write("HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\n\r\n");
        return false;
    }

    const std::string length = live ? std::string() : std::format("Content-Length: {}\r\n", answer.length);
    if (!peer.write(std::format("HTTP/1.1 {} {}\r\n{}{}\r\n", answer.status, getReason(answer.status), answer.fields, length))) {
        return false;
    }

    for (int waited = 0; stalls && waited < kStallMilliseconds && !stopping; waited += 10) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(delay.load()));

    std::string buffer(kBodyChunk, '\0');
    std::uint64_t sent = 0;
    while (sent < limit) {
        const auto count = static_cast<std::streamsize>(std::min<std::uint64_t>(buffer.size(), limit - sent));
        if (!stream.read(buffer.data(), count)) {
            ADD_FAILURE() << "The content server could not read \"" << file.string() << "\" to its end.";
            return false;
        }

        addBytes(exchange, static_cast<std::uint64_t>(count));
        if (!peer.write(buffer.substr(0, static_cast<std::size_t>(count)))) {
            return false;
        }

        sent += static_cast<std::uint64_t>(count);
    }

    return sent == answer.length;
}

} // namespace haylen::test
