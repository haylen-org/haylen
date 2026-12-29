// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `1f99426a83ba58beb01280c3878cb47572a5b780b2589da0e4b52ae5e18829e1`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/FailureCode.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.Lobby`, which calls the table of its provider. The place of one player in a lobby of a matchmaker, where players meet before a match, which reports what happens to the lobby through the callback that `hostLobby` or `joinLobby` of its matchmaker took, on the frame thread. Once it entered, a lobby reports `ownerChanged` with its owner and `joined` with every member, its own player among them, before anything else. The one who opened it lets it go once with `release`, which leaves the lobby without reporting anything more, and no call reaches it after that.
class LobbyClient final {
  public:
    // What happened to the lobby.
    enum class EventKind : std::uint32_t {
        Entered,
        Failed,
        Joined,
        Left,
        DataChanged,
        OwnerChanged,
        Closed,
        ConnectionChanged,
        MemberDataChanged,
        LockChanged,
    };

    // What happened to the lobby, with what it carries, which stays valid while the callback runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_NET_LOBBY_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Lobby.Event";

        LobbyClient::EventKind kind{};
        std::string_view lobby{};
        std::string_view inviteCode{};
        std::string_view member{};
        std::string_view name{};
        std::uint32_t maxMembers{};
        haylen::core::Variant data{};
        FailureCode code{};
        std::string_view message{};
        bool connected{};
        haylen::core::Variant memberData{};
        bool locked{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetLobbyEvent toC(const Event& value) {
            HaylenNetLobbyEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.lobby = haylen::core::ContractValues::toC(value.lobby);
            result.inviteCode = haylen::core::ContractValues::toC(value.inviteCode);
            result.member = haylen::core::ContractValues::toC(value.member);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.maxMembers = value.maxMembers;
            result.data = haylen::core::ContractValues::toC(value.data);
            result.code = static_cast<std::uint32_t>(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            result.connected = value.connected;
            result.memberData = haylen::core::ContractValues::toC(value.memberData);
            result.locked = value.locked;
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenNetLobbyEvent& value) {
            Event result;
            result.kind = static_cast<LobbyClient::EventKind>(value.kind);
            result.lobby = haylen::core::ContractValues::fromC(value.lobby);
            result.inviteCode = haylen::core::ContractValues::fromC(value.inviteCode);
            result.member = haylen::core::ContractValues::fromC(value.member);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.maxMembers = value.maxMembers;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.code = static_cast<FailureCode>(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.connected = value.connected;
            result.memberData = haylen::core::ContractValues::fromC(value.memberData);
            result.locked = value.locked;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Lobby";

    LobbyClient() = default;
    explicit LobbyClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetLobbyTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->replaceData == nullptr) {
            return "the function \"replaceData\"";
        }
        if (table->replaceMemberData == nullptr) {
            return "the function \"replaceMemberData\"";
        }
        if (table->removeMember == nullptr) {
            return "the function \"removeMember\"";
        }
        if (table->transferOwnership == nullptr) {
            return "the function \"transferOwnership\"";
        }
        if (table->setLocked == nullptr) {
            return "the function \"setLocked\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void replaceData(const haylen::core::Variant& data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replaceData(self, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "replaceData");
    }

    void replaceMemberData(const haylen::core::Variant& data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replaceMemberData(self, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "replaceMemberData");
    }

    void removeMember(std::string_view member) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeMember(self, haylen::core::ContractValues::toC(member), failure.getError());
        failure.check(code, kName, "removeMember");
    }

    void transferOwnership(std::string_view member) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->transferOwnership(self, haylen::core::ContractValues::toC(member), failure.getError());
        failure.check(code, kName, "transferOwnership");
    }

    void setLocked(bool locked) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLocked(self, locked, failure.getError());
        failure.check(code, kName, "setLocked");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNetLobbyTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::LobbyClient::EventKind> : EnumTable<haylen::net::LobbyClient::EventKind> {
    static constexpr std::array<Entry, 10> kNames{{{"entered", Value::Entered}, {"failed", Value::Failed}, {"joined", Value::Joined}, {"left", Value::Left}, {"dataChanged", Value::DataChanged}, {"ownerChanged", Value::OwnerChanged}, {"closed", Value::Closed}, {"connectionChanged", Value::ConnectionChanged}, {"memberDataChanged", Value::MemberDataChanged}, {"lockChanged", Value::LockChanged}}};
};

} // namespace haylen::core
