#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "support/LoopbackPeer.hpp"

namespace haylen::test {

// The server side of the WebSocket protocol over a connection of a `LoopbackServer`, written from RFC 6455 apart from the client of the engine, so the tests of that client check it against what the protocol says. It reads the frames of the client, which a client masks, and writes the frames of a server, which carry no mask.
class LoopbackWebSocket final {
  public:
    enum class Opcode : std::uint8_t {
        Continuation = 0x0,
        Text = 0x1,
        Binary = 0x2,
        Close = 0x8,
        Ping = 0x9,
        Pong = 0xA,
    };

    struct Frame {
        Opcode opcode = Opcode::Text;
        bool final = true;
        std::string payload{};
    };

    // The upgrade request of the client: its target, such as `/echo`, and its head with the header fields.
    struct Request {
        std::string target{};
        std::string head{};
    };

    explicit LoopbackWebSocket(LoopbackPeer& connection);

    // Reads the head of the upgrade request, or answers nothing when the client sent none.
    [[nodiscard]] std::optional<Request> readRequest();

    // Answers the upgrade request with the status that switches to WebSocket, and with the subprotocol when one is given.
    bool accept(const Request& request, std::string_view protocol = {});

    // Answers the request with an HTTP status line, such as `403 Forbidden`, and no body.
    bool refuse(std::string_view status);

    // Reads one frame of the client, or answers nothing when the client hung up or sent a frame without its mask.
    [[nodiscard]] std::optional<Frame> receive();

    bool send(Opcode opcode, std::string_view payload, bool final = true);

    // Sends a close frame with the code and the reason.
    bool close(int code, std::string_view reason);

    // The accept key of the key of a request, which the protocol computes from SHA-1 and Base64.
    [[nodiscard]] static std::string getAccept(std::string_view key);

    // The bytes of a frame of a server, without a mask.
    [[nodiscard]] static std::string makeFrame(Opcode opcode, std::string_view payload, bool final = true);

  private:
    static constexpr std::string_view kAcceptGuid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

    LoopbackPeer& peer;
};

} // namespace haylen::test
