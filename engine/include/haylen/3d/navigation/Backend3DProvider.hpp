// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `c5f3c4b09a2b470acdc1808c590846a547f4364d9946d000c6153c2ab5b5c85f`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

#include "haylen/3d/navigation/Backend3DClient.hpp"
#include "haylen/3d/navigation/BakeSettings3D.hpp"
#include "haylen/3d/navigation/NavGeometry3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation3d {

// The base of an implementation of `haylen.navigation3d.Backend3D`, whose object fills the table of the contract with the functions of the class.
class Backend3DProvider {
  public:
    virtual ~Backend3DProvider() = default;

    Backend3DProvider(const Backend3DProvider&) = delete;
    Backend3DProvider& operator=(const Backend3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {table, this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Backend3DClient getClient() noexcept {
        return Backend3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Backend3DProvider* findProvider(HaylenObject object) noexcept {
        return isOwn(object) ? static_cast<Backend3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    [[nodiscard]] virtual NavigationCapabilities3D getCapabilities() noexcept {
        return {};
    }
    [[nodiscard]] virtual NavMesh3DClient bake(const NavGeometry3D& geometry, const BakeSettings3D& settings) = 0;
    [[nodiscard]] virtual NavMesh3DClient decode(std::span<const std::byte> /*bytes*/, std::string_view /*file*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend reads and writes no files of meshes.");
    }

  protected:
    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.
    template <typename Implementation> explicit Backend3DProvider(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {}

  private:
    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Backend3DProvider*>(self)->getName()); });
    }

    static void getCapabilitiesEntry(void* self, HaylenNavigation3DNavigationCapabilities3D* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = NavigationCapabilities3D::toC(static_cast<Backend3DProvider*>(self)->getCapabilities()); });
    }

    static HaylenResult bakeEntry(void* self, const HaylenNavigation3DNavGeometry3D* geometry, const HaylenNavigation3DBakeSettings3D* settings, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Backend3DClient::kName, "bake", {{geometry == nullptr ? nullptr : &geometry->header, HAYLEN_NAVIGATION3D_NAV_GEOMETRY3D_TYPE, "haylen.navigation3d.NavGeometry3D"}, {settings == nullptr ? nullptr : &settings->header, HAYLEN_NAVIGATION3D_BAKE_SETTINGS3D_TYPE, "haylen.navigation3d.BakeSettings3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(geometry->header.next, static_cast<Backend3DProvider*>(self)->getKnownChains(), Backend3DClient::kName, "bake");
            haylen::core::ContractChain::requireKnown(settings->header.next, static_cast<Backend3DProvider*>(self)->getKnownChains(), Backend3DClient::kName, "bake");
            *result = static_cast<Backend3DProvider*>(self)->bake(NavGeometry3D::fromC(*geometry), BakeSettings3D::fromC(*settings)).getObject();
        });
        // clang-format on
    }

    static HaylenResult decodeEntry(void* self, HaylenBytes bytes, HaylenString file, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<Backend3DProvider*>(self)->decode(haylen::core::ContractValues::fromC(bytes), haylen::core::ContractValues::fromC(file)).getObject(); });
    }

    // The table of every class holds the same required functions, by which the provider knows its own objects.
    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {
        return object.table != nullptr && static_cast<const HaylenNavigation3DBackend3DTable*>(object.table)->getName == &Backend3DProvider::getNameEntry;
    }

    template <typename Implementation> [[nodiscard]] static constexpr HaylenNavigation3DBackend3DTable makeTable() noexcept {
        HaylenNavigation3DBackend3DTable made{.getName = &Backend3DProvider::getNameEntry, .getCapabilities = &Backend3DProvider::getCapabilitiesEntry, .bake = &Backend3DProvider::bakeEntry, .decode = &Backend3DProvider::decodeEntry};
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getCapabilities), decltype(&Backend3DProvider::getCapabilities)>; }) {
            made.getCapabilities = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::decode), decltype(&Backend3DProvider::decode)>; }) {
            made.decode = nullptr;
        }
        return made;
    }

    template <typename Implementation> [[nodiscard]] static const HaylenNavigation3DBackend3DTable& getTable() noexcept {
        static constexpr HaylenNavigation3DBackend3DTable made = makeTable<Implementation>();
        return made;
    }

    const HaylenNavigation3DBackend3DTable* table;
};

} // namespace haylen::navigation3d
