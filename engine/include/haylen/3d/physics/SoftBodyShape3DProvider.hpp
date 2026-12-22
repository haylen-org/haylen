// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `c02db9f1ac0c6901004ba28787dd440fc31298769eabcbed335db48457076817`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/SoftBodyShape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.SoftBodyShape3D`, whose object fills the table of the contract with the functions of the class.
class SoftBodyShape3DProvider {
  public:
    virtual ~SoftBodyShape3DProvider() = default;

    SoftBodyShape3DProvider(const SoftBodyShape3DProvider&) = delete;
    SoftBodyShape3DProvider& operator=(const SoftBodyShape3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SoftBodyShape3DClient getClient() noexcept {
        return SoftBodyShape3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SoftBodyShape3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SoftBodyShape3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void release() noexcept = 0;

  protected:
    SoftBodyShape3DProvider() = default;

  private:
    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<SoftBodyShape3DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics3DSoftBodyShape3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DSoftBodyShape3DTable table{.release = &SoftBodyShape3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics3d
