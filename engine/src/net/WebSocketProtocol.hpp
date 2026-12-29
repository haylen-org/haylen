#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::net {

// The client side of the WebSocket protocol without the network: the address, the upgrade request with the answer of the server and the frames, as RFC 6455 describes them.
class WebSocketProtocol final {
  public:
    enum class Opcode : std::uint8_t {
        Continuation = 0x0,
        Text = 0x1,
        Binary = 0x2,
        Close = 0x8,
        Ping = 0x9,
        Pong = 0xA,
    };

    struct Address {
        std::string host{};
        int port = 0;
        std::string target{};
        bool secure = false;
    };

    struct Frame {
        Opcode opcode = Opcode::Text;
        bool final = true;
        std::string payload{};
    };

    // What the start of the bytes received holds: a whole frame with the bytes it takes, nothing yet, or a frame that breaks the protocol, with the code that closes the connection and the sentence that says why.
    struct Read {
        std::optional<Frame> frame{};
        std::size_t consumed = 0;
        int failureCode = 0;
        std::string failure{};
    };

    // The answer of the server to the upgrade request: the subprotocol it chose, or the sentence that says why it did not accept the WebSocket.
    struct Upgrade {
        std::string protocol{};
        std::string failure{};
    };

    static constexpr std::size_t kMaxHeadSize = 16U * 1024U;
    static constexpr std::size_t kMaxControlPayload = 125;
    static constexpr int kNormalClosure = 1000;
    static constexpr int kGoingAway = 1001;
    static constexpr int kProtocolError = 1002;
    static constexpr int kNoStatus = 1005;
    static constexpr int kAbnormalClosure = 1006;
    static constexpr int kMessageTooBig = 1009;

    WebSocketProtocol() = delete;

    // Reads a `ws://` or `wss://` address, and throws `std::invalid_argument` with the reason for an address that names no host, a user, a fragment or a port outside 1 to 65535.
    [[nodiscard]] static Address parseAddress(std::string_view url);

    [[nodiscard]] static std::string makeKey();
    [[nodiscard]] static std::string getAccept(std::string_view key);
    [[nodiscard]] static std::string makeRequest(const Address& address, std::string_view key, const std::vector<std::string>& protocols);

    // Reads the head of the answer, up to and with its empty line.
    [[nodiscard]] static Upgrade readUpgrade(std::string_view head, std::string_view key, const std::vector<std::string>& protocols);

    // Writes a final frame of the client, whose payload a fresh random key masks.
    [[nodiscard]] static std::string makeFrame(Opcode opcode, std::string_view payload);
    [[nodiscard]] static std::string makeClose(int code, std::string_view reason);

    // Reads the frame at the start of the bytes. A frame of a message may carry at most the most bytes given, and a control frame at most 125 bytes.
    [[nodiscard]] static Read readFrame(std::string_view bytes, std::size_t maxPayload);

  private:
    static constexpr std::string_view kAcceptGuid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    static constexpr std::size_t kKeySize = 16;
    static constexpr std::size_t kMaskSize = 4;

    static void applyMask(std::span<char> payload, std::string_view mask);
    [[nodiscard]] static int parsePort(std::string_view text, std::string_view url);
    [[nodiscard]] static std::optional<std::string_view> findHeader(std::string_view head, std::string_view name);
    [[nodiscard]] static bool hasToken(std::string_view list, std::string_view token);
    [[nodiscard]] static bool isEqualIgnoringCase(std::string_view first, std::string_view second);
    [[nodiscard]] static std::string_view trim(std::string_view text);
    [[nodiscard]] static bool isKnown(std::uint8_t opcode);
    [[nodiscard]] static Read refuse(int code, std::string sentence);
};

} // namespace haylen::net
