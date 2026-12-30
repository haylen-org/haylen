// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `27249fa6d8515a093db7df82414a62a2193080638a9d5da79ce3bd4723187057`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Http`, which calls the table of its provider. The HTTP client of the engine, which sends requests on the event loop through the HTTP stack of each platform and passes each one that is not confidential through the interceptors of `HttpInterceptors`, as the files of the network and every request of plugins do.
class HttpClient final {
  public:
    // Why a request ended without its whole response.
    enum class Failure : std::uint32_t {
        None,
        Invalid,
        Unavailable,
        Offline,
        Interrupted,
        Tls,
        Timeout,
        Cancelled,
        TooLarge,
        Redirect,
        Callback,
    };

    // How a request is sent.
    struct SendOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_HTTP_SEND_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Http.SendOptions";

        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetHttpSendOptions toC(const SendOptions& value) noexcept {
            HaylenNetHttpSendOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static SendOptions fromC(const HaylenNetHttpSendOptions& value) noexcept {
            SendOptions result;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // How an interceptor holds a request.
    struct HoldOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_HTTP_HOLD_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Http.HoldOptions";

        HaylenOwner owner{};
        double seconds{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetHttpHoldOptions toC(const HoldOptions& value) noexcept {
            HaylenNetHttpHoldOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.seconds = value.seconds;
            result.reason = haylen::core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static HoldOptions fromC(const HaylenNetHttpHoldOptions& value) noexcept {
            HoldOptions result;
            result.owner = value.owner;
            result.seconds = value.seconds;
            result.reason = haylen::core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    // A request to send.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_NET_HTTP_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Http.Request";

        std::string_view method{};
        std::string_view url{};
        haylen::core::Variant headers{};
        std::span<const std::byte> body{};
        float timeout{};
        std::uint64_t maxResponseBytes{};
        bool confidential{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetHttpRequest toC(const Request& value) {
            HaylenNetHttpRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.method = haylen::core::ContractValues::toC(value.method);
            result.url = haylen::core::ContractValues::toC(value.url);
            result.headers = haylen::core::ContractValues::toC(value.headers);
            result.body = haylen::core::ContractValues::toC(value.body);
            result.timeout = value.timeout;
            result.maxResponseBytes = value.maxResponseBytes;
            result.confidential = value.confidential;
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenNetHttpRequest& value) {
            Request result;
            result.method = haylen::core::ContractValues::fromC(value.method);
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.headers = haylen::core::ContractValues::fromC(value.headers);
            result.body = haylen::core::ContractValues::fromC(value.body);
            result.timeout = value.timeout;
            result.maxResponseBytes = value.maxResponseBytes;
            result.confidential = value.confidential;
            result.next = value.header.next;
            return result;
        }
    };

    // The response of a server or of an interceptor.
    struct Response {
        static constexpr std::uint64_t kType = HAYLEN_NET_HTTP_RESPONSE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Http.Response";

        std::int32_t status{};
        std::string_view url{};
        haylen::core::Variant headers{};
        std::span<const std::byte> body{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetHttpResponse toC(const Response& value) {
            HaylenNetHttpResponse result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.status = value.status;
            result.url = haylen::core::ContractValues::toC(value.url);
            result.headers = haylen::core::ContractValues::toC(value.headers);
            result.body = haylen::core::ContractValues::toC(value.body);
            return result;
        }
        [[nodiscard]] static Response fromC(const HaylenNetHttpResponse& value) {
            Response result;
            result.status = value.status;
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.headers = haylen::core::ContractValues::fromC(value.headers);
            result.body = haylen::core::ContractValues::fromC(value.body);
            result.next = value.header.next;
            return result;
        }
    };

    // How a request ended, which stays valid while the callback runs.
    struct Answer {
        static constexpr std::uint64_t kType = HAYLEN_NET_HTTP_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Http.Answer";

        HttpClient::Failure failure{};
        std::string_view message{};
        HttpClient::Response response{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetHttpAnswer toC(const Answer& value) {
            HaylenNetHttpAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.failure = static_cast<std::uint32_t>(value.failure);
            result.message = haylen::core::ContractValues::toC(value.message);
            result.response = HttpClient::Response::toC(value.response);
            return result;
        }
        [[nodiscard]] static Answer fromC(const HaylenNetHttpAnswer& value) {
            Answer result;
            result.failure = static_cast<HttpClient::Failure>(value.failure);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.response = HttpClient::Response::fromC(value.response);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Http";

    HttpClient() = default;
    explicit HttpClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetHttpTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle send(const HttpClient::Request& info, const HttpClient::SendOptions& options, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        const HaylenNetHttpRequest infoValue = HttpClient::Request::toC(info);
        const HaylenNetHttpSendOptions optionsValue = HttpClient::SendOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->send(self, &infoValue, &optionsValue, done, &result, failure.getError());
        failure.check(code, kName, "send");
        return result;
    }

    void cancel(HaylenHandle request) const noexcept {
        table->cancel(self, request);
    }

    void setHeader(HaylenHandle request, std::string_view name, std::string_view value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setHeader(self, request, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setHeader");
    }

    void removeHeader(HaylenHandle request, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeHeader(self, request, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "removeHeader");
    }

    void setUrl(HaylenHandle request, std::string_view url) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setUrl(self, request, haylen::core::ContractValues::toC(url), failure.getError());
        failure.check(code, kName, "setUrl");
    }

    void answer(HaylenHandle request, const HttpClient::Response& response) const {
        const HaylenNetHttpResponse responseValue = HttpClient::Response::toC(response);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->answer(self, request, &responseValue, failure.getError());
        failure.check(code, kName, "answer");
    }

    [[nodiscard]] HaylenHandle hold(HaylenHandle request, const HttpClient::HoldOptions& options) const {
        if (table->hold == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The client sends a request as soon as its interceptors prepared it.");
        }
        const HaylenNetHttpHoldOptions optionsValue = HttpClient::HoldOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->hold(self, request, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "hold");
        return result;
    }

    void releaseHold(HaylenHandle hold) const {
        if (table->releaseHold == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The client sends a request as soon as its interceptors prepared it.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->releaseHold(self, hold, failure.getError());
        failure.check(code, kName, "releaseHold");
    }

  private:
    const HaylenNetHttpTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::HttpClient::Failure> : EnumTable<haylen::net::HttpClient::Failure> {
    static constexpr std::array<Entry, 11> kNames{{{"none", Value::None}, {"invalid", Value::Invalid}, {"unavailable", Value::Unavailable}, {"offline", Value::Offline}, {"interrupted", Value::Interrupted}, {"tls", Value::Tls}, {"timeout", Value::Timeout}, {"cancelled", Value::Cancelled}, {"tooLarge", Value::TooLarge}, {"redirect", Value::Redirect}, {"callback", Value::Callback}}};
};

} // namespace haylen::core
