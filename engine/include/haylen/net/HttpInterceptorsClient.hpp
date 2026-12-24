// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `c3ded1e0e0fbb4ab4aa96e117f87d3592b42662160e3dbe692611a12d552bbd8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.HttpInterceptors`, which calls the table of its provider. The interceptors that plugins add to the HTTP requests of the app that are not confidential, in the order they were added.
class HttpInterceptorsClient final {
  public:
    static constexpr std::string_view kName = "haylen.net.HttpInterceptors";

    HttpInterceptorsClient() = default;
    explicit HttpInterceptorsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetHttpInterceptorsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, HttpInterceptorClient interceptor, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), interceptor.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle interceptor) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, interceptor, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] HttpInterceptorClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<HttpInterceptorClient>(result, kName, "find");
        return HttpInterceptorClient(result);
    }

  private:
    const HaylenNetHttpInterceptorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
