// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `cd1ebcd0c65255821f040d31e1523465a1e35e5f64937b5f9c5f1f091dc82e6a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.HttpInterceptors`, which calls the table of its provider. The interceptors that plugins add to every HTTP request of the engine that is not confidential, in the order they were added.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, HttpInterceptorClient interceptor, HaylenOwner owner) const {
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
        failure.require(result, kName, "find");
        return HttpInterceptorClient(result);
    }

  private:
    const HaylenNetHttpInterceptorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
