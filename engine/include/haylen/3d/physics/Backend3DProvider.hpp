// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `a7a71f527ea191262c7f6b9c3fafa8b2c98dacd77d6fdb495c8ea2c7e323c6b9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/SoftBodyShape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Backend3D`, whose object fills the table of the contract with the functions of the class.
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
    [[nodiscard]] virtual PhysicsCapabilities3D getCapabilities() noexcept {
        return {};
    }
    [[nodiscard]] virtual Simulation3DClient createSimulation(const Simulation3DClient::Settings& options) = 0;
    [[nodiscard]] virtual Shape3DClient createShape(const Backend3DClient::ShapeSettings& options) = 0;
    [[nodiscard]] virtual SoftBodyShape3DClient createSoftBodyShape(const Backend3DClient::SoftBodyShapeSettings& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
    }

  protected:
    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.
    template <typename Implementation> explicit Backend3DProvider(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {}

  private:
    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Backend3DProvider*>(self)->getName()); });
    }

    static void getCapabilitiesEntry(void* self, HaylenPhysics3DPhysicsCapabilities3D* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = PhysicsCapabilities3D::toC(static_cast<Backend3DProvider*>(self)->getCapabilities()); });
    }

    static HaylenResult createSimulationEntry(void* self, const HaylenPhysics3DSimulation3DSettings* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Backend3DClient::kName, "createSimulation", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_SIMULATION3D_SETTINGS_TYPE, "haylen.physics3d.Simulation3D.Settings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Backend3DProvider*>(self)->getKnownChains(), Backend3DClient::kName, "createSimulation");
            *result = static_cast<Backend3DProvider*>(self)->createSimulation(Simulation3DClient::Settings::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult createShapeEntry(void* self, const HaylenPhysics3DBackend3DShapeSettings* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Backend3DClient::kName, "createShape", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_SETTINGS_TYPE, "haylen.physics3d.Backend3D.ShapeSettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Backend3DProvider*>(self)->getKnownChains(), Backend3DClient::kName, "createShape");
            for (const HaylenPhysics3DShapeChild3D& item : std::span(options->children, options->childrenCount)) {
                haylen::core::ContractArguments::require(item.shape, Backend3DClient::kName, "createShape", "options.children.shape");
            }
            *result = static_cast<Backend3DProvider*>(self)->createShape(Backend3DClient::ShapeSettings::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult createSoftBodyShapeEntry(void* self, const HaylenPhysics3DBackend3DSoftBodyShapeSettings* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Backend3DClient::kName, "createSoftBodyShape", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_BACKEND3D_SOFT_BODY_SHAPE_SETTINGS_TYPE, "haylen.physics3d.Backend3D.SoftBodyShapeSettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Backend3DProvider*>(self)->getKnownChains(), Backend3DClient::kName, "createSoftBodyShape");
            *result = static_cast<Backend3DProvider*>(self)->createSoftBodyShape(Backend3DClient::SoftBodyShapeSettings::fromC(*options)).getObject();
        });
        // clang-format on
    }

    // The table of every class holds the same required functions, by which the provider knows its own objects.
    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {
        return object.table != nullptr && static_cast<const HaylenPhysics3DBackend3DTable*>(object.table)->getName == &Backend3DProvider::getNameEntry;
    }

    template <typename Implementation> [[nodiscard]] static constexpr HaylenPhysics3DBackend3DTable makeTable() noexcept {
        HaylenPhysics3DBackend3DTable made{.getName = &Backend3DProvider::getNameEntry, .getCapabilities = &Backend3DProvider::getCapabilitiesEntry, .createSimulation = &Backend3DProvider::createSimulationEntry, .createShape = &Backend3DProvider::createShapeEntry, .createSoftBodyShape = &Backend3DProvider::createSoftBodyShapeEntry};
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getCapabilities), decltype(&Backend3DProvider::getCapabilities)>; }) {
            made.getCapabilities = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::createSoftBodyShape), decltype(&Backend3DProvider::createSoftBodyShape)>; }) {
            made.createSoftBodyShape = nullptr;
        }
        return made;
    }

    template <typename Implementation> [[nodiscard]] static const HaylenPhysics3DBackend3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DBackend3DTable made = makeTable<Implementation>();
        return made;
    }

    const HaylenPhysics3DBackend3DTable* table;
};

} // namespace haylen::physics3d
