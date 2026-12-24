// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `3a40e5c35bc02a5a9500c280b147f4f49be4d325f30d105ccc8260b9a12842d3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/procedural/Boolean3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::procedural3d {

// The base of an implementation of `haylen.procedural3d.Boolean3D`, whose object fills the table of the contract with the functions of the class.
class Boolean3DProvider {
  public:
    virtual ~Boolean3DProvider() = default;

    Boolean3DProvider(const Boolean3DProvider&) = delete;
    Boolean3DProvider& operator=(const Boolean3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Boolean3DClient getClient() noexcept {
        return Boolean3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Boolean3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Boolean3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void combine(const Boolean3DClient::Solid& first, const Boolean3DClient::Solid& second, Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces) = 0;

  protected:
    Boolean3DProvider() = default;

  private:
    static HaylenResult combineEntry(void* self, const HaylenProcedural3DBoolean3DSolid* first, const HaylenProcedural3DBoolean3DSolid* second, uint32_t operation, HaylenSink points, HaylenSink faces, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Boolean3DClient::kName, "combine", {{first == nullptr ? nullptr : &first->header, HAYLEN_PROCEDURAL3D_BOOLEAN3D_SOLID_TYPE, "haylen.procedural3d.Boolean3D.Solid"}, {second == nullptr ? nullptr : &second->header, HAYLEN_PROCEDURAL3D_BOOLEAN3D_SOLID_TYPE, "haylen.procedural3d.Boolean3D.Solid"}}}, [&] {
            haylen::core::ContractChain::requireKnown(first->header.next, static_cast<Boolean3DProvider*>(self)->getKnownChains(), Boolean3DClient::kName, "combine");
            haylen::core::ContractChain::requireKnown(second->header.next, static_cast<Boolean3DProvider*>(self)->getKnownChains(), Boolean3DClient::kName, "combine");
            static_cast<Boolean3DProvider*>(self)->combine(Boolean3DClient::Solid::fromC(*first), Boolean3DClient::Solid::fromC(*second), static_cast<Boolean3DClient::Operation>(operation), points, faces);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenProcedural3DBoolean3DTable& getTable() noexcept {
        static constexpr HaylenProcedural3DBoolean3DTable table{.combine = &Boolean3DProvider::combineEntry};
        return table;
    }
};

} // namespace haylen::procedural3d
