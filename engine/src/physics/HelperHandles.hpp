#pragma once

#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/SlotMap.hpp"
#include "physics/HelperVariants.hpp"
#include "physics/WorldsService.hpp"

namespace haylen::physics {

// The handles of the helpers of the worlds of a dimension that no body names, such as characters, whoever made them. A helper takes its handle the first time a plugin reaches it and keeps it until it ends, and the handle fails from then on. The helper is a variant of pointers to its classes.
template <typename Types, typename Helper> class HelperHandles final {
  public:
    // The noun names a helper in the sentences of the errors, such as `character`.
    HelperHandles(const WorldsService<Types>& made, std::string_view noun) noexcept : worlds(made), name(noun) {}

    ~HelperHandles() {
        clear();
    }

    HelperHandles(const HelperHandles&) = delete;
    HelperHandles& operator=(const HelperHandles&) = delete;

    // Forgets every helper, which lives on.
    void clear() {
        entries.removeAll([](Entry entry) { entry.ending.disconnect(); });
        handles.clear();
    }

    // Returns the handle of a helper that lives in the world.
    [[nodiscard]] HaylenHandle getHandle(HaylenHandle world, const Helper& helper) {
        const void* address = HelperVariants::getAddress(helper);
        if (const auto known = handles.find(address); known != handles.end()) {
            return known->second;
        }

        const HaylenHandle handle = entries.add(Entry{.world = world, .helper = helper, .ending = {}});
        handles.emplace(address, handle);
        // clang-format off
        entries.find(handle)->ending = HelperVariants::getLifetime(helper).onEnd([this, address, handle] {
            handles.erase(address);
            static_cast<void>(entries.remove(handle));
        });
        // clang-format on
        return handle;
    }

    // Returns a helper that lives in a world that takes calls. Throws as `WorldsService::require` does, and `core::ContractError` with `HAYLEN_RESULT_STALE` for a helper that is gone.
    [[nodiscard]] Helper require(HaylenHandle handle) const {
        const Helper found = find(handle);
        if (!HelperVariants::isValid(found)) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} lost its body, which was destroyed.", describe(handle)));
        }

        return found;
    }

    // Destroys a helper, also one that lost its body. Throws as `require` does for one that is gone.
    void destroy(HaylenHandle handle) {
        std::visit([](auto* ended) { ended->destroy(); }, find(handle));
    }

  private:
    struct Entry {
        HaylenHandle world = 0;
        Helper helper{};
        core::Connection ending;
    };

    [[nodiscard]] Helper find(HaylenHandle handle) const {
        const Entry* entry = entries.find(handle);
        if (entry == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} was released, or its owner or its world ended.", describe(handle)));
        }

        static_cast<void>(worlds.require(entry->world));
        return entry->helper;
    }

    [[nodiscard]] std::string describe(HaylenHandle handle) const {
        return std::format("The {} {} {}", Types::kDimension, name, handle);
    }

    const WorldsService<Types>& worlds;
    std::string_view name;
    core::SlotMap<Entry> entries;
    std::unordered_map<const void*, HaylenHandle> handles;
};

} // namespace haylen::physics
