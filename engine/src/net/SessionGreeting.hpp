#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace haylen::net {

// The greeting of a session of players over a WebSocket or WebTransport, three short texts of JSON in the open form that a server or a client of another language speaks too. The client speaks first with a hello, `{}` for a new player or `{"player":2,"key":"..."}` for one that comes back. The server answers with its welcome, `{"player":2,"server":1,"maxMessageSize":262144,"key":"...","returned":false}`, and the client tells with `{}` that it has the new key. Every reader treats its text as hostile and throws `std::invalid_argument` with the sentence that says what is wrong.
class SessionGreeting final {
  public:
    // The player that the client was, or 0 for a new one, and the key that it got with the last welcome.
    struct Hello {
        std::uint32_t player = 0;
        std::string key;
    };

    // The IDs, the largest message of the reliable channels, the key that brings the player back, which is empty on a server that takes nobody back, and whether it came back as the player of the hello, which tells a returned player from a new one that got the same ID on a server that started again.
    struct Welcome {
        std::uint32_t player = 0;
        std::uint32_t server = 0;
        std::uint64_t maxMessageSize = 0;
        std::string key;
        bool returned = false;
    };

    static constexpr std::string_view kReady = "{}";

    // The largest text of a greeting that a server reads.
    static constexpr std::uint64_t kMaxSize = 1024;

    [[nodiscard]] static std::string write(const Hello& hello);
    [[nodiscard]] static std::string write(const Welcome& welcome);
    [[nodiscard]] static Hello readHello(std::string_view text);

    // Refuses a largest message above the bound of its transport.
    [[nodiscard]] static Welcome readWelcome(std::string_view text, std::uint64_t bound);

  private:
    static constexpr std::string_view kHello = "greeting of the client";
    static constexpr std::string_view kWelcome = "welcome of the server";
};

} // namespace haylen::net
