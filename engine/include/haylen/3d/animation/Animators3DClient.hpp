// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `cf0106e7647d1949bd0a5fdecded08241cfa19edf006310aa4fc576c00224a9a`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/animation/AnimatorLayer.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// The client of the service `haylen.animation3d.Animators3D`, which calls the table of its provider. The animators of the 3D nodes, the `animator3d` components that plugins add, change and remove through `haylen.nodes.Trees`, whose clip, time, speed, loop, pause and hold are properties of the component. This service reaches what is no property: the skeleton and the clips, the crossfades, the layers, the blend, the skeleton modifiers, the motion of the root bone, the pose and the events. An animator is named by its tree and its node. A node without an animator fails with `notFound`.
class Animators3DClient final {
  public:
    // The space of the transforms that a read of a pose gives.
    enum class PoseSpace : std::uint32_t {
        Local,
        Model,
    };

    // How an animator takes a skeleton modifier.
    struct ModifierOptions {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_ANIMATORS3D_MODIFIER_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Animators3D.ModifierOptions";

        float weight{};
        std::uint64_t targetNode{};
        Skeleton3DClient::Transform target{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DAnimators3DModifierOptions toC(const ModifierOptions& value) noexcept {
            HaylenAnimation3DAnimators3DModifierOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.weight = value.weight;
            result.targetNode = value.targetNode;
            result.target = Skeleton3DClient::Transform::toC(value.target);
            return result;
        }
        [[nodiscard]] static ModifierOptions fromC(const HaylenAnimation3DAnimators3DModifierOptions& value) noexcept {
            ModifierOptions result;
            result.weight = value.weight;
            result.targetNode = value.targetNode;
            result.target = Skeleton3DClient::Transform::fromC(value.target);
            result.next = value.header.next;
            return result;
        }
    };

    // How an animator crossfades into a clip.
    struct Crossfade {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_ANIMATORS3D_CROSSFADE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Animators3D.Crossfade";

        float seconds{};
        std::string_view curve{};
        bool sync{};
        bool setsTime{};
        float time{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DAnimators3DCrossfade toC(const Crossfade& value) noexcept {
            HaylenAnimation3DAnimators3DCrossfade result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.seconds = value.seconds;
            result.curve = haylen::core::ContractValues::toC(value.curve);
            result.sync = value.sync;
            result.setsTime = value.setsTime;
            result.time = value.time;
            return result;
        }
        [[nodiscard]] static Crossfade fromC(const HaylenAnimation3DAnimators3DCrossfade& value) noexcept {
            Crossfade result;
            result.seconds = value.seconds;
            result.curve = haylen::core::ContractValues::fromC(value.curve);
            result.sync = value.sync;
            result.setsTime = value.setsTime;
            result.time = value.time;
            result.next = value.header.next;
            return result;
        }
    };

    // What of the motion of the root bone leaves the pose.
    struct RootMotion {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_ANIMATORS3D_ROOT_MOTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Animators3D.RootMotion";

        std::string_view bone{};
        bool vertical{};
        bool rotation{};
        bool moveNode{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DAnimators3DRootMotion toC(const RootMotion& value) noexcept {
            HaylenAnimation3DAnimators3DRootMotion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bone = haylen::core::ContractValues::toC(value.bone);
            result.vertical = value.vertical;
            result.rotation = value.rotation;
            result.moveNode = value.moveNode;
            return result;
        }
        [[nodiscard]] static RootMotion fromC(const HaylenAnimation3DAnimators3DRootMotion& value) noexcept {
            RootMotion result;
            result.bone = haylen::core::ContractValues::fromC(value.bone);
            result.vertical = value.vertical;
            result.rotation = value.rotation;
            result.moveNode = value.moveNode;
            result.next = value.header.next;
            return result;
        }
    };

    // The motion of the root bone in the last update.
    struct RootDelta {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_ANIMATORS3D_ROOT_DELTA_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Animators3D.RootDelta";

        haylen::math::Vec3 position{};
        float turn{};
        float seconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DAnimators3DRootDelta toC(const RootDelta& value) noexcept {
            HaylenAnimation3DAnimators3DRootDelta result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.turn = value.turn;
            result.seconds = value.seconds;
            return result;
        }
        [[nodiscard]] static RootDelta fromC(const HaylenAnimation3DAnimators3DRootDelta& value) noexcept {
            RootDelta result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.turn = value.turn;
            result.seconds = value.seconds;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.Animators3D";

    Animators3DClient() = default;
    explicit Animators3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DAnimators3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setSkeleton(std::uint64_t tree, std::uint64_t node, HaylenHandle skeleton) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSkeleton(self, tree, node, skeleton, failure.getError());
        failure.check(code, kName, "setSkeleton");
    }

