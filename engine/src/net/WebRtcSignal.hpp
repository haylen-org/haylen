#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::net {

// The signals of a WebRTC connection without the addresses that a player keeps to its own network: the JSON with the description of the session, whose lines may name ways to a player, or with one such way, a candidate.
class WebRtcSignal final {
  public:
    // The signal of this player without the addresses of its own device, or nothing when the signal holds nothing else. The random name that a browser gives such an address says nothing about the network, so it stays.
    [[nodiscard]] static std::optional<std::string> hideOwnAddresses(std::string_view text);

    // The signal of another player without the ways that lead into a private network, or nothing when the signal holds nothing else, so nobody makes this app send packets to a device of the home of its player.
    [[nodiscard]] static std::optional<std::string> refusePrivateAddresses(std::string_view text);

  private:
    // Rewrites one candidate, or answers nothing for one that leaves the signal.
    using Rule = std::optional<std::string> (*)(std::string_view candidate);

    // The words of a candidate by their place: its address, "typ" with its type and, for an address that a server saw, "raddr" with the address of the device behind it and "rport" with the port of that one.
    static constexpr std::size_t kAddress = 4;
    static constexpr std::size_t kTypeMark = 6;
    static constexpr std::size_t kType = 7;
    static constexpr std::size_t kBehind = 8;
    static constexpr std::size_t kBehindAddress = 9;
    static constexpr std::size_t kBehindPort = 11;
    static constexpr std::size_t kWords = 12;

    // What stands in front of the words of a candidate, and in front of that in a line of a description.
    static constexpr std::string_view kPrefix = "candidate:";
    static constexpr std::string_view kLinePrefix = "a=";

    // The name that a browser gives an address, a random UUID before the suffix.
    static constexpr std::string_view kBrowserSuffix = ".local";
    static constexpr std::size_t kBrowserNameSize = 36;

    [[nodiscard]] static std::optional<std::string> apply(std::string_view text, Rule rule);
    [[nodiscard]] static std::string* findText(core::Json& signal, const char* part, const char* field);
    [[nodiscard]] static std::string applyToLines(std::string_view description, Rule rule);
    [[nodiscard]] static std::optional<std::string> hideOwn(std::string_view candidate);
    [[nodiscard]] static std::optional<std::string> refusePrivate(std::string_view candidate);
    [[nodiscard]] static std::array<std::string_view, kWords> split(std::string_view candidate) noexcept;
    [[nodiscard]] static bool isBrowserName(std::string_view address) noexcept;
};

} // namespace haylen::net
