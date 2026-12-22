// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `7fa514ad5edc79a2d74e7744f3a3490ddd43041eae10c46c0b0b374611358db9`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Shape3D`, whose object fills the table of the contract with the functions of the class.
class Shape3DProvider {
  public:
    virtual ~Shape3DProvider() = default;

    Shape3DProvider(const Shape3DProvider&) = delete;
    Shape3DProvider& operator=(const Shape3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Shape3DClient getClient() noexcept {
        return Shape3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Shape3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Shape3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Shape3DClient::Facts getFacts() noexcept = 0;
    virtual void readTriangles(HaylenSink corners) noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    Shape3DProvider() = default;

  private:
    static void getFactsEntry(void* self, HaylenPhysics3DShape3DFacts* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Shape3DClient::Facts::toC(static_cast<Shape3DProvider*>(self)->getFacts()); });
    }

    static void readTrianglesEntry(void* self, HaylenSink corners) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Shape3DProvider*>(self)->readTriangles(corners); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Shape3DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics3DShape3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DShape3DTable table{.getFacts = &Shape3DProvider::getFactsEntry, .readTriangles = &Shape3DProvider::readTrianglesEntry, .release = &Shape3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics3d
