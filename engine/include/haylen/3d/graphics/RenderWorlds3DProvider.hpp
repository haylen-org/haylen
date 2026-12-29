// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `1f8351e47dedd8d84978c92bc874743071023b3ebd7b04fb9325a6a949633096`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/RenderWorlds3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.RenderWorlds3D`, whose object fills the table of the contract with the functions of the class.
class RenderWorlds3DProvider {
  public:
    virtual ~RenderWorlds3DProvider() = default;

    RenderWorlds3DProvider(const RenderWorlds3DProvider&) = delete;
    RenderWorlds3DProvider& operator=(const RenderWorlds3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RenderWorlds3DClient getClient() noexcept {
        return RenderWorlds3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RenderWorlds3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RenderWorlds3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] RenderWorlds3DClient getInner() const noexcept {
        return RenderWorlds3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const RenderWorlds3DClient::WorldOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle getOfTree(std::uint64_t tree, HaylenOwner owner) = 0;
    [[nodiscard]] virtual RenderWorlds3DClient::Options getDefaults() noexcept = 0;
    [[nodiscard]] virtual RenderWorlds3DClient::Light getDefaultLight() noexcept = 0;
    virtual HaylenHandle addMesh(HaylenHandle world, HaylenHandle mesh, const haylen::math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) = 0;
    virtual HaylenHandle addModel(HaylenHandle world, HaylenHandle model, const haylen::math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) = 0;
    virtual void setOptions(HaylenHandle instance, const RenderWorlds3DClient::Options& options) = 0;
    virtual void setTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) = 0;
    virtual void writeTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) = 0;
    virtual void teleport(HaylenHandle instance, const haylen::math::Mat4& transform) = 0;
    virtual void show(HaylenHandle instance) = 0;
    virtual void hide(HaylenHandle instance) = 0;
    virtual void setMesh(HaylenHandle instance, HaylenHandle mesh) = 0;
    virtual void setPalette(HaylenHandle instance, varn_dataview* rows) = 0;
    virtual void setMorphWeights(HaylenHandle instance, std::span<const float> weights) = 0;
    virtual void setCopies(HaylenHandle instance, varn_dataview* matrices, const RenderWorlds3DClient::Copies& copies) = 0;
    virtual void clearCopies(HaylenHandle instance) = 0;
    virtual void remove(HaylenHandle instance) = 0;
    virtual HaylenHandle addLight(HaylenHandle world, const RenderWorlds3DClient::Light& light, HaylenOwner owner) = 0;
    virtual void setLight(HaylenHandle light, const RenderWorlds3DClient::Light& value) = 0;
    virtual void removeLight(HaylenHandle light) = 0;
    [[nodiscard]] virtual HaylenHandle holdLoading(HaylenHandle world, HaylenOwner owner) = 0;
    virtual void releaseLoading(HaylenHandle hold) = 0;
    [[nodiscard]] virtual RenderWorlds3DClient::LightSample sampleLightProbes(HaylenHandle world, haylen::math::Vec3 point, haylen::math::Vec3 normal, std::uint32_t layers, varn_dataview* harmonics) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle world) = 0;

  protected:
    RenderWorlds3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics3DRenderWorlds3DWorldOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_WORLD_OPTIONS_TYPE, "haylen.graphics3d.RenderWorlds3D.WorldOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RenderWorlds3DProvider*>(self)->getKnownChains(), RenderWorlds3DClient::kName, "create");
            *result = static_cast<RenderWorlds3DProvider*>(self)->create(owner, RenderWorlds3DClient::WorldOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getOfTreeEntry(void* self, uint64_t tree, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "getOfTree", {}}, [&] { *result = static_cast<RenderWorlds3DProvider*>(self)->getOfTree(tree, owner); });
    }

    static void getDefaultsEntry(void* self, HaylenGraphics3DRenderWorlds3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "getDefaults", {}}, [&]() noexcept { *result = RenderWorlds3DClient::Options::toC(static_cast<RenderWorlds3DProvider*>(self)->getDefaults()); });
    }

    static void getDefaultLightEntry(void* self, HaylenGraphics3DRenderWorlds3DLight* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "getDefaultLight", {}}, [&]() noexcept { *result = RenderWorlds3DClient::Light::toC(static_cast<RenderWorlds3DProvider*>(self)->getDefaultLight()); });
    }

    static HaylenResult addMeshEntry(void* self, HaylenHandle world, HaylenHandle mesh, HaylenMat4 transform, const HaylenGraphics3DRenderWorlds3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "addMesh", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_OPTIONS_TYPE, "haylen.graphics3d.RenderWorlds3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RenderWorlds3DProvider*>(self)->getKnownChains(), RenderWorlds3DClient::kName, "addMesh");
            *result = static_cast<RenderWorlds3DProvider*>(self)->addMesh(world, mesh, haylen::core::ContractValues::fromC(transform), RenderWorlds3DClient::Options::fromC(*options), owner);
        });
        // clang-format on
    }

    static HaylenResult addModelEntry(void* self, HaylenHandle world, HaylenHandle model, HaylenMat4 transform, const HaylenGraphics3DRenderWorlds3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "addModel", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_OPTIONS_TYPE, "haylen.graphics3d.RenderWorlds3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RenderWorlds3DProvider*>(self)->getKnownChains(), RenderWorlds3DClient::kName, "addModel");
            *result = static_cast<RenderWorlds3DProvider*>(self)->addModel(world, model, haylen::core::ContractValues::fromC(transform), RenderWorlds3DClient::Options::fromC(*options), owner);
        });
        // clang-format on
    }

    static HaylenResult setOptionsEntry(void* self, HaylenHandle instance, const HaylenGraphics3DRenderWorlds3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "setOptions", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_OPTIONS_TYPE, "haylen.graphics3d.RenderWorlds3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RenderWorlds3DProvider*>(self)->getKnownChains(), RenderWorlds3DClient::kName, "setOptions");
            static_cast<RenderWorlds3DProvider*>(self)->setOptions(instance, RenderWorlds3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult setTransformsEntry(void* self, const HaylenHandle* instances, size_t instancesCount, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "setTransforms", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->setTransforms(instancesCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(instances, instancesCount), values); });
    }

    static HaylenResult writeTransformsEntry(void* self, const HaylenHandle* instances, size_t instancesCount, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "writeTransforms", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->writeTransforms(instancesCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(instances, instancesCount), values); });
    }

    static HaylenResult teleportEntry(void* self, HaylenHandle instance, HaylenMat4 transform, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "teleport", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->teleport(instance, haylen::core::ContractValues::fromC(transform)); });
    }

    static HaylenResult showEntry(void* self, HaylenHandle instance, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "show", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->show(instance); });
    }

    static HaylenResult hideEntry(void* self, HaylenHandle instance, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "hide", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->hide(instance); });
    }

    static HaylenResult setMeshEntry(void* self, HaylenHandle instance, HaylenHandle mesh, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "setMesh", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->setMesh(instance, mesh); });
    }

    static HaylenResult setPaletteEntry(void* self, HaylenHandle instance, varn_dataview* rows, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "setPalette", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->setPalette(instance, rows); });
    }

    static HaylenResult setMorphWeightsEntry(void* self, HaylenHandle instance, const float* weights, size_t weightsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "setMorphWeights", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->setMorphWeights(instance, weightsCount == 0 ? std::span<const float>() : std::span<const float>(weights, weightsCount)); });
    }

    static HaylenResult setCopiesEntry(void* self, HaylenHandle instance, varn_dataview* matrices, const HaylenGraphics3DRenderWorlds3DCopies* copies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "setCopies", {{copies == nullptr ? nullptr : &copies->header, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_COPIES_TYPE, "haylen.graphics3d.RenderWorlds3D.Copies"}}}, [&] {
            haylen::core::ContractChain::requireKnown(copies->header.next, static_cast<RenderWorlds3DProvider*>(self)->getKnownChains(), RenderWorlds3DClient::kName, "setCopies");
            static_cast<RenderWorlds3DProvider*>(self)->setCopies(instance, matrices, RenderWorlds3DClient::Copies::fromC(*copies));
        });
        // clang-format on
    }

    static HaylenResult clearCopiesEntry(void* self, HaylenHandle instance, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "clearCopies", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->clearCopies(instance); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle instance, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "remove", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->remove(instance); });
    }

    static HaylenResult addLightEntry(void* self, HaylenHandle world, const HaylenGraphics3DRenderWorlds3DLight* light, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "addLight", {{light == nullptr ? nullptr : &light->header, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE, "haylen.graphics3d.RenderWorlds3D.Light"}}}, [&] {
            haylen::core::ContractChain::requireKnown(light->header.next, static_cast<RenderWorlds3DProvider*>(self)->getKnownChains(), RenderWorlds3DClient::kName, "addLight");
            *result = static_cast<RenderWorlds3DProvider*>(self)->addLight(world, RenderWorlds3DClient::Light::fromC(*light), owner);
        });
        // clang-format on
    }

    static HaylenResult setLightEntry(void* self, HaylenHandle light, const HaylenGraphics3DRenderWorlds3DLight* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "setLight", {{value == nullptr ? nullptr : &value->header, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE, "haylen.graphics3d.RenderWorlds3D.Light"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<RenderWorlds3DProvider*>(self)->getKnownChains(), RenderWorlds3DClient::kName, "setLight");
            static_cast<RenderWorlds3DProvider*>(self)->setLight(light, RenderWorlds3DClient::Light::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult removeLightEntry(void* self, HaylenHandle light, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "removeLight", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->removeLight(light); });
    }

    static HaylenResult holdLoadingEntry(void* self, HaylenHandle world, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "holdLoading", {}}, [&] { *result = static_cast<RenderWorlds3DProvider*>(self)->holdLoading(world, owner); });
    }

    static HaylenResult releaseLoadingEntry(void* self, HaylenHandle hold, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "releaseLoading", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->releaseLoading(hold); });
    }

    static HaylenResult sampleLightProbesEntry(void* self, HaylenHandle world, HaylenVec3 point, HaylenVec3 normal, uint32_t layers, varn_dataview* harmonics, HaylenGraphics3DRenderWorlds3DLightSample* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "sampleLightProbes", {}}, [&] { *result = RenderWorlds3DClient::LightSample::toC(static_cast<RenderWorlds3DProvider*>(self)->sampleLightProbes(world, haylen::core::ContractValues::fromC(point), haylen::core::ContractValues::fromC(normal), layers, harmonics)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<RenderWorlds3DProvider*>(self)->getInstance(world); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<RenderWorlds3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle world, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderWorlds3DClient::kName, "release", {}}, [&] { static_cast<RenderWorlds3DProvider*>(self)->release(world); });
    }

    [[nodiscard]] static const HaylenGraphics3DRenderWorlds3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DRenderWorlds3DTable table{.create = &RenderWorlds3DProvider::createEntry, .getOfTree = &RenderWorlds3DProvider::getOfTreeEntry, .getDefaults = &RenderWorlds3DProvider::getDefaultsEntry, .getDefaultLight = &RenderWorlds3DProvider::getDefaultLightEntry, .addMesh = &RenderWorlds3DProvider::addMeshEntry, .addModel = &RenderWorlds3DProvider::addModelEntry, .setOptions = &RenderWorlds3DProvider::setOptionsEntry, .setTransforms = &RenderWorlds3DProvider::setTransformsEntry, .writeTransforms = &RenderWorlds3DProvider::writeTransformsEntry, .teleport = &RenderWorlds3DProvider::teleportEntry, .show = &RenderWorlds3DProvider::showEntry, .hide = &RenderWorlds3DProvider::hideEntry, .setMesh = &RenderWorlds3DProvider::setMeshEntry, .setPalette = &RenderWorlds3DProvider::setPaletteEntry, .setMorphWeights = &RenderWorlds3DProvider::setMorphWeightsEntry, .setCopies = &RenderWorlds3DProvider::setCopiesEntry, .clearCopies = &RenderWorlds3DProvider::clearCopiesEntry, .remove = &RenderWorlds3DProvider::removeEntry, .addLight = &RenderWorlds3DProvider::addLightEntry, .setLight = &RenderWorlds3DProvider::setLightEntry, .removeLight = &RenderWorlds3DProvider::removeLightEntry, .holdLoading = &RenderWorlds3DProvider::holdLoadingEntry, .releaseLoading = &RenderWorlds3DProvider::releaseLoadingEntry, .sampleLightProbes = &RenderWorlds3DProvider::sampleLightProbesEntry, .getInstance = &RenderWorlds3DProvider::getInstanceEntry, .fromInstance = &RenderWorlds3DProvider::fromInstanceEntry, .release = &RenderWorlds3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
