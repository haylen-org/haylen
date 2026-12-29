#include "net/LobbyProtocol.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Utf8.hpp"

namespace haylen::net {

// Writes the fields of a message in the order they are named.
class LobbyProtocol::Writing final {
  public:
    explicit Writing(core::ByteWriter& value) noexcept : writer(value) {}

    void number(std::uint32_t value) {
        writer.writeVarint(value);
    }

    template <typename Enum> void choice(Enum value, Enum) {
        writer.writeInteger(static_cast<std::uint8_t>(value));
    }

    void text(std::string_view value, std::size_t) {
        writer.writeVarint(value.size());
        writer.writeBytes(std::as_bytes(std::span(value.data(), value.size())));
    }

    // A map of texts, numbers and booleans, where each value follows a byte with its kind.
    void data(const core::Variant& value) {
        const std::span<const std::string> keys = value.isNil() ? std::span<const std::string>() : value.getKeys();
        writer.writeVarint(keys.size());
        for (std::size_t index = 0; index < keys.size(); ++index) {
            text(keys[index], 0);
            entry(value.getValues()[index]);
        }
    }

    void flag(bool value) {
        writer.writeInteger(static_cast<std::uint8_t>(value ? 1 : 0));
    }

    void skipRest() const noexcept {}

    void found(const std::vector<FoundLobby>& lobbies) {
        writer.writeVarint(lobbies.size());
        for (const FoundLobby& lobby : lobbies) {
            text(lobby.lobby, 0);
            number(lobby.members);
            number(lobby.maxMembers);
            data(lobby.data);
        }
    }

  private:
    void entry(const core::Variant& value) {
        writer.writeInteger(static_cast<std::uint8_t>(value.getKind()));
        switch (value.getKind()) {
        case core::Variant::Kind::Boolean:
            writer.writeInteger(static_cast<std::uint8_t>(value.getBool() ? 1 : 0));
            return;
        case core::Variant::Kind::Integer:
            writer.writeSignedVarint(value.getInteger());
            return;
        case core::Variant::Kind::Number:
            writer.writeDouble(value.getNumber());
            return;
        default:
            text(value.getString(), 0);
            return;
        }
    }

    core::ByteWriter& writer;
};

// Reads the fields that `Writing` wrote and refuses what no player and no server of this version writes.
class LobbyProtocol::Reading final {
  public:
    explicit Reading(std::span<const std::byte> bytes) noexcept : reader(bytes) {}

    void number(std::uint32_t& value) {
        value = readNumber(reader);
    }

    template <typename Enum> void choice(Enum& value, Enum last) {
        const auto read = reader.readInteger<std::uint8_t>();
        if (read > static_cast<std::uint8_t>(last)) {
            throw std::invalid_argument("A message of a lobby holds a value that this version does not know.");
        }

        value = static_cast<Enum>(read);
    }

    void text(std::string& value, std::size_t largest) {
        const std::uint64_t size = reader.readVarint();
        if (size > largest || size > reader.getRemaining()) {
            throw std::invalid_argument("A message of a lobby holds a text that is too long.");
        }

        const std::span<const std::byte> bytes = reader.readBytes(static_cast<std::size_t>(size));
        value.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        if (!core::Utf8::isValid(value)) {
            throw std::invalid_argument("A message of a lobby holds a text that is no UTF-8.");
        }
    }

    // Every entry takes at least three bytes, so the size of the data bounds how many the map reserves.
    void data(core::Variant& value) {
        const std::size_t start = reader.getPosition();
        const std::uint64_t count = reader.readVarint();
        if (count > kMaxDataSize / 3) {
            throw std::invalid_argument("The data of a lobby holds too many values.");
        }

        std::vector<std::pair<std::string, core::Variant>> entries;
        entries.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t index = 0; index < count; ++index) {
            std::string key;
            text(key, kMaxDataSize);
            entries.emplace_back(std::move(key), entry());
            if (reader.getPosition() - start > kMaxDataSize) {
                throw std::invalid_argument("The data of a lobby is too large.");
            }
        }

