// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `da727e84c11a6525416e72454064aada8facac3384fdb4f75db009a8f1f9933c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.PickSource3D`, whose object fills the table of the contract with the functions of the class.
class PickSource3DProvider {
  public:
    virtual ~PickSource3DProvider() = default;

    PickSource3DProvider(const PickSource3DProvider&) = delete;
    PickSource3DProvider& operator=(const PickSource3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PickSource3DClient getClient() noexcept {
        return PickSource3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PickSource3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PickSource3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PickSource3DClient::Placement place(HaylenHandle instance) = 0;
    virtual void move(HaylenHandle instance, const haylen::math::Mat4& transform) = 0;

  protected:
    PickSource3DProvider() = default;

  private:
    static HaylenResult placeEntry(void* self, HaylenHandle instance, HaylenGraphics3DPickSource3DPlacement* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PickSource3DClient::kName, "place", {}}, [&] { *result = PickSource3DClient::Placement::toC(static_cast<PickSource3DProvider*>(self)->place(instance)); });
    }

    static HaylenResult moveEntry(void* self, HaylenHandle instance, HaylenMat4 transform, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PickSource3DClient::kName, "move", {}}, [&] { static_cast<PickSource3DProvider*>(self)->move(instance, haylen::core::ContractValues::fromC(transform)); });
    }

    [[nodiscard]] static const HaylenGraphics3DPickSource3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DPickSource3DTable table{.place = &PickSource3DProvider::placeEntry, .move = &PickSource3DProvider::moveEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
