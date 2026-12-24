// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `05aa3486e3fa89286decfd0bab2e0118ef28a17548a06e32a0212406da69b764`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Animators3DClient.hpp"
#include "haylen/animation/AnimatorEvent.hpp"
#include "haylen/animation/AnimatorLayer.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.Animators3D`, whose object fills the table of the contract with the functions of the class.
class Animators3DProvider {
  public:
    virtual ~Animators3DProvider() = default;

    Animators3DProvider(const Animators3DProvider&) = delete;
    Animators3DProvider& operator=(const Animators3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Animators3DClient getClient() noexcept {
        return Animators3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Animators3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Animators3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setSkeleton(std::uint64_t tree, std::uint64_t node, HaylenHandle skeleton) = 0;
    virtual void addClip(std::uint64_t tree, std::uint64_t node, HaylenHandle clip) = 0;
    virtual void removeClip(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void crossfade(std::uint64_t tree, std::uint64_t node, std::string_view clip, const Animators3DClient::Crossfade& options) = 0;
    virtual void addLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::animation::AnimatorLayer& layer) = 0;
    virtual void removeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void fadeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) = 0;
    [[nodiscard]] virtual float getLayerWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void fadeSpeed(std::uint64_t tree, std::uint64_t node, float speed, float seconds) = 0;
    virtual void setBlend(std::uint64_t tree, std::uint64_t node, std::string_view blendNode, std::span<const HaylenString> layers) = 0;
    virtual void setBlendParameter(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 parameter) = 0;
    virtual void addModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const Animators3DClient::ModifierOptions& options) = 0;
    virtual void removeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void fadeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) = 0;
    [[nodiscard]] virtual float getModifierWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) = 0;
    virtual void setRootMotion(std::uint64_t tree, std::uint64_t node, const Animators3DClient::RootMotion& motion) = 0;
    [[nodiscard]] virtual Animators3DClient::RootDelta getRootDelta(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) = 0;
    virtual void readPose(std::uint64_t tree, std::uint64_t node, Animators3DClient::PoseSpace space, varn_dataview* values) = 0;
    virtual void listen(std::uint64_t tree, std::uint64_t node, haylen::animation::AnimatorEvent event, HaylenCallback heard, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, HaylenOwner owner) = 0;
    [[nodiscard]] virtual haylen::core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) = 0;

  protected:
    Animators3DProvider() = default;

  private:
    static HaylenResult setSkeletonEntry(void* self, uint64_t tree, uint64_t node, HaylenHandle skeleton, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "setSkeleton", {}}, [&] { static_cast<Animators3DProvider*>(self)->setSkeleton(tree, node, skeleton); });
    }

    static HaylenResult addClipEntry(void* self, uint64_t tree, uint64_t node, HaylenHandle clip, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "addClip", {}}, [&] { static_cast<Animators3DProvider*>(self)->addClip(tree, node, clip); });
    }

    static HaylenResult removeClipEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "removeClip", {}}, [&] { static_cast<Animators3DProvider*>(self)->removeClip(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult crossfadeEntry(void* self, uint64_t tree, uint64_t node, HaylenString clip, const HaylenAnimation3DAnimators3DCrossfade* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "crossfade", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_ANIMATORS3D_CROSSFADE_TYPE, "haylen.animation3d.Animators3D.Crossfade"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Animators3DProvider*>(self)->getKnownChains(), Animators3DClient::kName, "crossfade");
            static_cast<Animators3DProvider*>(self)->crossfade(tree, node, haylen::core::ContractValues::fromC(clip), Animators3DClient::Crossfade::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult addLayerEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, const HaylenAnimationAnimatorLayer* layer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "addLayer", {{layer == nullptr ? nullptr : &layer->header, HAYLEN_ANIMATION_ANIMATOR_LAYER_TYPE, "haylen.animation.AnimatorLayer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(layer->header.next, static_cast<Animators3DProvider*>(self)->getKnownChains(), Animators3DClient::kName, "addLayer");
            static_cast<Animators3DProvider*>(self)->addLayer(tree, node, haylen::core::ContractValues::fromC(name), haylen::animation::AnimatorLayer::fromC(*layer));
        });
        // clang-format on
    }

    static HaylenResult removeLayerEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "removeLayer", {}}, [&] { static_cast<Animators3DProvider*>(self)->removeLayer(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult fadeLayerEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "fadeLayer", {}}, [&] { static_cast<Animators3DProvider*>(self)->fadeLayer(tree, node, haylen::core::ContractValues::fromC(name), weight, seconds); });
    }

    static HaylenResult getLayerWeightEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "getLayerWeight", {}}, [&] { *result = static_cast<Animators3DProvider*>(self)->getLayerWeight(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult fadeSpeedEntry(void* self, uint64_t tree, uint64_t node, float speed, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "fadeSpeed", {}}, [&] { static_cast<Animators3DProvider*>(self)->fadeSpeed(tree, node, speed, seconds); });
    }

    static HaylenResult setBlendEntry(void* self, uint64_t tree, uint64_t node, HaylenString blendNode, const HaylenString* layers, size_t layersCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "setBlend", {}}, [&] { static_cast<Animators3DProvider*>(self)->setBlend(tree, node, haylen::core::ContractValues::fromC(blendNode), layersCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(layers, layersCount)); });
    }

    static HaylenResult setBlendParameterEntry(void* self, uint64_t tree, uint64_t node, HaylenVec2 parameter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "setBlendParameter", {}}, [&] { static_cast<Animators3DProvider*>(self)->setBlendParameter(tree, node, haylen::core::ContractValues::fromC(parameter)); });
    }

    static HaylenResult addModifierEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenVariant description, const HaylenAnimation3DAnimators3DModifierOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "addModifier", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_ANIMATORS3D_MODIFIER_OPTIONS_TYPE, "haylen.animation3d.Animators3D.ModifierOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Animators3DProvider*>(self)->getKnownChains(), Animators3DClient::kName, "addModifier");
            static_cast<Animators3DProvider*>(self)->addModifier(tree, node, haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(description), Animators3DClient::ModifierOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeModifierEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "removeModifier", {}}, [&] { static_cast<Animators3DProvider*>(self)->removeModifier(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult fadeModifierEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float weight, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "fadeModifier", {}}, [&] { static_cast<Animators3DProvider*>(self)->fadeModifier(tree, node, haylen::core::ContractValues::fromC(name), weight, seconds); });
    }

    static HaylenResult getModifierWeightEntry(void* self, uint64_t tree, uint64_t node, HaylenString name, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "getModifierWeight", {}}, [&] { *result = static_cast<Animators3DProvider*>(self)->getModifierWeight(tree, node, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult setRootMotionEntry(void* self, uint64_t tree, uint64_t node, const HaylenAnimation3DAnimators3DRootMotion* motion, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "setRootMotion", {{motion == nullptr ? nullptr : &motion->header, HAYLEN_ANIMATION3D_ANIMATORS3D_ROOT_MOTION_TYPE, "haylen.animation3d.Animators3D.RootMotion"}}}, [&] {
            haylen::core::ContractChain::requireKnown(motion->header.next, static_cast<Animators3DProvider*>(self)->getKnownChains(), Animators3DClient::kName, "setRootMotion");
            static_cast<Animators3DProvider*>(self)->setRootMotion(tree, node, Animators3DClient::RootMotion::fromC(*motion));
        });
        // clang-format on
    }

    static HaylenResult getRootDeltaEntry(void* self, uint64_t tree, uint64_t node, HaylenAnimation3DAnimators3DRootDelta* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "getRootDelta", {}}, [&] { *result = Animators3DClient::RootDelta::toC(static_cast<Animators3DProvider*>(self)->getRootDelta(tree, node)); });
    }

    static HaylenResult getBonesEntry(void* self, uint64_t tree, uint64_t node, HaylenSink bones, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "getBones", {}}, [&] { static_cast<Animators3DProvider*>(self)->getBones(tree, node, bones); });
    }

    static HaylenResult readPoseEntry(void* self, uint64_t tree, uint64_t node, uint32_t space, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "readPose", {}}, [&] { static_cast<Animators3DProvider*>(self)->readPose(tree, node, static_cast<Animators3DClient::PoseSpace>(space), values); });
    }

    static HaylenResult listenEntry(void* self, uint64_t tree, uint64_t node, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "listen", {}}, [&] { static_cast<Animators3DProvider*>(self)->listen(tree, node, static_cast<haylen::animation::AnimatorEvent>(event), heard, owner); });
    }

    static HaylenResult makeStateGraphPlayerEntry(void* self, uint64_t tree, uint64_t node, HaylenHandle graph, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "makeStateGraphPlayer", {}}, [&] { *result = static_cast<Animators3DProvider*>(self)->makeStateGraphPlayer(tree, node, graph, owner); });
    }

    static HaylenResult makeSnapshotPartEntry(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Animators3DClient::kName, "makeSnapshotPart", {}}, [&] { *result = static_cast<Animators3DProvider*>(self)->makeSnapshotPart(tree, node, owner).getObject(); });
    }

    [[nodiscard]] static const HaylenAnimation3DAnimators3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DAnimators3DTable table{.setSkeleton = &Animators3DProvider::setSkeletonEntry, .addClip = &Animators3DProvider::addClipEntry, .removeClip = &Animators3DProvider::removeClipEntry, .crossfade = &Animators3DProvider::crossfadeEntry, .addLayer = &Animators3DProvider::addLayerEntry, .removeLayer = &Animators3DProvider::removeLayerEntry, .fadeLayer = &Animators3DProvider::fadeLayerEntry, .getLayerWeight = &Animators3DProvider::getLayerWeightEntry, .fadeSpeed = &Animators3DProvider::fadeSpeedEntry, .setBlend = &Animators3DProvider::setBlendEntry, .setBlendParameter = &Animators3DProvider::setBlendParameterEntry, .addModifier = &Animators3DProvider::addModifierEntry, .removeModifier = &Animators3DProvider::removeModifierEntry, .fadeModifier = &Animators3DProvider::fadeModifierEntry, .getModifierWeight = &Animators3DProvider::getModifierWeightEntry, .setRootMotion = &Animators3DProvider::setRootMotionEntry, .getRootDelta = &Animators3DProvider::getRootDeltaEntry, .getBones = &Animators3DProvider::getBonesEntry, .readPose = &Animators3DProvider::readPoseEntry, .listen = &Animators3DProvider::listenEntry, .makeStateGraphPlayer = &Animators3DProvider::makeStateGraphPlayerEntry, .makeSnapshotPart = &Animators3DProvider::makeSnapshotPartEntry};
        return table;
    }
};

} // namespace haylen::animation3d
