// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `65b419d648e4f0bcaf59b8aacbf160ace03b84a70aa20160682ce3c40923e979`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/net/HttpClient.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.HttpInterceptor`, which calls the table of its provider. A step that the HTTP requests of the app pass through, those of its scripts, its plugins and its files of the network, which a plugin adds to `HttpInterceptors`, such as one that signs requests in, answers them from a cache or writes them to a log. It prepares each request before it leaves, in the order the interceptors were added, and hears how each one ended. It runs on the frame thread, so a request made on another thread leaves once the next poll of the event loop prepared it.
class HttpInterceptorClient final {
  public:
    static constexpr std::string_view kName = "haylen.net.HttpInterceptor";

    HttpInterceptorClient() = default;
    explicit HttpInterceptorClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetHttpInterceptorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->prepare == nullptr) {
            return "the function \"prepare\"";
        }
        if (table->hearsContent == nullptr) {
            return "the function \"hearsContent\"";
        }
        if (table->complete == nullptr) {
            return "the function \"complete\"";
        }
        return {};
    }

    void prepare(std::uint64_t request, const HttpClient::Request& info) const {
        const HaylenNetHttpRequest infoValue = HttpClient::Request::toC(info);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->prepare(self, request, &infoValue, failure.getError());
        failure.check(code, kName, "prepare");
    }

    [[nodiscard]] bool hearsContent() const noexcept {
        return table->hearsContent(self);
    }

    void complete(const HttpClient::Request& info, const HttpClient::Answer& answer) const {
        const HaylenNetHttpRequest infoValue = HttpClient::Request::toC(info);
        const HaylenNetHttpAnswer answerValue = HttpClient::Answer::toC(answer);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->complete(self, &infoValue, &answerValue, failure.getError());
        failure.check(code, kName, "complete");
    }

  private:
    const HaylenNetHttpInterceptorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