        value = core::Variant::fromMap(std::move(entries));
    }

    void flag(bool& value) {
        value = reader.readInteger<std::uint8_t>() != 0;
    }

    // The greeting of another version holds what only that version knows.
    void skipRest() {
        reader.skip(reader.getRemaining());
    }

    void found(std::vector<FoundLobby>& lobbies) {
        const std::uint64_t count = reader.readVarint();
        if (count > kMaxFound) {
            throw std::invalid_argument("A search answers more lobbies than one message holds.");
        }

        lobbies.resize(static_cast<std::size_t>(count));
        for (FoundLobby& lobby : lobbies) {
            text(lobby.lobby, kMaxTextSize);
            number(lobby.members);
            number(lobby.maxMembers);
            data(lobby.data);
        }
    }

    void finish() const {
        if (reader.getRemaining() > 0) {
            throw std::invalid_argument("A message of a lobby holds more bytes than its fields.");
        }
    }

  private:
    [[nodiscard]] core::Variant entry() {
        switch (static_cast<core::Variant::Kind>(reader.readInteger<std::uint8_t>())) {
        case core::Variant::Kind::Boolean:
            return core::Variant::fromBool(reader.readInteger<std::uint8_t>() != 0);
        case core::Variant::Kind::Integer:
            return core::Variant::fromInteger(reader.readSignedVarint());
        case core::Variant::Kind::Number:
            return core::Variant::fromNumber(finiteNumber(reader.readDouble()));
        case core::Variant::Kind::String: {
            std::string value;
            text(value, kMaxDataSize);
            return core::Variant::fromString(std::move(value));
        }
        default:
            throw std::invalid_argument("The data of a lobby holds a value that is no text, number or boolean.");
        }
    }

    [[nodiscard]] static double finiteNumber(double value) {
        if (!std::isfinite(value)) {
            throw std::invalid_argument("The data of a lobby holds a number that is not finite.");
        }

        return value;
    }

    core::ByteReader reader;
};

template <typename Archive, typename Subject> void LobbyProtocol::visit(Archive& archive, Subject& message) {
    archive.number(message.place);
    switch (message.kind) {
    case Kind::Hello:
        archive.number(message.count);
        if (message.count != kVersion) {
            archive.skipRest();
            return;
        }

        archive.text(message.text, kMaxTextSize);
        archive.number(message.member);
        archive.text(message.secret, kMaxTextSize);
        return;
    case Kind::Host:
        archive.number(message.count);
        archive.choice(message.visibility, MatchmakerClient::Visibility::Private);
        archive.data(message.data);
        archive.data(message.memberData);
        archive.text(message.version, kMaxTextSize);
        return;
    case Kind::Join:
        archive.text(message.text, kMaxTextSize);
        archive.data(message.memberData);
        archive.text(message.version, kMaxTextSize);
        return;
    case Kind::JoinOrHost:
        archive.data(message.filter);
        archive.number(message.count);
        archive.choice(message.visibility, MatchmakerClient::Visibility::Private);
        archive.data(message.data);
        archive.data(message.memberData);
        archive.text(message.version, kMaxTextSize);
        return;
    case Kind::Find:
        archive.data(message.filter);
        archive.text(message.version, kMaxTextSize);
        return;
    case Kind::ReplaceMemberData:
        archive.data(message.memberData);
        return;
    case Kind::SetLocked:
    case Kind::LockChanged:
        archive.flag(message.locked);
        return;
    case Kind::ReplaceData:
    case Kind::DataChanged:
        archive.data(message.data);
        return;
    case Kind::Leave:
    case Kind::ClosePeer:
        return;
    case Kind::OpenPeer:
        archive.choice(message.role, Peer::Role::Member);
        archive.number(message.ways);
        return;
    case Kind::Cut:
    case Kind::PeerClosed:
        archive.number(message.station);
        return;
    case Kind::Signal:
        archive.number(message.station);
        archive.text(message.text, kMaxSignalSize);
        return;
    case Kind::Entered:
        archive.number(message.member);
        archive.number(message.count);
        archive.number(message.bytesPerSecond);
        archive.text(message.text, kMaxTextSize);
        archive.text(message.code, kMaxTextSize);
        archive.data(message.data);
        archive.flag(message.locked);
        return;
    case Kind::Refused:
        archive.choice(message.refusal, LobbyRefusal::Removed);
        archive.text(message.version, kMaxTextSize);
        return;
    case Kind::Joined:
        archive.number(message.member);
        archive.text(message.text, kMaxTextSize);
        archive.data(message.memberData);
        return;
    case Kind::MemberDataChanged:
        archive.number(message.member);
        archive.data(message.memberData);
        return;
    case Kind::Left:
    case Kind::OwnerChanged:
    case Kind::RemoveMember:
    case Kind::TransferOwnership:
        archive.number(message.member);
        return;
    case Kind::Found:
        archive.found(message.found);
        return;
    case Kind::PeerOpened:
        archive.number(message.station);
        archive.number(message.member);
        archive.choice(message.role, Peer::Role::Member);
        archive.number(message.ways);
        archive.number(message.epoch);
        archive.flag(message.again);
        return;
    case Kind::Greeted:
        archive.number(message.member);
        archive.text(message.secret, kMaxTextSize);
        archive.number(message.window);
        archive.flag(message.again);
        return;
    case Kind::Resumed:
        archive.number(message.station);
        return;
    case Kind::Settled:
        return;
    case Kind::ConnectionChanged:
        archive.number(message.member);
        archive.flag(message.connected);
        return;
    case Kind::Relay:
        break;
    }

    throw std::invalid_argument("A message of a lobby has a kind that this version does not know.");
}

