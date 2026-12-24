#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "core/ContractEnums.hpp"
#include "core/StateParts.hpp"
#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/animation/AnimatorEvent.hpp"
#include "haylen/animation/AnimatorLayer.hpp"
#include "haylen/animation/AnimatorMoment.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/LayerMode.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Node.hpp"
#include "nodes/NodeKeys.hpp"

namespace haylen::animation {

// What the providers of the animators of both dimensions do alike: the skeleton, the layers, the blend, the skeleton modifiers and the listeners of an animator that a plugin names by its tree and its node. The types of the dimension are its `Provider`, the `Client`, the `Animator`, the `Skeleton` with the client `Skeletons` of its handles, the `Modifier` and the `Registry` of its kinds. The provider of the dimension names the type of its component and reads the poses.
template <typename Types> class AnimatorsService : public Types::Provider {
  public:
    using Animator = typename Types::Animator;
    using ModifierOptions = typename Types::Client::ModifierOptions;

    // Takes the engine, whose worlds hold the trees and whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void setSkeleton(std::uint64_t tree, std::uint64_t node, HaylenHandle skeleton) override {
        using Skeleton = typename Types::Skeleton;
        Animator animator = find(tree, node);
        std::shared_ptr<const Skeleton> given;
        if (skeleton != 0) {
            const HaylenInstance held = engine->getClient<typename Types::Skeletons>().getInstance(skeleton);
            given = static_cast<const Skeleton*>(held.pointer)->shared_from_this();
        }

        core::ContractError::asInvalidResult([&] { animator.setSkeleton(std::move(given)); });
    }

    void addLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, const AnimatorLayer& layer) override {
        typename Animator::Layer settings{
            .clip = std::string(layer.clip),
            .mode = core::ContractEnums::check(layer.mode, "mode of a layer"),
            .weight = layer.weight,
            .loop = core::ContractEnums::check(layer.loop, "loop of a layer"),
            .speed = layer.speed,
            .sync = layer.sync,
            .holding = layer.holding,
        };
        for (const HaylenAnimationBoneWeight& bone : layer.mask) {
            settings.mask.insert_or_assign(std::string(core::ContractValues::fromC(bone.bone)), bone.weight);
        }

        Animator animator = find(tree, node);
        core::ContractError::asInvalidResult([&] { animator.addLayer(name, settings); });
    }

    void removeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        Animator animator = find(tree, node);
        core::ContractError::asInvalidResult([&] { animator.removeLayer(name); });
    }

    void fadeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) override {
        Animator animator = find(tree, node);
        core::ContractError::asInvalidResult([&] { animator.fadeLayer(name, weight, seconds); });
    }

    [[nodiscard]] float getLayerWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        const Animator animator = find(tree, node);
        return core::ContractError::asInvalidResult([&] { return animator.getLayerWeight(name); });
    }

    void setBlend(std::uint64_t tree, std::uint64_t node, std::string_view blendNode, std::span<const HaylenString> layers) override {
        std::optional<typename Animator::Blend> blend;
        if (!blendNode.empty()) {
            blend.emplace(typename Animator::Blend{.node = std::string(blendNode), .layers = {}});
            for (const HaylenString layer : layers) {
                blend->layers.emplace_back(core::ContractValues::fromC(layer));
            }
        }

        Animator animator = find(tree, node);
        core::ContractError::asInvalidResult([&] { animator.setBlend(std::move(blend)); });
    }

    void setBlendParameter(std::uint64_t tree, std::uint64_t node, math::Vec2 parameter) override {
        Animator animator = find(tree, node);
        core::ContractError::asInvalidResult([&] { animator.setBlendParameter(parameter); });
    }

    void addModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, const core::Variant& description, const ModifierOptions& options) override {
        Animator animator = find(tree, node);
        const typename Types::Modifier::Target target = findTarget(tree, options);
        const core::Json settings = core::VariantJson::toJson(description);
        // clang-format off
        core::ContractError::asInvalidResult([&] {
            const std::shared_ptr<typename Types::Modifier> made = getKinds().make(core::JsonReader(settings, "Animators.addModifier"));
            made->setTarget(target);
            animator.addModifier(name, made, options.weight);
        });
        // clang-format on
    }

    void removeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        find(tree, node).removeModifier(name);
    }

    void fadeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) override {
        Animator animator = find(tree, node);
        core::ContractError::asInvalidResult([&] { animator.fadeModifier(name, weight, seconds); });
    }

    [[nodiscard]] float getModifierWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        const Animator animator = find(tree, node);
        return core::ContractError::asInvalidResult([&] { return animator.getModifierWeight(name); });
    }

    void listen(std::uint64_t tree, std::uint64_t node, AnimatorEvent event, HaylenCallback heard, HaylenOwner owner) override {
        core::ContractCallback callback(heard);
        if (!callback.isPresent()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of an animator needs a callback.");
        }

        const AnimatorEvent kind = core::ContractEnums::check(event, "event of an animator");
        Animator animator = find(tree, node);
        core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
        const core::Lifetime lifetime = lifetimes.toLifetime(owner);
        const std::shared_ptr<core::ContractCallback> held = lifetimes.releaseOnEnd(owner, std::move(callback));
        // clang-format off
        auto slot = [held, tree, node, kind](const Event& fired) {
            // The struct of C borrows the data of the moment, so the moment outlives the call.
            const AnimatorMoment moment{.tree = tree, .node = node, .event = kind, .name = fired.name, .time = fired.time, .data = core::VariantJson::fromJson(fired.data)};
            const HaylenAnimationAnimatorMoment told = AnimatorMoment::toC(moment);
            held->invoke(told.header);
        };
        // clang-format on
        if (kind == AnimatorEvent::Event) {
            animator.onEvent(std::move(slot), {.owner = lifetime});
        } else {
            animator.onComplete(std::move(slot), {.owner = lifetime});
        }
    }

    [[nodiscard]] core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override {
        return parts.keep(find(tree, node), engine->getKernel().getLifetimes().toLifetime(owner));
    }

  protected:
    // Returns the animator of a node, with the errors of `nodes::NodeKeys::requireComponent`.
    [[nodiscard]] Animator find(std::uint64_t tree, std::uint64_t node) const {
        return Animator(nodes::NodeKeys::requireComponent(*engine, tree, node, getAnimatorType()));
    }

    // Returns a node of a tree, with the errors of `nodes::NodeKeys::require`.
    [[nodiscard]] nodes::Node findNode(std::uint64_t tree, std::uint64_t node) const {
        return nodes::NodeKeys::require(*nodes::NodeKeys::requireTree(nodes::NodeKeys::requirePlugin(*engine), tree), node);
    }

    [[nodiscard]] virtual std::shared_ptr<const nodes::ComponentType> getAnimatorType() const = 0;

    // Returns the target that the options name, with the errors of `findNode` for its node.
    [[nodiscard]] virtual typename Types::Modifier::Target findTarget(std::uint64_t tree, const ModifierOptions& options) const = 0;

    [[nodiscard]] virtual typename Types::Registry& getKinds() const = 0;

    [[nodiscard]] core::Engine& getEngine() const noexcept {
        return *engine;
    }

  private:
    core::Engine* engine = nullptr;
    core::StateParts<Animator> parts{"animator"};
};

} // namespace haylen::animation
