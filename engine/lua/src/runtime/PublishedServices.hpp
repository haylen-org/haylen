#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/ServiceClient.hpp"
#include "haylen/lua/ServicesProvider.hpp"

namespace haylen::lua {

// The provider of `haylen.lua.Services`, which the script plugin gives every plugin, so a plugin of any language publishes an object of a registered type for scripts under a name, which `haylen.plugins.service` returns. Each name keeps its services in the order they were published, so the one published last answers and one that leaves hands the name back to the one before it.
class PublishedServices final : public ServicesProvider {
  public:
    // Takes the lifetimes of the kernel, whose owners end the services of plugins.
    void start(haylen::core::LifetimesClient lifetimes);

    [[nodiscard]] HaylenHandle add(std::string_view name, ServiceClient service, HaylenOwner owner) override;
    void remove(HaylenHandle service) override;

    // Returns the service published last under the name, or nothing when no plugin publishes one.
    [[nodiscard]] std::optional<ServiceClient> find(std::string_view name) const;

  private:
    static void checkName(std::string_view name);
    void forget(HaylenHandle handle);

    std::optional<haylen::core::ContractRegistry<ServiceClient>> entries;
    std::map<std::string, std::vector<HaylenHandle>, std::less<>> names;
};

} // namespace haylen::lua
