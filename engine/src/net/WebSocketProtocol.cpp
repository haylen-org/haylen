#include "net/WebSocketProtocol.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cstring>
#include <stdexcept>
#include <utility>

#include "varn/crypto/CryptoPrimitives.h"

namespace haylen::net {

// A fragment never reaches the server and a user has no place in a WebSocket, so both make the address invalid, as they do in browsers.
WebSocketProtocol::Address WebSocketProtocol::parseAddress(std::string_view url) {
    Address address;
    std::string_view rest;
    if (url.starts_with("ws://")) {
        rest = url.substr(5);
    } else if (url.starts_with("wss://")) {
        rest = url.substr(6);
        address.secure = true;
    } else {
        throw std::invalid_argument("The WebSocket address \"" + std::string(url) + "\" must start with \"ws://\" or \"wss://\".");
    }

    if (std::ranges::any_of(rest, [](unsigned char character) { return character <= ' ' || character == 0x7F; })) {
        throw std::invalid_argument("The WebSocket address holds a space, a line break or another control character. Write it percent-encoded, such as \"%20\" for a space.");
    }

    if (rest.find('#') != std::string_view::npos) {
        throw std::invalid_argument("The WebSocket address \"" + std::string(url) + "\" has a fragment, which a WebSocket cannot carry.");
    }

    const std::size_t authorityEnd = std::min(rest.find('/'), rest.find('?'));
    const std::string_view authority = rest.substr(0, authorityEnd);
    const std::string_view target = authorityEnd == std::string_view::npos ? std::string_view{} : rest.substr(authorityEnd);
    if (authority.find('@') != std::string_view::npos) {
        throw std::invalid_argument("The WebSocket address \"" + std::string(url) + "\" names a user, which a WebSocket cannot carry.");
    }

    std::string_view host = authority;
    std::string_view port;
    if (authority.starts_with('[')) {
        const std::size_t close = authority.find(']');
        if (close == std::string_view::npos) {
            throw std::invalid_argument("The WebSocket address \"" + std::string(url) + "\" opens a bracket around its host and never closes it.");
        }

        host = authority.substr(1, close - 1);
        const std::string_view after = authority.substr(close + 1);
        if (!after.empty() && !after.starts_with(':')) {
            throw std::invalid_argument("The WebSocket address \"" + std::string(url) + "\" has text after the bracket of its host.");
        }

        port = after.empty() ? after : after.substr(1);
    } else if (const std::size_t colon = authority.rfind(':'); colon != std::string_view::npos) {
        host = authority.substr(0, colon);
        port = authority.substr(colon + 1);
    }

    if (host.empty()) {
        throw std::invalid_argument("The WebSocket address \"" + std::string(url) + "\" names no host.");
    }

    address.host = host;
    address.port = port.empty() ? (address.secure ? 443 : 80) : parsePort(port, url);
    address.target = target.empty() ? "/" : std::string(target.starts_with('?') ? "/" : "") + std::string(target);
    return address;
}

int WebSocketProtocol::parsePort(std::string_view text, std::string_view url) {
    int port = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), port);
    if (error != std::errc{} || end != text.data() + text.size() || port < 1 || port > 65535) {
        throw std::invalid_argument("The WebSocket address \"" + std::string(url) + "\" has the port \"" + std::string(text) + "\", and a port is a number from 1 to 65535.");
    }

    return port;
}

std::string WebSocketProtocol::makeKey() {
    return varn::crypto::CryptoPrimitives::base64Encode(varn::crypto::CryptoPrimitives::randomBytes(kKeySize), false, true);
}

std::string WebSocketProtocol::getAccept(std::string_view key) {
    std::string keyed(key);
    keyed += kAcceptGuid;
    const std::string digest = varn::crypto::CryptoPrimitives::digest("SHA1", keyed, false);
    return varn::crypto::CryptoPrimitives::base64Encode(digest, false, true);
}

// The host of the request carries its port only when the port is not the default one of the scheme, and an address of IPv6 keeps its brackets.
std::string WebSocketProtocol::makeRequest(const Address& address, std::string_view key, const std::vector<std::string>& protocols) {
    std::string host = address.host.find(':') == std::string::npos ? address.host : "[" + address.host + "]";
    if (address.port != (address.secure ? 443 : 80)) {
        host += ":" + std::to_string(address.port);
    }

    std::string request = "GET " + address.target + " HTTP/1.1\r\n";
    request += "Host: " + host + "\r\n";
    request += "Upgrade: websocket\r\n";
    request += "Connection: Upgrade\r\n";
    request += "Sec-WebSocket-Key: " + std::string(key) + "\r\n";
    request += "Sec-WebSocket-Version: 13\r\n";
    if (!protocols.empty()) {
        std::string list;
        for (const std::string& name : protocols) {
            list += (list.empty() ? "" : ", ") + name;
        }

        request += "Sec-WebSocket-Protocol: " + list + "\r\n";
    }

    request += "\r\n";
    return request;
}

