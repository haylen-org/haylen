#include "net/SessionGreeting.hpp"

#include <format>
#include <optional>

#include "haylen/core/JsonReader.hpp"

namespace haylen::net {

std::string SessionGreeting::write(const Hello& hello) {
    if (hello.key.empty()) {
        return "{}";
    }

    return core::Json{{"player", hello.player}, {"key", hello.key}}.dump();
}

std::string SessionGreeting::write(const Welcome& welcome) {
    return core::Json{{"player", welcome.player}, {"server", welcome.server}, {"maxMessageSize", welcome.maxMessageSize}, {"key", welcome.key}, {"returned", welcome.returned}}.dump();
}

SessionGreeting::Hello SessionGreeting::readHello(std::string_view text) {
    const core::Json root = core::JsonReader::parseSubject(text, kHello);
    const core::JsonReader hello = core::JsonReader::fromSubject(root, std::string(kHello));
    hello.requireObject();
    if (!hello.find("key")) {
        return {};
    }

    return Hello{.player = hello.at("player").readWhole<std::uint32_t>(), .key = hello.at("key").read<std::string>()};
}

SessionGreeting::Welcome SessionGreeting::readWelcome(std::string_view text, std::uint64_t bound) {
    const core::Json root = core::JsonReader::parseSubject(text, kWelcome);
    const core::JsonReader welcome = core::JsonReader::fromSubject(root, std::string(kWelcome));
    welcome.requireObject();

    const core::JsonReader playerKey = welcome.at("player");
    const core::JsonReader serverKey = welcome.at("server");
    const core::JsonReader largestKey = welcome.at("maxMessageSize");
    const std::optional<core::JsonReader> resumeKey = welcome.find("key");
    const std::optional<core::JsonReader> returnedKey = welcome.find("returned");
    Welcome read{.player = playerKey.readWhole<std::uint32_t>(), .server = serverKey.readWhole<std::uint32_t>(), .maxMessageSize = largestKey.readWhole<std::uint32_t>(), .key = resumeKey ? resumeKey->read<std::string>() : std::string(), .returned = returnedKey && returnedKey->read<bool>()};
    if (read.player == 0) {
        playerKey.fail("the ID of a player above 0");
    }

    if (read.server == 0 || read.server == read.player) {
        serverKey.fail("the ID of a player above 0 other than the one of \"player\"");
    }

    if (read.maxMessageSize == 0) {
        largestKey.fail("a whole number above 0");
    }

    if (read.maxMessageSize > bound) {
        largestKey.failBecause(std::format("passes the {} bytes that this connection takes, which the option \"maxMessageSize\" of a WebSocket raises.", bound));
    }

    return read;
}

} // namespace haylen::net
