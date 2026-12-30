#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::net {

// The players of the server of a session, whose connections end and come back. Each player has a random key that only its own connection learns, with which it takes its place back for the window after a loss. Every return gives a new key, and the one before it dies as soon as the client has the new one, so a key that somebody copied is worth nothing once the player came back.
class SessionPlayers final {
  public:
    // The window in seconds, where 0 lets nobody come back, and the most players that the server holds a place for while they are away.
    SessionPlayers(double seconds, std::size_t most) noexcept : window(seconds), maxAway(most) {}

    // Takes a new player in and answers its ID, the next one from 2 up.
    [[nodiscard]] std::uint32_t add();

    // Whether the key belongs to the player, which is still here or whose window has not ended. The time of the comparison tells nothing of the key.
    [[nodiscard]] bool canReturn(std::uint32_t player, std::string_view key, double now) const;

    // Makes the next key of a player that joined, which is empty without a window. The key before it stays good until the client has this one, so a welcome that the network lost costs nobody the place.
    [[nodiscard]] std::string renew(std::uint32_t player);

    // The client has its new key, so the one before it ends.
    void confirm(std::uint32_t player);

    // The connection of the player was lost, so its place waits for the window. Beyond the most places the one that ends first goes, whose player the call answers.
    [[nodiscard]] std::optional<std::uint32_t> lose(std::uint32_t player, double now);
    void remove(std::uint32_t player);

    // Lets the places go whose window ended and answers their players.
    [[nodiscard]] std::vector<std::uint32_t> expire(double now);
    void clear() noexcept;

  private:
    struct Player {
        std::string key;
        std::string previousKey;

        // When the place of a player that is away ends.
        std::optional<double> until;
    };

    static constexpr std::size_t kKeyBytes = 32;

    [[nodiscard]] static bool matches(std::string_view key, std::string_view given);

    double window;
    std::size_t maxAway;
    std::map<std::uint32_t, Player> players;
    std::size_t away = 0;
    std::uint32_t next = 2;
};

} // namespace haylen::net