WebSocketProtocol::Upgrade WebSocketProtocol::readUpgrade(std::string_view head, std::string_view key, const std::vector<std::string>& protocols) {
    const std::string_view statusLine = head.substr(0, head.find("\r\n"));
    const std::size_t codeStart = statusLine.find(' ');
    if (!statusLine.starts_with("HTTP/1.1 ") || codeStart == std::string_view::npos) {
        return {.failure = "The server did not answer the upgrade request with HTTP."};
    }

    const std::string_view status = trim(statusLine.substr(codeStart + 1));
    if (!status.starts_with("101")) {
        return {.failure = "The server did not accept the WebSocket and answered \"" + std::string(status) + "\"."};
    }

    const std::optional<std::string_view> upgrade = findHeader(head, "Upgrade");
    const std::optional<std::string_view> connection = findHeader(head, "Connection");
    if (!upgrade || !hasToken(*upgrade, "websocket") || !connection || !hasToken(*connection, "upgrade")) {
        return {.failure = "The server switched to another protocol than WebSocket."};
    }

    const std::optional<std::string_view> accept = findHeader(head, "Sec-WebSocket-Accept");
    if (!accept || *accept != getAccept(key)) {
        return {.failure = "The server answered the key of the upgrade request with a wrong accept key."};
    }

    if (findHeader(head, "Sec-WebSocket-Extensions")) {
        return {.failure = "The server turned on an extension of WebSocket that the request did not offer."};
    }

    const std::optional<std::string_view> protocol = findHeader(head, "Sec-WebSocket-Protocol");
    if (!protocol) {
        return {};
    }

    if (std::ranges::find(protocols, *protocol) == protocols.end()) {
        return {.failure = "The server chose the subprotocol \"" + std::string(*protocol) + "\", which the request did not offer."};
    }

    return {.protocol = std::string(*protocol)};
}

std::optional<std::string_view> WebSocketProtocol::findHeader(std::string_view head, std::string_view name) {
    std::size_t lineStart = head.find("\r\n");
    while (lineStart != std::string_view::npos) {
        lineStart += 2;
        const std::size_t lineEnd = head.find("\r\n", lineStart);
        const std::string_view line = head.substr(lineStart, lineEnd == std::string_view::npos ? std::string_view::npos : lineEnd - lineStart);
        const std::size_t colon = line.find(':');
        if (colon != std::string_view::npos && isEqualIgnoringCase(trim(line.substr(0, colon)), name)) {
            return trim(line.substr(colon + 1));
        }

        lineStart = lineEnd;
    }

    return std::nullopt;
}

bool WebSocketProtocol::hasToken(std::string_view list, std::string_view token) {
    std::size_t start = 0;
    while (start <= list.size()) {
        const std::size_t comma = list.find(',', start);
        const std::string_view item = trim(list.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start));
        if (isEqualIgnoringCase(item, token)) {
            return true;
        }

        if (comma == std::string_view::npos) {
            return false;
        }

        start = comma + 1;
    }

    return false;
}

bool WebSocketProtocol::isEqualIgnoringCase(std::string_view first, std::string_view second) {
    const auto lower = [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); };
    return std::ranges::equal(first, second, {}, lower, lower);
}

std::string_view WebSocketProtocol::trim(std::string_view text) {
    const std::size_t start = text.find_first_not_of(" \t");
    if (start == std::string_view::npos) {
        return {};
    }

    return text.substr(start, text.find_last_not_of(" \t") - start + 1);
}

