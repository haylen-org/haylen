#include "net/SessionPlayers.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/Crypto.hpp"
#include "haylen/core/Hex.hpp"

namespace haylen::net {

std::uint32_t SessionPlayers::add() {
    const std::uint32_t player = next++;
    players.emplace(player, Player{});
    return player;
}

bool SessionPlayers::matches(std::string_view key, std::string_view given) {
    return !key.empty() && core::Crypto::equals(core::Crypto::toBytes(key), core::Crypto::toBytes(given));
}

bool SessionPlayers::canReturn(std::uint32_t player, std::string_view key, double now) const {
    const auto found = players.find(player);
    if (found == players.end() || (found->second.until && *found->second.until <= now)) {
        return false;
    }

    return matches(found->second.key, key) || matches(found->second.previousKey, key);
}

std::string SessionPlayers::renew(std::uint32_t player) {
    if (window <= 0.0) {
        return {};
    }

    Player& entry = players.at(player);
    if (std::exchange(entry.until, std::nullopt)) {
        --away;
    }

    entry.previousKey = std::exchange(entry.key, core::Hex::encode(core::Crypto::randomBytes(kKeyBytes)));
    return entry.key;
}

void SessionPlayers::confirm(std::uint32_t player) {
    players.at(player).previousKey.clear();
}

std::optional<std::uint32_t> SessionPlayers::lose(std::uint32_t player, double now) {
    if (window <= 0.0) {
        remove(player);
        return std::nullopt;
    }

    players.at(player).until = now + window;
    ++away;
    if (away <= maxAway) {
        return std::nullopt;
    }

    // clang-format off
    const auto first = std::ranges::min_element(players, {}, [now, this](const auto& entry) {
        return entry.second.until.value_or(now + 2.0 * window);
    });
    // clang-format on
    const std::uint32_t gone = first->first;
    remove(gone);
    return gone;
}

void SessionPlayers::remove(std::uint32_t player) {
    const auto found = players.find(player);
    if (found == players.end()) {
        return;
    }

    if (found->second.until) {
        --away;
    }

    players.erase(found);
}

std::vector<std::uint32_t> SessionPlayers::expire(double now) {
    std::vector<std::uint32_t> gone;
    if (away == 0) {
        return gone;
    }

    for (const auto& [player, entry] : players) {
        if (entry.until && *entry.until <= now) {
            gone.push_back(player);
        }
    }

    for (const std::uint32_t player : gone) {
        remove(player);
    }

    return gone;
}

void SessionPlayers::clear() noexcept {
    players.clear();
    away = 0;
    next = 2;
}

} // namespace haylen::net
