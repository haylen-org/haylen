#pragma once

#include <optional>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "haylen/contract/HaylenContract.h"

namespace haylen::core {

// The services of one scope by their names, which the scope of an engine looks up in the scope of the process when it has no provider of its own, besides the services that it withholds, and the interface of the contract that the plugins of the scope receive.
class ServiceRegistry final {
  public:
    explicit ServiceRegistry(const ServiceRegistry* outer = nullptr);
    ServiceRegistry(const ServiceRegistry&) = delete;
    ServiceRegistry& operator=(const ServiceRegistry&) = delete;

    // Sets the object of a service, which replaces the one before, such as the outermost wrapper of the service.
    void set(std::string_view service, HaylenObject object);

    // Keeps the provider of a service in the outer scope from the scope, which then finds only a provider of its own, such as the window of the process that an embedded app never reaches.
    void withhold(std::string_view service);

    [[nodiscard]] std::optional<HaylenObject> find(HaylenName service) const noexcept;
    [[nodiscard]] std::optional<HaylenObject> find(std::string_view service) const;
    [[nodiscard]] const HaylenKernel& getInterface() const noexcept {
        return kernelInterface;
    }

  private:
    static HaylenName internEntry(void* self, HaylenString name) noexcept;
    [[nodiscard]] static HaylenName internName(HaylenString name) noexcept;
    static HaylenResult findServiceEntry(void* self, HaylenString service, HaylenObject* found, HaylenError* error) noexcept;

    const ServiceRegistry* parent;
    std::unordered_map<HaylenName, HaylenObject> services;
    std::unordered_set<HaylenName> withheld;
    HaylenKernel kernelInterface;
};

} // namespace haylen::core
