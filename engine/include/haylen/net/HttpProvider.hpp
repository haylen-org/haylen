// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `4c6e6f587ee5ddf8ae65804d0444bc1a2f3b2fe874a7ae129fbd3f2a5dc63bb4`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/HttpClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Http`, whose object fills the table of the contract with the functions of the class.
class HttpProvider {
  public:
    virtual ~HttpProvider() = default;

    HttpProvider(const HttpProvider&) = delete;
    HttpProvider& operator=(const HttpProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] HttpClient getClient() noexcept {
        return HttpClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static HttpProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<HttpProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] HttpClient getInner() const noexcept {
        return HttpClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual std::uint64_t send(const HttpClient::Request& info, HaylenCallback done) = 0;
    virtual void cancel(std::uint64_t request) noexcept = 0;
    virtual void setHeader(std::uint64_t request, std::string_view name, std::string_view value) = 0;
    virtual void removeHeader(std::uint64_t request, std::string_view name) = 0;
    virtual void setUrl(std::uint64_t request, std::string_view url) = 0;
    virtual void answer(std::uint64_t request, const HttpClient::Response& response) = 0;

  protected:
    HttpProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult sendEntry(void* self, const HaylenNetHttpRequest* info, HaylenCallback done, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpClient::kName, "send", {{info == nullptr ? nullptr : &info->header, HAYLEN_NET_HTTP_REQUEST_TYPE, "haylen.net.Http.Request"}}}, [&]() noexcept {
            if (info != nullptr && info->header.type == HAYLEN_NET_HTTP_REQUEST_TYPE) {
                static_cast<HttpProvider*>(self)->releaseChain(info->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(info->header.next, static_cast<HttpProvider*>(self)->getKnownChains(), HttpClient::kName, "send");
            const auto infoValue = HttpClient::Request::fromC(*info);
            handed.pass();
            *result = static_cast<HttpProvider*>(self)->send(infoValue, done);
        });
        // clang-format on
    }

    static void cancelEntry(void* self, uint64_t request) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, HttpClient::kName, "cancel", {}}, [&]() noexcept { static_cast<HttpProvider*>(self)->cancel(request); });
    }

    static HaylenResult setHeaderEntry(void* self, uint64_t request, HaylenString name, HaylenString value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpClient::kName, "setHeader", {}}, [&] { static_cast<HttpProvider*>(self)->setHeader(request, haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult removeHeaderEntry(void* self, uint64_t request, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpClient::kName, "removeHeader", {}}, [&] { static_cast<HttpProvider*>(self)->removeHeader(request, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult setUrlEntry(void* self, uint64_t request, HaylenString url, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpClient::kName, "setUrl", {}}, [&] { static_cast<HttpProvider*>(self)->setUrl(request, haylen::core::ContractValues::fromC(url)); });
    }

    static HaylenResult answerEntry(void* self, uint64_t request, const HaylenNetHttpResponse* response, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpClient::kName, "answer", {{response == nullptr ? nullptr : &response->header, HAYLEN_NET_HTTP_RESPONSE_TYPE, "haylen.net.Http.Response"}}}, [&] {
            haylen::core::ContractChain::requireKnown(response->header.next, static_cast<HttpProvider*>(self)->getKnownChains(), HttpClient::kName, "answer");
            static_cast<HttpProvider*>(self)->answer(request, HttpClient::Response::fromC(*response));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNetHttpTable& getTable() noexcept {
        static constexpr HaylenNetHttpTable table{.send = &HttpProvider::sendEntry, .cancel = &HttpProvider::cancelEntry, .setHeader = &HttpProvider::setHeaderEntry, .removeHeader = &HttpProvider::removeHeaderEntry, .setUrl = &HttpProvider::setUrlEntry, .answer = &HttpProvider::answerEntry};
        return table;
    }
};

} // namespace haylen::net
