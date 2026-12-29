// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `a34e69117f47ddc8bdd5fc43e58f41ed2c0eac61187f4c5af9047370c6b2d040`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.HttpInterceptor`, whose object fills the table of the contract with the functions of the class.
class HttpInterceptorProvider {
  public:
    virtual ~HttpInterceptorProvider() = default;

    HttpInterceptorProvider(const HttpInterceptorProvider&) = delete;
    HttpInterceptorProvider& operator=(const HttpInterceptorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] HttpInterceptorClient getClient() noexcept {
        return HttpInterceptorClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static HttpInterceptorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<HttpInterceptorProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void prepare(HaylenHandle request, const HttpClient::Request& info) = 0;
    [[nodiscard]] virtual bool hearsContent() noexcept = 0;
    virtual void complete(const HttpClient::Request& info, const HttpClient::Answer& answer) = 0;

  protected:
    HttpInterceptorProvider() = default;

  private:
    static HaylenResult prepareEntry(void* self, HaylenHandle request, const HaylenNetHttpRequest* info, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpInterceptorClient::kName, "prepare", {{info == nullptr ? nullptr : &info->header, HAYLEN_NET_HTTP_REQUEST_TYPE, "haylen.net.Http.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(info->header.next, static_cast<HttpInterceptorProvider*>(self)->getKnownChains(), HttpInterceptorClient::kName, "prepare");
            static_cast<HttpInterceptorProvider*>(self)->prepare(request, HttpClient::Request::fromC(*info));
        });
        // clang-format on
    }

    static bool hearsContentEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, HttpInterceptorClient::kName, "hearsContent", {}}, [&]() noexcept { return static_cast<HttpInterceptorProvider*>(self)->hearsContent(); });
    }

    static HaylenResult completeEntry(void* self, const HaylenNetHttpRequest* info, const HaylenNetHttpAnswer* answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpInterceptorClient::kName, "complete", {{info == nullptr ? nullptr : &info->header, HAYLEN_NET_HTTP_REQUEST_TYPE, "haylen.net.Http.Request"}, {answer == nullptr ? nullptr : &answer->header, HAYLEN_NET_HTTP_ANSWER_TYPE, "haylen.net.Http.Answer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(info->header.next, static_cast<HttpInterceptorProvider*>(self)->getKnownChains(), HttpInterceptorClient::kName, "complete");
            haylen::core::ContractChain::requireKnown(answer->header.next, static_cast<HttpInterceptorProvider*>(self)->getKnownChains(), HttpInterceptorClient::kName, "complete");
            static_cast<HttpInterceptorProvider*>(self)->complete(HttpClient::Request::fromC(*info), HttpClient::Answer::fromC(*answer));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNetHttpInterceptorTable& getTable() noexcept {
        static constexpr HaylenNetHttpInterceptorTable table{.prepare = &HttpInterceptorProvider::prepareEntry, .hearsContent = &HttpInterceptorProvider::hearsContentEntry, .complete = &HttpInterceptorProvider::completeEntry};
        return table;
    }
};

} // namespace haylen::net
