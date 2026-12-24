// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `9d3406d09ab8bf89947259ee8bfd1dbe0f6a8a61050b66a69f6b7926d625e817`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

#include "haylen/2d/navigation/Backend2DClient.hpp"
#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

// The base of an implementation of `haylen.navigation2d.Backend2D`, whose object fills the table of the contract with the functions of the class.
class Backend2DProvider {
  public:
    virtual ~Backend2DProvider() = default;

    Backend2DProvider(const Backend2DProvider&) = delete;
    Backend2DProvider& operator=(const Backend2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {table, this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Backend2DClient getClient() noexcept {
        return Backend2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Backend2DProvider* findProvider(HaylenObject object) noexcept {
        return isOwn(object) ? static_cast<Backend2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    [[nodiscard]] virtual NavigationCapabilities2D getCapabilities() noexcept {
        return {};
    }
    [[nodiscard]] virtual NavMesh2DClient bake(const NavGeometry2D& geometry, const BakeSettings2D& settings) = 0;
    [[nodiscard]] virtual NavMesh2DClient decode(std::span<const std::byte> /*bytes*/, std::string_view /*file*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend reads and writes no files of meshes.");
    }

  protected:
    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.
    template <typename Implementation> explicit Backend2DProvider(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {}

  private:
    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Backend2DProvider*>(self)->getName()); });
    }

    static void getCapabilitiesEntry(void* self, HaylenNavigation2DNavigationCapabilities2D* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = NavigationCapabilities2D::toC(static_cast<Backend2DProvider*>(self)->getCapabilities()); });
    }

    static HaylenResult bakeEntry(void* self, const HaylenNavigation2DNavGeometry2D* geometry, const HaylenNavigation2DBakeSettings2D* settings, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Backend2DClient::kName, "bake", {{geometry == nullptr ? nullptr : &geometry->header, HAYLEN_NAVIGATION2D_NAV_GEOMETRY2D_TYPE, "haylen.navigation2d.NavGeometry2D"}, {settings == nullptr ? nullptr : &settings->header, HAYLEN_NAVIGATION2D_BAKE_SETTINGS2D_TYPE, "haylen.navigation2d.BakeSettings2D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(geometry->header.next, static_cast<Backend2DProvider*>(self)->getKnownChains(), Backend2DClient::kName, "bake");
            haylen::core::ContractChain::requireKnown(settings->header.next, static_cast<Backend2DProvider*>(self)->getKnownChains(), Backend2DClient::kName, "bake");
            *result = static_cast<Backend2DProvider*>(self)->bake(NavGeometry2D::fromC(*geometry), BakeSettings2D::fromC(*settings)).getObject();
        });
        // clang-format on
    }

    static HaylenResult decodeEntry(void* self, HaylenBytes bytes, HaylenString file, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<Backend2DProvider*>(self)->decode(haylen::core::ContractValues::fromC(bytes), haylen::core::ContractValues::fromC(file)).getObject(); });
    }

    // The table of every class holds the same required functions, by which the provider knows its own objects.
    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {
        return object.table != nullptr && static_cast<const HaylenNavigation2DBackend2DTable*>(object.table)->getName == &Backend2DProvider::getNameEntry;
    }

    template <typename Implementation> [[nodiscard]] static constexpr HaylenNavigation2DBackend2DTable makeTable() noexcept {
        HaylenNavigation2DBackend2DTable made{.getName = &Backend2DProvider::getNameEntry, .getCapabilities = &Backend2DProvider::getCapabilitiesEntry, .bake = &Backend2DProvider::bakeEntry, .decode = &Backend2DProvider::decodeEntry};
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getCapabilities), decltype(&Backend2DProvider::getCapabilities)>; }) {
            made.getCapabilities = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::decode), decltype(&Backend2DProvider::decode)>; }) {
            made.decode = nullptr;
        }
        return made;
    }

    template <typename Implementation> [[nodiscard]] static const HaylenNavigation2DBackend2DTable& getTable() noexcept {
        static constexpr HaylenNavigation2DBackend2DTable made = makeTable<Implementation>();
        return made;
    }

    const HaylenNavigation2DBackend2DTable* table;
};

} // namespace haylen::navigation2d
