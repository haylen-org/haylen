// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `fa071d4aaf1c0a6400dfe8045198cbf7f9bc3157286c09609c1d4370da4d9194`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/Shapes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Shapes3D`, whose object fills the table of the contract with the functions of the class.
class Shapes3DProvider {
  public:
    virtual ~Shapes3DProvider() = default;

    Shapes3DProvider(const Shapes3DProvider&) = delete;
    Shapes3DProvider& operator=(const Shapes3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Shapes3DClient getClient() noexcept {
        return Shapes3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Shapes3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Shapes3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Shapes3DClient getInner() const noexcept {
        return Shapes3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Backend3DClient::ShapeSettings& options) = 0;
    [[nodiscard]] virtual Shape3DClient lend(HaylenHandle shape) = 0;
    virtual void release(HaylenHandle shape) = 0;

  protected:
    Shapes3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenPhysics3DBackend3DShapeSettings* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Shapes3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_SETTINGS_TYPE, "haylen.physics3d.Backend3D.ShapeSettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Shapes3DProvider*>(self)->getKnownChains(), Shapes3DClient::kName, "create");
            for (const HaylenPhysics3DShapeChild3D& item : std::span(options->children, options->childrenCount)) {
                haylen::core::ContractArguments::require(item.shape, Shapes3DClient::kName, "create", "options.children.shape");
            }
            *result = static_cast<Shapes3DProvider*>(self)->create(owner, Backend3DClient::ShapeSettings::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult lendEntry(void* self, HaylenHandle shape, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Shapes3DClient::kName, "lend", {}}, [&] { *result = static_cast<Shapes3DProvider*>(self)->lend(shape).getObject(); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle shape, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Shapes3DClient::kName, "release", {}}, [&] { static_cast<Shapes3DProvider*>(self)->release(shape); });
    }

    [[nodiscard]] static const HaylenPhysics3DShapes3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DShapes3DTable table{.create = &Shapes3DProvider::createEntry, .lend = &Shapes3DProvider::lendEntry, .release = &Shapes3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics3d
