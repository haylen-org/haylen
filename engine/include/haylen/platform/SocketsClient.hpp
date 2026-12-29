// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8ee97f84c0d7b3d2d0e8442800569ea0ba03426ed72ed166d31428a9efca6e38`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/platform/SocketConnectionClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Sockets`, which calls the table of its provider. The TCP client of a platform whose apps open no connection of their own on the event loop of the engine, such as a console, which the sockets of the engine connect through instead. A port or a plugin provides it.
class SocketsClient final {
  public:
    // What happened to a connection.
    enum class EventKind : std::uint32_t {
        Opened,
        Received,
        Ended,
        Failed,
        Closed,
    };

    // How a connection protects its bytes.
    enum class Security : std::uint32_t {
        Plain,
        Tls,
        TlsUnverified,
    };

    // How a connection opens.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SOCKETS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Sockets.Options";

        SocketsClient::Security security{};
        float connectTimeout{};
        bool noDelay{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSocketsOptions toC(const Options& value) noexcept {
            HaylenPlatformSocketsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.security = static_cast<std::uint32_t>(value.security);
            result.connectTimeout = value.connectTimeout;
            result.noDelay = value.noDelay;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPlatformSocketsOptions& value) noexcept {
            Options result;
            result.security = static_cast<SocketsClient::Security>(value.security);
            result.connectTimeout = value.connectTimeout;
            result.noDelay = value.noDelay;
            result.next = value.header.next;
            return result;
        }
    };

    // What happened to a connection, with what it carries.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SOCKETS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Sockets.Event";

        SocketsClient::EventKind kind{};
        std::span<const std::byte> data{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSocketsEvent toC(const Event& value) noexcept {
            HaylenPlatformSocketsEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformSocketsEvent& value) noexcept {
            Event result;
            result.kind = static_cast<SocketsClient::EventKind>(value.kind);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Sockets";
    static constexpr std::string_view kAbsent = "This platform runs the sockets of the engine on the event loop of the engine.";

    SocketsClient() = default;
    explicit SocketsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSocketsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] SocketConnectionClient connect(std::string_view host, std::int32_t port, const SocketsClient::Options& options, HaylenCallback events) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(events);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformSocketsOptions optionsValue = SocketsClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->connect(self, haylen::core::ContractValues::toC(host), port, &optionsValue, events, &result, failure.getError());
        failure.check(code, kName, "connect");
        failure.requireWhole<SocketConnectionClient>(result, kName, "connect");
        return SocketConnectionClient(result);
    }

  private:
    const HaylenPlatformSocketsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::SocketsClient::EventKind> : EnumTable<haylen::platform::SocketsClient::EventKind> {
    static constexpr std::array<Entry, 5> kNames{{{"opened", Value::Opened}, {"received", Value::Received}, {"ended", Value::Ended}, {"failed", Value::Failed}, {"closed", Value::Closed}}};
};

template <> struct EnumNames<haylen::platform::SocketsClient::Security> : EnumTable<haylen::platform::SocketsClient::Security> {
    static constexpr std::array<Entry, 3> kNames{{{"plain", Value::Plain}, {"tls", Value::Tls}, {"tlsUnverified", Value::TlsUnverified}}};
};

} // namespace haylen::core
