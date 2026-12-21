#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ServiceClient.hpp"
#include "haylen/lua/ServicesProvider.hpp"

namespace haylen::lua {

// The provider of `haylen.lua.Services`, which the script plugin gives every plugin, so a plugin of any language publishes an object of a registered type for scripts under a name, and a Lua plugin a table, which `haylen.plugins.service` returns. Each name keeps its services in the order they were published, objects and tables alike, so the one published last answers and one that leaves hands the name back to the one before it.
class PublishedServices final : public ServicesProvider {
  public:
    // A service under a name: the object of a plugin, or the table of a Lua plugin.
    struct Published {
        std::optional<ServiceClient> service;
        const Reference* table = nullptr;
    };

    // Takes the lifetimes of the kernel, whose owners end the services of plugins.
    void start(haylen::core::LifetimesClient lifetimes);

    [[nodiscard]] HaylenHandle add(std::string_view name, ServiceClient service, HaylenOwner owner) override;
    void remove(HaylenHandle service) override;

    // Publishes the table of a Lua plugin under the name, and returns the key that `removeTable` takes. Throws `std::invalid_argument` for a name that `add` refuses.
    [[nodiscard]] std::uint64_t addTable(std::string_view name, Reference table);
    void removeTable(std::uint64_t key);

    // Returns the service published last under the name, or nothing when no plugin publishes one.
    [[nodiscard]] std::optional<Published> find(std::string_view name) const;

  private:
    // One service under a name: the handle of an object in the registry, or the key of a table.
    struct Entry {
        HaylenHandle service = 0;
        std::uint64_t key = 0;
        Reference table;
    };

    static void checkName(std::string_view name);
    void forget(HaylenHandle handle, std::uint64_t key);

    std::optional<haylen::core::ContractRegistry<ServiceClient>> entries;
    std::map<std::string, std::vector<Entry>, std::less<>> names;
    std::uint64_t nextKey = 1;
};

} // namespace haylen::lua
