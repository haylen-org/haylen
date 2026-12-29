#include "support/LoopbackWebSocket.hpp"

#include <cstddef>

#include "support/HttpHead.hpp"
#include "varn/crypto/CryptoPrimitives.h"

namespace haylen::test {

LoopbackWebSocket::LoopbackWebSocket(LoopbackPeer& connection) : peer(connection) {}

std::optional<LoopbackWebSocket::Request> LoopbackWebSocket::readRequest() {
    std::optional<std::string> head = peer.readUntil("\r\n\r\n");
    if (!head) {
        return std::nullopt;
    }

    std::string target = HttpHead::getTarget(*head);
    return Request{.target = std::move(target), .head = std::move(*head)};
}

bool LoopbackWebSocket::accept(const Request& request, std::string_view protocol) {
    std::string answer = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ";
    answer += getAccept(HttpHead::findField(request.head, "Sec-WebSocket-Key").value_or(""));
    answer += "\r\n";
    if (!protocol.empty()) {
        answer += "Sec-WebSocket-Protocol: ";
        answer += protocol;
        answer += "\r\n";
    }

    answer += "\r\n";
    return peer.write(std::move(answer));
}

bool LoopbackWebSocket::refuse(std::string_view status) {
    return peer.write("HTTP/1.1 " + std::string(status) + "\r\nContent-Length: 0\r\n\r\n");
}

// A frame of a client carries a mask of 4 bytes after its length, which the payload is masked with byte by byte.
std::optional<LoopbackWebSocket::Frame> LoopbackWebSocket::receive() {
    const std::optional<std::string> header = peer.readExactly(2);
    if (!header) {
        return std::nullopt;
    }

    const auto first = static_cast<std::uint8_t>((*header)[0]);
    const auto second = static_cast<std::uint8_t>((*header)[1]);
    if ((second & 0x80U) == 0) {
        return std::nullopt;
    }

    std::uint64_t size = second & 0x7FU;
    if (size >= 126) {
        const std::optional<std::string> length = peer.readExactly(size == 126 ? 2 : 8);
        if (!length) {
            return std::nullopt;
        }

        size = 0;
        for (const char byte : *length) {
            size = (size << 8U) | static_cast<std::uint8_t>(byte);
        }
    }

    const std::optional<std::string> mask = peer.readExactly(4);
    std::optional<std::string> payload = peer.readExactly(static_cast<std::size_t>(size));
    if (!mask || !payload) {
        return std::nullopt;
    }

    const char* key = mask->data();
    char* bytes = payload->data();
    const std::size_t count = payload->size();
    for (std::size_t index = 0; index < count; ++index) {
        bytes[index] = static_cast<char>(bytes[index] ^ key[index % 4]);
    }

    return Frame{.opcode = static_cast<Opcode>(first & 0x0FU), .final = (first & 0x80U) != 0, .payload = std::move(*payload)};
}

bool LoopbackWebSocket::send(Opcode opcode, std::string_view payload, bool final) {
    return peer.write(makeFrame(opcode, payload, final));
}

bool LoopbackWebSocket::close(int code, std::string_view reason) {
    std::string payload{static_cast<char>((code >> 8) & 0xFF), static_cast<char>(code & 0xFF)};
    payload += reason;
    return send(Opcode::Close, payload);
}

std::string LoopbackWebSocket::getAccept(std::string_view key) {
    std::string keyed(key);
    keyed += kAcceptGuid;
    return varn::crypto::CryptoPrimitives::base64Encode(varn::crypto::CryptoPrimitives::digest("SHA1", keyed, false), false, true);
}

// A frame of a server has no mask, and its length takes 1, 3 or 9 bytes.
std::string LoopbackWebSocket::makeFrame(Opcode opcode, std::string_view payload, bool final) {
    std::string frame{static_cast<char>((final ? 0x80U : 0x00U) | static_cast<unsigned>(opcode))};
    const std::size_t size = payload.size();
    if (size < 126) {
        frame.push_back(static_cast<char>(size));
    } else if (size <= 0xFFFF) {
        frame.push_back(static_cast<char>(126));
        frame.push_back(static_cast<char>((size >> 8U) & 0xFFU));
        frame.push_back(static_cast<char>(size & 0xFFU));
    } else {
        frame.push_back(static_cast<char>(127));
        for (int shift = 56; shift >= 0; shift -= 8) {
            frame.push_back(static_cast<char>((static_cast<std::uint64_t>(size) >> static_cast<unsigned>(shift)) & 0xFFU));
        }
    }

    frame += payload;
    return frame;
}

} // namespace haylen::test
