// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `2979c481fdcf1a0d636a60c5a32a12cea33f1cb3d3b04a4f6c2565f54afa87ba`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The client of the service `haylen.xr.Sessions`, which calls the table of its provider. The sessions of XR of the app for plugins, which ask whether a runtime runs a mode, open a session, read where the person and the spaces are in every frame and end the session. The bus tells of every change of the state of a session as `XrSessionStateChanged`, and an extension that the plugin adds to `Extensions` receives the session itself, with its sources of input, its layers and its anchors.
class SessionsClient final {
  public:
    // How a request for a session ended.
    enum class Outcome : std::uint32_t {
        Opened,
        Denied,
        Unsupported,
        Failed,
    };

    // The session to open.
    struct Options {
        RuntimeClient::Mode mode{};
        bool hasSpace{};
        SessionClient::Space space{};
        std::span<const HaylenString> required{};
        std::span<const HaylenString> optional{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsOptions toC(const Options& value) noexcept {
            HaylenXrSessionsOptions result{};
            result.header.type = HAYLEN_XR_SESSIONS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.hasSpace = value.hasSpace;
            result.space = static_cast<std::uint32_t>(value.space);
            result.required = value.required.data();
            result.requiredCount = value.required.size();
            result.optional = value.optional.data();
            result.optionalCount = value.optional.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenXrSessionsOptions& value) noexcept {
            Options result;
            result.mode = static_cast<RuntimeClient::Mode>(value.mode);
            result.hasSpace = value.hasSpace;
            result.space = static_cast<SessionClient::Space>(value.space);
            result.required = value.requiredCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.required, value.requiredCount);
            result.optional = value.optionalCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.optional, value.optionalCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a request for a session, which stays valid while the callback runs.
    struct Opened {
        SessionsClient::Outcome outcome{};
        HaylenHandle session{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsOpened toC(const Opened& value) noexcept {
            HaylenXrSessionsOpened result{};
            result.header.type = HAYLEN_XR_SESSIONS_OPENED_TYPE;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.session = value.session;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Opened fromC(const HaylenXrSessionsOpened& value) noexcept {
            Opened result;
            result.outcome = static_cast<SessionsClient::Outcome>(value.outcome);
            result.session = value.session;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A session that the app or a plugin opened, whose text stays valid until the next call.
    struct Info {
        HaylenHandle session{};
        RuntimeClient::Mode mode{};
        SessionClient::Space space{};
        SessionClient::State state{};
        std::string_view runtime{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsInfo toC(const Info& value) noexcept {
            HaylenXrSessionsInfo result{};
            result.header.type = HAYLEN_XR_SESSIONS_INFO_TYPE;
            result.header.next = value.next;
            result.session = value.session;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.space = static_cast<std::uint32_t>(value.space);
            result.state = static_cast<std::uint32_t>(value.state);
            result.runtime = haylen::core::ContractValues::toC(value.runtime);
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenXrSessionsInfo& value) noexcept {
            Info result;
            result.session = value.session;
            result.mode = static_cast<RuntimeClient::Mode>(value.mode);
            result.space = static_cast<SessionClient::Space>(value.space);
            result.state = static_cast<SessionClient::State>(value.state);
            result.runtime = haylen::core::ContractValues::fromC(value.runtime);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.xr.Sessions";

    SessionsClient() = default;
    explicit SessionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrSessionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void getSupport(RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSupport(self, static_cast<std::uint32_t>(mode), owner, answered, failure.getError());
        failure.check(code, kName, "getSupport");
    }

    void open(const SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) const {
        const HaylenXrSessionsOptions optionsValue = SessionsClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &optionsValue, owner, opened, failure.getError());
        failure.check(code, kName, "open");
    }

    void list(HaylenSink sessions) const noexcept {
        table->list(self, sessions);
    }

    [[nodiscard]] SessionsClient::Info getInfo(HaylenHandle session) const {
        HaylenXrSessionsInfo result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInfo(self, session, &result, failure.getError());
        failure.check(code, kName, "getInfo");
        return SessionsClient::Info::fromC(result);
    }

    [[nodiscard]] SessionClient::Frame getFrame(HaylenHandle session) const {
        HaylenXrSessionFrame result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFrame(self, session, &result, failure.getError());
        failure.check(code, kName, "getFrame");
        return SessionClient::Frame::fromC(result);
    }

    [[nodiscard]] SessionClient::View getView(HaylenHandle session, std::uint32_t index) const {
        HaylenXrSessionView result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getView(self, session, index, &result, failure.getError());
        failure.check(code, kName, "getView");
        return SessionClient::View::fromC(result);
    }

    [[nodiscard]] SessionClient::Location locate(HaylenHandle session, SessionClient::Space space) const {
        HaylenXrSessionLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->locate(self, session, static_cast<std::uint32_t>(space), &result, failure.getError());
        failure.check(code, kName, "locate");
        return SessionClient::Location::fromC(result);
    }

    void close(HaylenHandle session) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->close(self, session, failure.getError());
        failure.check(code, kName, "close");
    }

  private:
    const HaylenXrSessionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::SessionsClient::Outcome> : EnumTable<haylen::xr::SessionsClient::Outcome> {
    static constexpr std::array<Entry, 4> kNames{{{"opened", Value::Opened}, {"denied", Value::Denied}, {"unsupported", Value::Unsupported}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
