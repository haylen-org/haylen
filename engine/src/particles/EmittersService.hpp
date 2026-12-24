#pragma once

#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::particles {

// What the providers of the emitters of both dimensions do alike: they play an effect in the particles component of a node that a plugin names by its tree and its node, and reach the emitters that play there, one by its name or every one for an empty name. The types of the dimension are its `Provider` with the `Client`, the `Plugin` that plays the components, the `Effect` and the `Emitter`, whose emission `isEmitting` and `setEmitting` read and change.
template <typename Types> class EmittersService : public Types::Provider {
  public:
    using Effect = typename Types::Effect;
    using Emitter = typename Types::Emitter;
    using Facts = typename Types::Client::Facts;

    explicit EmittersService(const typename Types::Plugin& owner) noexcept : plugin(owner) {}

    // Registers the type of the effects and takes the engine, whose worlds hold the trees, with the component type that plays the particles, once the plugin starts.
    void start(core::Engine& owner, std::shared_ptr<const nodes::ComponentType> particles) {
        engine = &owner;
        component = std::move(particles);
        effectType = owner.getTypes().template add<Effect>().getId();
    }

    void setEffect(std::uint64_t tree, std::uint64_t node, HaylenInstance effect) override {
        const nodes::Component played = find(tree, node);
        if (effect.pointer == nullptr || effect.type != effectType) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no particle effect. Pass an object of the registered type \"{}\".", engine->getTypes().at(effectType).getName()));
        }

        core::ContractError::asInvalidResult([&] { plugin.setEffect(played, static_cast<Effect*>(effect.pointer)->shared_from_this()); });
    }

    void burst(std::uint64_t tree, std::uint64_t node, std::string_view name, std::uint32_t count) override {
        change(tree, node, name, [count](Emitter& emitter) { emitter.burst(count); });
    }

    void start(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        change(tree, node, name, [](Emitter& emitter) { Types::setEmitting(emitter, true); });
    }

    void stop(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        change(tree, node, name, [](Emitter& emitter) { Types::setEmitting(emitter, false); });
    }

    void restart(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        change(tree, node, name, [](Emitter& emitter) { emitter.restart(); });
    }

    void clear(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        change(tree, node, name, [](Emitter& emitter) { emitter.clear(); });
    }

    [[nodiscard]] Facts getFacts(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        Facts facts;
        // clang-format off
        visit(find(tree, node), node, name, [&facts](const Emitter& emitter) {
            ++facts.emitters;
            facts.count += static_cast<std::uint32_t>(emitter.getCount());
            facts.emitting = facts.emitting || Types::isEmitting(emitter);
            facts.alive = facts.alive || emitter.isAlive();
        });
        // clang-format on
        return facts;
    }

  private:
    // Returns the particles component of a node, with the errors of `nodes::NodeKeys::requireComponent`.
    [[nodiscard]] nodes::Component find(std::uint64_t tree, std::uint64_t node) const {
        return nodes::NodeKeys::requireComponent(*engine, tree, node, component);
    }

    template <typename Change> void change(std::uint64_t tree, std::uint64_t node, std::string_view name, Change apply) const {
        if (!visit(find(tree, node), node, name, apply)) {
            throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The node {} plays no particles yet. Give its component an effect first.", node));
        }
    }

    // Hands the emitter of a name, or every emitter for an empty name, placed at the node as it stands now, and returns whether the component plays anything. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a name that none of them has.
    template <typename Visitor> bool visit(const nodes::Component& played, std::uint64_t node, std::string_view name, Visitor hand) const {
        const auto system = plugin.getSystem(played);
        const std::shared_ptr<Emitter> single = plugin.getEmitter(played);
        if (!system && !single) {
            return false;
        }

        if (!name.empty()) {
            const std::shared_ptr<Emitter> named = system ? system->findEmitter(name) : nullptr;
            if (!named) {
                throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The particles of the node {} have no emitter named \"{}\".", node, name));
            }

            hand(*named);
        } else if (single) {
            hand(*single);
        } else {
            for (std::size_t index = 0; index < system->getEmitterCount(); ++index) {
                hand(*system->getEmitter(index));
            }
        }

        return true;
    }

    const typename Types::Plugin& plugin;
    core::Engine* engine = nullptr;
    std::shared_ptr<const nodes::ComponentType> component;
    std::uint32_t effectType = 0;
};

} // namespace haylen::particles