// The header takes 2 bytes, then 2 or 8 more for a longer payload, and the mask of 4 bytes that every frame of a client carries.
std::string WebSocketProtocol::makeFrame(Opcode opcode, std::string_view payload) {
    std::string frame;
    frame.reserve(payload.size() + 14);
    frame.push_back(static_cast<char>(0x80U | static_cast<unsigned>(opcode)));

    const std::size_t size = payload.size();
    if (size < 126) {
        frame.push_back(static_cast<char>(0x80U | size));
    } else if (size <= 0xFFFF) {
        frame.push_back(static_cast<char>(0x80U | 126U));
        frame.push_back(static_cast<char>((size >> 8U) & 0xFFU));
        frame.push_back(static_cast<char>(size & 0xFFU));
    } else {
        frame.push_back(static_cast<char>(0x80U | 127U));
        for (int shift = 56; shift >= 0; shift -= 8) {
            frame.push_back(static_cast<char>((static_cast<std::uint64_t>(size) >> static_cast<unsigned>(shift)) & 0xFFU));
        }
    }

    const std::string mask = varn::crypto::CryptoPrimitives::randomBytes(kMaskSize);
    frame += mask;
    frame += payload;
    applyMask(std::span(frame).last(size), mask);
    return frame;
}

// The mask repeats in blocks of eight bytes, which go over the payload as whole words, since an app sends its messages on the frame thread.
void WebSocketProtocol::applyMask(std::span<char> payload, std::string_view mask) {
    std::array<char, sizeof(std::uint64_t)> block{};
    for (std::size_t index = 0; index < block.size(); ++index) {
        block[index] = mask[index % kMaskSize];
    }

    const auto key = std::bit_cast<std::uint64_t>(block);
    const std::size_t whole = payload.size() - payload.size() % block.size();
    char* bytes = payload.data();
    for (std::size_t index = 0; index < whole; index += block.size()) {
        std::uint64_t word = 0;
        std::memcpy(&word, bytes + index, sizeof(word));
        word ^= key;
        std::memcpy(bytes + index, &word, sizeof(word));
    }

    for (std::size_t index = whole; index < payload.size(); ++index) {
        bytes[index] = static_cast<char>(bytes[index] ^ block[index - whole]);
    }
}

std::string WebSocketProtocol::makeClose(int code, std::string_view reason) {
    std::string payload{static_cast<char>((code >> 8) & 0xFF), static_cast<char>(code & 0xFF)};
    payload += reason;
    return makeFrame(Opcode::Close, payload);
}

bool WebSocketProtocol::isKnown(std::uint8_t opcode) {
    return opcode <= 0x2 || (opcode >= 0x8 && opcode <= 0xA);
}

WebSocketProtocol::Read WebSocketProtocol::refuse(int code, std::string sentence) {
    return {.failureCode = code, .failure = std::move(sentence)};
}

WebSocketProtocol::Read WebSocketProtocol::readFrame(std::string_view bytes, std::size_t maxPayload) {
    if (bytes.size() < 2) {
        return {};
    }

    const auto first = static_cast<std::uint8_t>(bytes[0]);
    const auto second = static_cast<std::uint8_t>(bytes[1]);
    const bool final = (first & 0x80U) != 0;
    const auto opcode = static_cast<std::uint8_t>(first & 0x0FU);
    if ((first & 0x70U) != 0) {
        return refuse(kProtocolError, "The server sent a frame with reserved bits, which no extension of the connection gives a meaning.");
    }

    if (!isKnown(opcode)) {
        return refuse(kProtocolError, "The server sent a frame of the unknown kind " + std::to_string(opcode) + ".");
    }

    if ((second & 0x80U) != 0) {
        return refuse(kProtocolError, "The server sent a masked frame, and only a client masks its frames.");
    }

    std::size_t headerSize = 2;
    std::uint64_t size = second & 0x7FU;
    if (size >= 126) {
        const std::size_t lengthSize = size == 126 ? 2 : 8;
        if (bytes.size() < headerSize + lengthSize) {
            return {};
        }

        size = 0;
        for (std::size_t index = 0; index < lengthSize; ++index) {
            size = (size << 8U) | static_cast<std::uint8_t>(bytes[headerSize + index]);
        }

        headerSize += lengthSize;
    }

    const bool control = opcode >= 0x8;
    if (control && (!final || size > kMaxControlPayload)) {
        return refuse(kProtocolError, "The server sent a control frame that is split or longer than 125 bytes.");
    }

    if (!control && size > maxPayload) {
        return refuse(kMessageTooBig, "The server sent a WebSocket message larger than the maximum of " + std::to_string(maxPayload) + " bytes.");
    }

    if (bytes.size() - headerSize < size) {
        return {};
    }

    Frame frame{.opcode = static_cast<Opcode>(opcode), .final = final, .payload = std::string(bytes.substr(headerSize, static_cast<std::size_t>(size)))};
    return {.frame = std::move(frame), .consumed = headerSize + static_cast<std::size_t>(size)};
}

} // namespace haylen::net
