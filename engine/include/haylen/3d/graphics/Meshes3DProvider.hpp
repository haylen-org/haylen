// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `12298af71bf0b2bba1353530adbbf85901cb8aea2d29e1be712cb9abddc81f16`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/IndexType.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Meshes3D`, whose object fills the table of the contract with the functions of the class.
class Meshes3DProvider {
  public:
    virtual ~Meshes3DProvider() = default;

    Meshes3DProvider(const Meshes3DProvider&) = delete;
    Meshes3DProvider& operator=(const Meshes3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Meshes3DClient getClient() noexcept {
        return Meshes3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Meshes3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Meshes3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Meshes3DClient getInner() const noexcept {
        return Meshes3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Meshes3DClient::Options& options) = 0;
    virtual void updateVertices(HaylenHandle mesh, std::uint32_t firstVertex, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes) = 0;
    virtual void updateIndices(HaylenHandle mesh, std::uint32_t firstIndex, haylen::gpu::IndexType indexType, std::span<const std::byte> indices) = 0;
    virtual void setDrawRange(HaylenHandle mesh, std::uint32_t firstIndex, std::uint32_t indexCount) = 0;
    virtual void clearDrawRange(HaylenHandle mesh) = 0;
    virtual void setBounds(HaylenHandle mesh, haylen::math::Box3D bounds) = 0;
    [[nodiscard]] virtual Meshes3DClient::Description describe(HaylenHandle mesh) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle mesh) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle mesh) = 0;
    virtual void merge(std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const Meshes3DClient::MergeOptions& options, HaylenOwner owner, HaylenCallback merged) = 0;

  protected:
    Meshes3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics3DMeshes3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_MESHES3D_OPTIONS_TYPE, "haylen.graphics3d.Meshes3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Meshes3DProvider*>(self)->getKnownChains(), Meshes3DClient::kName, "create");
            *result = static_cast<Meshes3DProvider*>(self)->create(owner, Meshes3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult updateVerticesEntry(void* self, HaylenHandle mesh, uint32_t firstVertex, uint32_t vertexCount, const HaylenGraphics3DMeshes3DAttribute* attributes, size_t attributesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "updateVertices", {}}, [&] { static_cast<Meshes3DProvider*>(self)->updateVertices(mesh, firstVertex, vertexCount, attributesCount == 0 ? std::span<const HaylenGraphics3DMeshes3DAttribute>() : std::span<const HaylenGraphics3DMeshes3DAttribute>(attributes, attributesCount)); });
    }

    static HaylenResult updateIndicesEntry(void* self, HaylenHandle mesh, uint32_t firstIndex, uint32_t indexType, HaylenBytes indices, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "updateIndices", {}}, [&] { static_cast<Meshes3DProvider*>(self)->updateIndices(mesh, firstIndex, static_cast<haylen::gpu::IndexType>(indexType), haylen::core::ContractValues::fromC(indices)); });
    }

    static HaylenResult setDrawRangeEntry(void* self, HaylenHandle mesh, uint32_t firstIndex, uint32_t indexCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "setDrawRange", {}}, [&] { static_cast<Meshes3DProvider*>(self)->setDrawRange(mesh, firstIndex, indexCount); });
    }

    static HaylenResult clearDrawRangeEntry(void* self, HaylenHandle mesh, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "clearDrawRange", {}}, [&] { static_cast<Meshes3DProvider*>(self)->clearDrawRange(mesh); });
    }

    static HaylenResult setBoundsEntry(void* self, HaylenHandle mesh, HaylenBox3D bounds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "setBounds", {}}, [&] { static_cast<Meshes3DProvider*>(self)->setBounds(mesh, haylen::core::ContractValues::fromC(bounds)); });
    }

    static HaylenResult describeEntry(void* self, HaylenHandle mesh, HaylenGraphics3DMeshes3DDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "describe", {}}, [&] { *result = Meshes3DClient::Description::toC(static_cast<Meshes3DProvider*>(self)->describe(mesh)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle mesh, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Meshes3DProvider*>(self)->getInstance(mesh); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Meshes3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle mesh, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "release", {}}, [&] { static_cast<Meshes3DProvider*>(self)->release(mesh); });
    }

    static HaylenResult mergeEntry(void* self, const HaylenGraphics3DMeshes3DMergePart* parts, size_t partsCount, const HaylenGraphics3DMeshes3DMergeOptions* options, HaylenOwner owner, HaylenCallback merged, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Meshes3DClient::kName, "merge", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_MESHES3D_MERGE_OPTIONS_TYPE, "haylen.graphics3d.Meshes3D.MergeOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_GRAPHICS3D_MESHES3D_MERGE_OPTIONS_TYPE) {
                static_cast<Meshes3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(merged);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Meshes3DProvider*>(self)->getKnownChains(), Meshes3DClient::kName, "merge");
            const auto optionsValue = Meshes3DClient::MergeOptions::fromC(*options);
            handed.pass();
            static_cast<Meshes3DProvider*>(self)->merge(partsCount == 0 ? std::span<const HaylenGraphics3DMeshes3DMergePart>() : std::span<const HaylenGraphics3DMeshes3DMergePart>(parts, partsCount), optionsValue, owner, merged);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphics3DMeshes3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DMeshes3DTable table{.create = &Meshes3DProvider::createEntry, .updateVertices = &Meshes3DProvider::updateVerticesEntry, .updateIndices = &Meshes3DProvider::updateIndicesEntry, .setDrawRange = &Meshes3DProvider::setDrawRangeEntry, .clearDrawRange = &Meshes3DProvider::clearDrawRangeEntry, .setBounds = &Meshes3DProvider::setBoundsEntry, .describe = &Meshes3DProvider::describeEntry, .getInstance = &Meshes3DProvider::getInstanceEntry, .fromInstance = &Meshes3DProvider::fromInstanceEntry, .release = &Meshes3DProvider::releaseEntry, .merge = &Meshes3DProvider::mergeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