bool LobbyProtocol::isRelay(std::span<const std::byte> bytes) noexcept {
    return !bytes.empty() && bytes.front() == static_cast<std::byte>(Kind::Relay);
}

void LobbyProtocol::write(core::ByteWriter& writer, const Message& message) {
    writer.clear();
    writer.writeInteger(static_cast<std::uint8_t>(message.kind));
    Writing archive(writer);
    visit(archive, message);
}

LobbyProtocol::Message LobbyProtocol::read(std::span<const std::byte> bytes) {
    if (bytes.empty()) {
        throw std::invalid_argument("A message of a lobby is empty.");
    }

    Message message{.kind = static_cast<Kind>(bytes.front())};
    Reading archive(bytes.subspan(1));
    visit(archive, message);
    archive.finish();
    return message;
}

void LobbyProtocol::writeRelay(core::ByteWriter& writer, std::uint32_t place, std::uint32_t station, std::span<const std::byte> header, std::span<const std::byte> data) {
    writer.clear();
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Relay));
    writer.writeVarint(place);
    writer.writeVarint(station);
    writer.writeBytes(header);
    writer.writeBytes(data);
}

LobbyProtocol::RelayedMessage LobbyProtocol::readRelay(std::span<const std::byte> bytes) {
    core::ByteReader reader(bytes);
    reader.skip(1);
    RelayedMessage message;
    message.place = readNumber(reader);
    message.station = readNumber(reader);
    message.data = reader.readBytes(reader.getRemaining());
    return message;
}

std::uint32_t LobbyProtocol::readNumber(core::ByteReader& reader) {
    const std::uint64_t value = reader.readVarint();
    if (value > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("A message of a lobby holds a number that is too large.");
    }

    return static_cast<std::uint32_t>(value);
}

core::Variant LobbyProtocol::checkData(const core::Variant& data, std::string_view noun) {
    if (data.isNil()) {
        return core::Variant::fromMap({});
    }

    if (data.getKind() != core::Variant::Kind::Map || !std::ranges::all_of(data.getKeys(), &core::Utf8::isValid) || !std::ranges::all_of(data.getValues(), &LobbyProtocol::isPlain)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("{} is a map of texts in UTF-8, finite numbers and booleans.", noun));
    }

    core::ByteWriter writer;
    Writing(writer).data(data);
    if (writer.size() > kMaxDataSize) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("{} takes {} bytes, and a lobby server takes up to {}.", noun, writer.size(), kMaxDataSize));
    }

    return data;
}

