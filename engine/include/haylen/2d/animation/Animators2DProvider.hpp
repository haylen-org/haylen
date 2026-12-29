// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `bd29b7339169f9d92140ce0eb2ce1ef39e0ec32a8655b52fc157bc8e7504cf31`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/animation/Animators2DClient.hpp"
#include "haylen/animation/AnimatorLayer.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.Animators2D`, whose object fills the table of the contract with the functions of the class.
class Animators2DProvider {
  public:
    virtual ~Animators2DProvider() = default;

    Animators2DProvider(const Animators2DProvider&) = delete;
    Animators2DProvider& operator=(const Animators2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Animators2DClient getClient() noexcept {
        return Animators2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Animators2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Animators2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Animators2DClient getInner() const noexcept {
        return Animators2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setSkeleton(std::uint64_t tree, std::uint64_t node, HaylenHandle skeleton) = 0;
    virtual void fadeSpeed(std::uint64_t tree, std::uint64_t node, float speed, float seconds) = 0;
    virtual void addLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::animation::AnimatorLayer& layer) = 0;
    virtual void removeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void fadeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) = 0;
    [[nodiscard]] virtual float getLayerWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void setBlend(std::uint64_t tree, std::uint64_t node, std::string_view blendNode, std::span<const HaylenString> layers) = 0;
    virtual void setBlendParameter(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 parameter) = 0;
    virtual void addModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const Animators2DClient::ModifierOptions& options) = 0;
    virtual void removeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void fadeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) = 0;
    [[nodiscard]] virtual float getModifierWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) = 0;
    virtual void readPose(std::uint64_t tree, std::uint64_t node, Animators2DClient::PoseSpace space, varn_dataview* values) = 0;
    [[nodiscard]] virtual HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, std::string_view layer, HaylenOwner owner) = 0;
    [[nodiscard]] virtual haylen::core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) = 0;

  protected:
    Animators2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult setSkeletonEntry(void* self, uint64_t tree, uint64_t node, HaylenHandle skeleton, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "setSkeleton", {}}, [&] { static_cast<Animators2DProvider*>(self)->setSkeleton(tree, node, skeleton); });
    }

    static HaylenResult fadeSpeedEntry(void* self, uint64_t tree, uint64_t node, float speed, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "fadeSpeed", {}}, [&] { static_cast<Animators2DProvider*>(self)->fadeSpeed(tree, node, speed, seconds); });
    }

    static HaylenResult addLayerEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, const HaylenAnimationAnimatorLayer* layer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "addLayer", {{layer == nullptr ? nullptr : &layer->header, HAYLEN_ANIMATION_ANIMATOR_LAYER_TYPE, "haylen.animation.AnimatorLayer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(layer->header.next, static_cast<Animators2DProvider*>(self)->getKnownChains(), Animators2DClient::kName, "addLayer");
            static_cast<Animators2DProvider*>(self)->addLayer(tree, node, haylen::core::ContractValues::fromC(name), haylen::animation::AnimatorLayer::fromC(*layer));
        });
        // clang-format on
    }

    static HaylenResult removeLayerEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "removeLayer", {}}, [&] { static_cast<Animators2DProvider*>(self)->removeLayer(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult fadeLayerEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "fadeLayer", {}}, [&] { static_cast<Animators2DProvider*>(self)->fadeLayer(tree, node, haylen::core::ContractValues::fromC(name), weight, seconds); });
    }

    static HaylenResult getLayerWeightEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "getLayerWeight", {}}, [&] { *result = static_cast<Animators2DProvider*>(self)->getLayerWeight(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult setBlendEntry(void* self, uint64_t tree, uint64_t node, HaylenString blendNode, const HaylenString* layers, size_t layersCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "setBlend", {}}, [&] { static_cast<Animators2DProvider*>(self)->setBlend(tree, node, haylen::core::ContractValues::fromC(blendNode), layersCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(layers, layersCount)); });
    }

    static HaylenResult setBlendParameterEntry(void* self, uint64_t tree, uint64_t node, HaylenVec2 parameter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "setBlendParameter", {}}, [&] { static_cast<Animators2DProvider*>(self)->setBlendParameter(tree, node, haylen::core::ContractValues::fromC(parameter)); });
    }

    static HaylenResult addModifierEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenVariant description, const HaylenAnimation2DAnimators2DModifierOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "addModifier", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION2D_ANIMATORS2D_MODIFIER_OPTIONS_TYPE, "haylen.animation2d.Animators2D.ModifierOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Animators2DProvider*>(self)->getKnownChains(), Animators2DClient::kName, "addModifier");
            static_cast<Animators2DProvider*>(self)->addModifier(tree, node, haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(description), Animators2DClient::ModifierOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeModifierEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "removeModifier", {}}, [&] { static_cast<Animators2DProvider*>(self)->removeModifier(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult fadeModifierEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "fadeModifier", {}}, [&] { static_cast<Animators2DProvider*>(self)->fadeModifier(tree, node, haylen::core::ContractValues::fromC(name), weight, seconds); });
    }

    static HaylenResult getModifierWeightEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "getModifierWeight", {}}, [&] { *result = static_cast<Animators2DProvider*>(self)->getModifierWeight(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult getBonesEntry(void* self, uint64_t tree, uint64_t node, HaylenSink bones, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "getBones", {}}, [&] { static_cast<Animators2DProvider*>(self)->getBones(tree, node, bones); });
    }

    static HaylenResult readPoseEntry(void* self, uint64_t tree, uint64_t node, uint32_t space, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "readPose", {}}, [&] { static_cast<Animators2DProvider*>(self)->readPose(tree, node, static_cast<Animators2DClient::PoseSpace>(space), values); });
    }

    static HaylenResult makeStateGraphPlayerEntry(void* self, uint64_t tree, uint64_t node, HaylenHandle graph, HaylenString layer, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "makeStateGraphPlayer", {}}, [&] { *result = static_cast<Animators2DProvider*>(self)->makeStateGraphPlayer(tree, node, graph, haylen::core::ContractValues::fromC(layer), owner); });
    }

    static HaylenResult makeSnapshotPartEntry(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators2DClient::kName, "makeSnapshotPart", {}}, [&] { *result = static_cast<Animators2DProvider*>(self)->makeSnapshotPart(tree, node, owner).getObject(); });
    }

    [[nodiscard]] static const HaylenAnimation2DAnimators2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DAnimators2DTable table{.setSkeleton = &Animators2DProvider::setSkeletonEntry, .fadeSpeed = &Animators2DProvider::fadeSpeedEntry, .addLayer = &Animators2DProvider::addLayerEntry, .removeLayer = &Animators2DProvider::removeLayerEntry, .fadeLayer = &Animators2DProvider::fadeLayerEntry, .getLayerWeight = &Animators2DProvider::getLayerWeightEntry, .setBlend = &Animators2DProvider::setBlendEntry, .setBlendParameter = &Animators2DProvider::setBlendParameterEntry, .addModifier = &Animators2DProvider::addModifierEntry, .removeModifier = &Animators2DProvider::removeModifierEntry, .fadeModifier = &Animators2DProvider::fadeModifierEntry, .getModifierWeight = &Animators2DProvider::getModifierWeightEntry, .getBones = &Animators2DProvider::getBonesEntry, .readPose = &Animators2DProvider::readPoseEntry, .makeStateGraphPlayer = &Animators2DProvider::makeStateGraphPlayerEntry, .makeSnapshotPart = &Animators2DProvider::makeSnapshotPartEntry};
        return table;
    }
};

} // namespace haylen::animation2d
