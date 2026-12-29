// The command "haylen engine contract" generates this file from `engine/contract/lighting2d.json`, and the digest of the rest of the file is `3013f38a1f36da8329fcfba04241e772c745c3129dbc212631b2371b8a42ccbb`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/lighting/Lighting2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lighting2d {

// The base of an implementation of `haylen.lighting2d.Lighting2D`, whose object fills the table of the contract with the functions of the class.
class Lighting2DProvider {
  public:
    virtual ~Lighting2DProvider() = default;

    Lighting2DProvider(const Lighting2DProvider&) = delete;
    Lighting2DProvider& operator=(const Lighting2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Lighting2DClient getClient() noexcept {
        return Lighting2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Lighting2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Lighting2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Lighting2DClient getInner() const noexcept {
        return Lighting2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual haylen::math::Color illuminate(std::uint64_t tree, haylen::math::Vec2 point, const Lighting2DClient::Query& query) = 0;

  protected:
    Lighting2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult illuminateEntry(void* self, uint64_t tree, HaylenVec2 point, const HaylenLighting2DLighting2DQuery* query, HaylenColor* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Lighting2DClient::kName, "illuminate", {{query == nullptr ? nullptr : &query->header, HAYLEN_LIGHTING2D_LIGHTING2D_QUERY_TYPE, "haylen.lighting2d.Lighting2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<Lighting2DProvider*>(self)->getKnownChains(), Lighting2DClient::kName, "illuminate");
            *result = haylen::core::ContractValues::toC(static_cast<Lighting2DProvider*>(self)->illuminate(tree, haylen::core::ContractValues::fromC(point), Lighting2DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenLighting2DLighting2DTable& getTable() noexcept {
        static constexpr HaylenLighting2DLighting2DTable table{.illuminate = &Lighting2DProvider::illuminateEntry};
        return table;
    }
};

} // namespace haylen::lighting2d