void LobbyProtocol::checkVersion(std::string_view version) {
    if (version.size() > kMaxTextSize || !core::Utf8::isValid(version)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The version of the app in a lobby has up to {} bytes of UTF-8.", kMaxTextSize));
    }
}

bool LobbyProtocol::isPlain(const core::Variant& value) {
    const core::Variant::Kind kind = value.getKind();
    const bool finite = kind == core::Variant::Kind::Number && std::isfinite(value.getNumber());
    const bool readable = kind == core::Variant::Kind::String && core::Utf8::isValid(value.getString());
    return finite || readable || kind == core::Variant::Kind::Boolean || kind == core::Variant::Kind::Integer;
}

bool LobbyProtocol::matches(const core::Variant& data, const core::Variant& filter) {
    const std::span<const std::string> keys = filter.getKeys();
    for (std::size_t index = 0; index < keys.size(); ++index) {
        const core::Variant* held = data.find(keys[index]);
        const core::Variant& wanted = filter.getValues()[index];
        if (held == nullptr) {
            return false;
        }

        const bool numbers = isNumber(*held) && isNumber(wanted);
        const bool equal = numbers ? toNumber(*held) == toNumber(wanted) : *held == wanted;
        if (!equal) {
            return false;
        }
    }

    return true;
}

bool LobbyProtocol::isNumber(const core::Variant& value) noexcept {
    return value.getKind() == core::Variant::Kind::Integer || value.getKind() == core::Variant::Kind::Number;
}

double LobbyProtocol::toNumber(const core::Variant& value) {
    return value.getKind() == core::Variant::Kind::Integer ? static_cast<double>(value.getInteger()) : value.getNumber();
}

Failure LobbyProtocol::describe(LobbyRefusal refusal) noexcept {
    switch (refusal) {
    case LobbyRefusal::Version:
        return {.code = Failure::Code::VersionMismatch, .message = "The lobby server runs another version of Haylen. Build the server and the app with the same one."};
    case LobbyRefusal::NotFound:
        return {.code = Failure::Code::NotFound, .message = "No lobby has this ID or invite code."};
    case LobbyRefusal::Full:
        return {.code = Failure::Code::LobbyFull, .message = "The lobby is full."};
    case LobbyRefusal::Entered:
        return {.code = Failure::Code::Failed, .message = "The player is in this lobby already."};
    case LobbyRefusal::TooManyMembers:
        return {.code = Failure::Code::Failed, .message = "The lobby asks for more members than its server takes."};
    case LobbyRefusal::TooManyLobbies:
        return {.code = Failure::Code::Failed, .message = "The player is in as many lobbies as the server lets one player join."};
    case LobbyRefusal::ServerFull:
        return {.code = Failure::Code::ServerFull, .message = "The server holds as many lobbies as it takes."};
    case LobbyRefusal::TooMuchTraffic:
        return {.code = Failure::Code::Failed, .message = "The player sent more bytes than the lobby server carries for one player, so it is in the lobby no more."};
    case LobbyRefusal::TooManyFailedJoins:
        return {.code = Failure::Code::Busy, .message = "Too many joins named no lobby. Wait a moment, check the invite code and join again."};
    case LobbyRefusal::AppVersion:
        return {.code = Failure::Code::VersionMismatch, .message = "The players of the lobby have another version of the app. Update the app to the same one."};
    case LobbyRefusal::Locked:
        return {.code = Failure::Code::LobbyLocked, .message = "The lobby is locked, so nobody joins it."};
    case LobbyRefusal::Removed:
        return {.code = Failure::Code::Removed, .message = "The owner of the lobby removed the player."};
    }

    return {.message = "The lobby server refused the player."};
}

} // namespace haylen::net
