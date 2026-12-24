// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `c16f63337ed1a04035e360e1f7b7ed6a765c7da399cbeb0ae7281b137dbd5d9a`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Drawer`, whose object fills the table of the contract with the functions of the class.
class DrawerProvider {
  public:
    virtual ~DrawerProvider() = default;

    DrawerProvider(const DrawerProvider&) = delete;
    DrawerProvider& operator=(const DrawerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DrawerClient getClient() noexcept {
        return DrawerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DrawerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DrawerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void draw(DebugDrawClient target) = 0;

  protected:
    DrawerProvider() = default;

  private:
    static HaylenResult drawEntry(void* self, HaylenObject target, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawerClient::kName, "draw", {}}, [&] {
            haylen::core::ContractArguments::require(target, DrawerClient::kName, "draw", "target");
            static_cast<DrawerProvider*>(self)->draw(DebugDrawClient(target));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenDebugDrawerTable& getTable() noexcept {
        static constexpr HaylenDebugDrawerTable table{.draw = &DrawerProvider::drawEntry};
        return table;
    }
};

} // namespace haylen::debug
