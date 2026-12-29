#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/Http.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"
#include "haylen/net/HttpProvider.hpp"

namespace haylen::core {
class JobSystem;
class Kernel;
} // namespace haylen::core

namespace haylen::net {

class HttpInterceptorChain;

// The service `haylen.net.Http`, which owns the HTTP client of the engine and sends the requests of plugins of every language through it, and the bridge that hands the requests of that client to the interceptors of `haylen.net.HttpInterceptors`. While an interceptor of the contract prepares a request, the functions that change a request reach it by its handle, which is the number of the request in the client.
class HttpService final : public HttpProvider {
  public:
    HttpService() = default;

    // Makes the client on the event loop of the job system with the owners of the kernel, the failure hint of the platform and the interceptors of the engine, which `stop` lets go of.
    void start(core::Kernel& kernel, core::JobSystem& jobs, std::string failureHint, HttpInterceptorChain& chain);
    void stop() noexcept;

    // Throws `std::logic_error` before `start`.
    [[nodiscard]] Http& getHttp() const;

    // Hands the requests of the client to an interceptor of the contract from the next one on, until the lifetime ends.
    void addInterceptor(HttpInterceptorClient interceptor, core::Lifetime lifetime);

    [[nodiscard]] HaylenHandle send(const HttpClient::Request& info, const HttpClient::SendOptions& options, HaylenCallback done) override;
    void cancel(HaylenHandle request) noexcept override;
    void setHeader(HaylenHandle request, std::string_view name, std::string_view value) override;
    void removeHeader(HaylenHandle request, std::string_view name) override;
    void setUrl(HaylenHandle request, std::string_view url) override;
    void answer(HaylenHandle request, const HttpClient::Response& response) override;

  private:
    // An interceptor of the contract among the interceptors of the client.
    class Interceptor final : public Http::Interceptor {
      public:
        Interceptor(HttpService& owner, HttpInterceptorClient added) noexcept : service(owner), client(added) {}

        [[nodiscard]] std::optional<Http::Response> prepare(std::uint64_t number, Http::Request& request) override;
        void complete(const Http::Request& request, const Http::Result& result) override;
        [[nodiscard]] bool hearsContent() const override;

      private:
        HttpService& service;
        HttpInterceptorClient client;
    };

    // A request that an interceptor of the contract prepares, with the response that it answered with.
    struct Preparing {
        std::uint64_t number = 0;
        Http::Request* request = nullptr;
        std::optional<Http::Response> answered;
    };

    [[nodiscard]] Preparing& findPreparing(std::uint64_t number);
    static void deliver(const core::ContractCallback& done, const Http::Result& result);
    static void checkHeader(std::string_view name, std::string_view value);
    static void checkUrl(std::string_view url);
    static void eraseHeader(Http::Headers& headers, std::string_view name);
    [[nodiscard]] static Http::Headers readHeaders(const core::Variant& headers);
    [[nodiscard]] static core::Variant writeHeaders(const Http::Headers& headers);
    [[nodiscard]] static Http::Request readRequest(const HttpClient::Request& info);
    [[nodiscard]] static Http::Response readResponse(const HttpClient::Response& response);
    [[nodiscard]] static HttpClient::Failure toFailure(Http::Failure::Code code);

    std::unique_ptr<Http> http;
    std::optional<core::Owners> owners;
    core::LifetimeSource alive;
    std::vector<Preparing> preparing;
    std::map<std::uint64_t, Http::Transfer> transfers;
};

} // namespace haylen::net
