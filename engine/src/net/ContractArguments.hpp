#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/net/WebSocket.hpp"

namespace haylen::net {

// Reads what plugins hand the services of the network, whose options of 0 stand for the defaults of the engine, and turns what the classes of the network throw into the results of the contract.
class ContractArguments final {
  public:
    ContractArguments() = delete;

    // The bytes of a key of the network, whether it signs, encrypts or checks.
    using Key = std::array<std::uint8_t, 32>;

    // Runs the call and turns what the classes of the engine throw for options out of their ranges into the result `invalid`.
    template <std::invocable Call> static auto checked(Call&& call) {
        try {
            return std::forward<Call>(call)();
        } catch (const std::invalid_argument& error) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
        }
    }

    // Sets the option unless the value is the 0 that stands for the default of the engine.
    template <typename Option, typename Value> static void set(Option& option, Value value) {
        if (value != Value{}) {
            option = static_cast<Option>(value);
        }
    }

    // Returns the value of the same name of another enum, and throws the result `invalid` for a number of a plugin of C that names no value.
    template <typename To, typename From> [[nodiscard]] static To toEnum(From value) {
        if (!core::EnumNames<From>::indexOf(value)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The number {} names no value of its enum.", static_cast<std::int64_t>(value)));
        }

        return *core::EnumNames<To>::fromName(core::EnumNames<From>::name(value));
    }

    // Throws the result `invalid` for a number that is no port.
    [[nodiscard]] static int readPort(std::uint32_t port);

    // Throws the result `invalid` for bytes of another size than a key, whose name the sentence holds.
    [[nodiscard]] static Key readKey(std::span<const std::byte> bytes, std::string_view name);
    [[nodiscard]] static std::vector<std::string> readTexts(std::span<const HaylenString> texts);
    [[nodiscard]] static std::vector<WebRtcSession::IceServer> readIceServers(std::span<const HaylenNetSessionsIceServer> servers);
    [[nodiscard]] static WebSocket::Reconnect readReconnect(const SocketsClient::Reconnect& options) noexcept;

  private:
    static constexpr std::uint32_t kMaxPort = 65535;
};

} // namespace haylen::net
