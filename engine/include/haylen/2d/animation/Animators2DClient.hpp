// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `99e348b7aa082eec9450be86cbcbf81f30c676e5cfa3e8934912055c35cf46bd`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/animation/AnimatorLayer.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

// The client of the service `haylen.animation2d.Animators2D`, which calls the table of its provider. The animators of the 2D nodes, the `animator2d` components that plugins add, change and remove through `haylen.nodes.Trees`, whose clip, time, speed, loop, pause and hold are properties of the component. This service reaches what is no property: the layers, the blend, the skeleton modifiers, the pose and the events. An animator is named by its tree and its node. A node without an animator fails with `notFound`.
class Animators2DClient final {
  public:
    // The space of the transforms that a read of a pose gives.
    enum class PoseSpace : std::uint32_t {
        Local,
        Model,
    };

    // How an animator takes a skeleton modifier.
    struct ModifierOptions {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_ANIMATORS2D_MODIFIER_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.Animators2D.ModifierOptions";

        float weight{};
        std::uint64_t targetNode{};
        Skeleton2DClient::Transform target{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DAnimators2DModifierOptions toC(const ModifierOptions& value) noexcept {
            HaylenAnimation2DAnimators2DModifierOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.weight = value.weight;
            result.targetNode = value.targetNode;
            result.target = Skeleton2DClient::Transform::toC(value.target);
            return result;
        }
        [[nodiscard]] static ModifierOptions fromC(const HaylenAnimation2DAnimators2DModifierOptions& value) noexcept {
            ModifierOptions result;
            result.weight = value.weight;
            result.targetNode = value.targetNode;
            result.target = Skeleton2DClient::Transform::fromC(value.target);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation2d.Animators2D";

    Animators2DClient() = default;
    explicit Animators2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation2DAnimators2DTable*>(object.table)), self(object.self) {}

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

    void fadeSpeed(std::uint64_t tree, std::uint64_t node, float speed, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fadeSpeed(self, tree, node, speed, seconds, failure.getError());
        failure.check(code, kName, "fadeSpeed");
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

    void addModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const Animators2DClient::ModifierOptions& options) const {
        const HaylenAnimation2DAnimators2DModifierOptions optionsValue = Animators2DClient::ModifierOptions::toC(options);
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

    void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBones(self, tree, node, bones, failure.getError());
        failure.check(code, kName, "getBones");
    }

    void readPose(std::uint64_t tree, std::uint64_t node, Animators2DClient::PoseSpace space, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPose(self, tree, node, static_cast<std::uint32_t>(space), values, failure.getError());
        failure.check(code, kName, "readPose");
    }

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, std::string_view layer, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeStateGraphPlayer(self, tree, node, graph, haylen::core::ContractValues::toC(layer), owner, &result, failure.getError());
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
    const HaylenAnimation2DAnimators2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation2d

namespace haylen::core {

template <> struct EnumNames<haylen::animation2d::Animators2DClient::PoseSpace> : EnumTable<haylen::animation2d::Animators2DClient::PoseSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"local", Value::Local}, {"model", Value::Model}}};
};

} // namespace haylen::core