    void addClip(std::uint64_t tree, std::uint64_t node, HaylenHandle clip) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addClip(self, tree, node, clip, failure.getError());
        failure.check(code, kName, "addClip");
    }

    void removeClip(std::uint64_t tree, std::uint64_t node, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeClip(self, tree, node, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "removeClip");
    }

    void crossfade(std::uint64_t tree, std::uint64_t node, std::string_view clip, const Animators3DClient::Crossfade& options) const {
        const HaylenAnimation3DAnimators3DCrossfade optionsValue = Animators3DClient::Crossfade::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->crossfade(self, tree, node, haylen::core::ContractValues::toC(clip), &optionsValue, failure.getError());
        failure.check(code, kName, "crossfade");
    }

    void addLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::animation::AnimatorLayer& layer) const {
        const HaylenAnimationAnimatorLayer layerValue = haylen::animation::AnimatorLayer::toC(layer);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addLayer(self, tree, node, haylen::core::ContractValues::toC(name), &layerValue, failure.getError());
        failure.check(code, kName, "addLayer");
    }

    void removeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeLayer(self, tree, node, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "removeLayer");
    }

    void fadeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fadeLayer(self, tree, node, haylen::core::ContractValues::toC(name), weight, seconds, failure.getError());
        failure.check(code, kName, "fadeLayer");
    }

    [[nodiscard]] float getLayerWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLayerWeight(self, tree, node, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getLayerWeight");
        return result;
    }

    void fadeSpeed(std::uint64_t tree, std::uint64_t node, float speed, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fadeSpeed(self, tree, node, speed, seconds, failure.getError());
        failure.check(code, kName, "fadeSpeed");
    }

    void setBlend(std::uint64_t tree, std::uint64_t node, std::string_view blendNode, std::span<const HaylenString> layers) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBlend(self, tree, node, haylen::core::ContractValues::toC(blendNode), layers.data(), layers.size(), failure.getError());
        failure.check(code, kName, "setBlend");
    }

    void setBlendParameter(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 parameter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBlendParameter(self, tree, node, haylen::core::ContractValues::toC(parameter), failure.getError());
        failure.check(code, kName, "setBlendParameter");
    }

    void addModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const Animators3DClient::ModifierOptions& options) const {
        const HaylenAnimation3DAnimators3DModifierOptions optionsValue = Animators3DClient::ModifierOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addModifier(self, tree, node, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(description), &optionsValue, failure.getError());
        failure.check(code, kName, "addModifier");
    }

    void removeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeModifier(self, tree, node, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "removeModifier");
    }

    void fadeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fadeModifier(self, tree, node, haylen::core::ContractValues::toC(name), weight, seconds, failure.getError());
        failure.check(code, kName, "fadeModifier");
    }

    [[nodiscard]] float getModifierWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getModifierWeight(self, tree, node, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getModifierWeight");
        return result;
    }

    void setRootMotion(std::uint64_t tree, std::uint64_t node, const Animators3DClient::RootMotion& motion) const {
        const HaylenAnimation3DAnimators3DRootMotion motionValue = Animators3DClient::RootMotion::toC(motion);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setRootMotion(self, tree, node, &motionValue, failure.getError());
        failure.check(code, kName, "setRootMotion");
    }

    [[nodiscard]] Animators3DClient::RootDelta getRootDelta(std::uint64_t tree, std::uint64_t node) const {
        HaylenAnimation3DAnimators3DRootDelta result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRootDelta(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "getRootDelta");
        return Animators3DClient::RootDelta::fromC(result);
    }

    void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBones(self, tree, node, bones, failure.getError());
        failure.check(code, kName, "getBones");
    }

    void readPose(std::uint64_t tree, std::uint64_t node, Animators3DClient::PoseSpace space, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPose(self, tree, node, static_cast<std::uint32_t>(space), values, failure.getError());
        failure.check(code, kName, "readPose");
    }

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeStateGraphPlayer(self, tree, node, graph, owner, &result, failure.getError());
        failure.check(code, kName, "makeStateGraphPlayer");
        return result;
    }

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeSnapshotPart(self, tree, node, owner, &result, failure.getError());
        failure.check(code, kName, "makeSnapshotPart");
        failure.requireWhole<haylen::core::SnapshotPartClient>(result, kName, "makeSnapshotPart");
        return haylen::core::SnapshotPartClient(result);
    }

  private:
    const HaylenAnimation3DAnimators3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d

namespace haylen::core {

template <> struct EnumNames<haylen::animation3d::Animators3DClient::PoseSpace> : EnumTable<haylen::animation3d::Animators3DClient::PoseSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"local", Value::Local}, {"model", Value::Model}}};
};

} // namespace haylen::core
