// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `5a84d81591bf054975810eb722304a66ea984c816a2ee9b0dfc2aa606f1418af`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"
#include "haylen/net/HttpInterceptorsClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.HttpInterceptors`, whose object fills the table of the contract with the functions of the class.
class HttpInterceptorsProvider {
  public:
    virtual ~HttpInterceptorsProvider() = default;

    HttpInterceptorsProvider(const HttpInterceptorsProvider&) = delete;
    HttpInterceptorsProvider& operator=(const HttpInterceptorsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] HttpInterceptorsClient getClient() noexcept {
        return HttpInterceptorsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static HttpInterceptorsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<HttpInterceptorsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] HttpInterceptorsClient getInner() const noexcept {
        return HttpInterceptorsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, HttpInterceptorClient interceptor, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle interceptor) = 0;
    [[nodiscard]] virtual HttpInterceptorClient find(std::string_view name) = 0;

  protected:
    HttpInterceptorsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject interceptor, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpInterceptorsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<HttpInterceptorClient>(interceptor, HttpInterceptorsClient::kName, "add", "interceptor");
            haylen::core::ContractArguments::requireOwner(owner, HttpInterceptorsClient::kName, "add", "owner");
            *result = static_cast<HttpInterceptorsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), HttpInterceptorClient(interceptor), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle interceptor, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpInterceptorsClient::kName, "remove", {}}, [&] { static_cast<HttpInterceptorsProvider*>(self)->remove(interceptor); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, HttpInterceptorsClient::kName, "find", {}}, [&] { *result = static_cast<HttpInterceptorsProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenNetHttpInterceptorsTable& getTable() noexcept {
        static constexpr HaylenNetHttpInterceptorsTable table{.add = &HttpInterceptorsProvider::addEntry, .remove = &HttpInterceptorsProvider::removeEntry, .find = &HttpInterceptorsProvider::findEntry};
        return table;
    }
};

} // namespace haylen::net
