#include "nodes/PrefabsService.hpp"

#include <format>
#include <utility>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/Prefab.hpp"

namespace haylen::nodes {

std::uint64_t PrefabsService::instantiate(std::uint64_t tree, const PrefabsClient::Instance& instance) {
    const Asked asked = ask(tree, instance);
    // clang-format off
    return core::ContractError::asInvalidResult([&] {
        return asked.prefab->instantiate(*asked.tree, asked.options.parent, asked.options.overrides, plugin.getComponentTypes(), plugin.getPrefabKinds(), asked.options.onMissing).getKey();
    });
    // clang-format on
}

// The service holds both callbacks before anything can fail, so a refused build releases them without an answer.
HaylenHandle PrefabsService::instantiateAsync(std::uint64_t tree, const PrefabsClient::Instance& instance, HaylenOwner owner, HaylenCallback built) {
    const auto build = std::make_shared<Build>();
    build->built = core::ContractCallback(built);
    Asked asked = ask(tree, instance);
    if (!build->built.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The function \"Prefabs.instantiateAsync\" needs the callback that hears how the build ended.");
    }

    const core::Lifetime holder = engine->getKernel().getLifetimes().toLifetime(owner);
    asked.options.owner = build->running.getLifetime();
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        plugin.instantiateAsync(std::move(asked.prefab), asked.tree, std::move(asked.options), [this, build](const core::Result<Node>& root) {
            if (root.isOk()) {
                answer(*build, BuildOutcome::Completed, root.getValue().getKey(), {});
            } else {
                const core::Failure& failure = root.getFailure();
                answer(*build, failure.code == core::Failure::kCancelled ? BuildOutcome::Cancelled : BuildOutcome::Failed, 0, failure.message);
            }

            // The callback of the plugin may have cancelled the build or ended its owner, which took the entry away.
            if (builds.find(build->handle) != nullptr) {
                cancel(build->handle);
            }
        });
    });
    // clang-format on

    build->handle = builds.add(build, holder);
    return build->handle;
}

void PrefabsService::cancel(HaylenHandle build) {
    builds.remove(build, std::format("The build {} of a prefab ended, or it", build));
}

PrefabsService::Asked PrefabsService::ask(std::uint64_t tree, const PrefabsClient::Instance& instance) const {
    core::ContractCallback missing(instance.missing);
    Asked asked{.tree = NodeKeys::requireTree(plugin, tree), .prefab = {}, .options = {}};
    asked.options.parent = NodeKeys::requireOrRoot(*asked.tree, instance.parent);
    if (missing.isPresent()) {
        const auto held = std::make_shared<core::ContractCallback>(std::move(missing));
        // clang-format off
        asked.options.onMissing = [held](const MissingNode& node) {
            const PrefabsClient::Missing change{.prefab = node.prefab, .instance = node.instance, .path = node.path, .changes = core::VariantJson::fromJson(node.changes), .next = nullptr};
            const HaylenNodesPrefabsMissing told = PrefabsClient::Missing::toC(change);
            held->invoke(told.header);
        };
        // clang-format on
    }

    // clang-format off
    core::ContractError::asInvalidResult([&] {
        asked.prefab = std::make_shared<Prefab>(Prefab::of(std::string(instance.path), asked.tree->getDimension()));
        asked.options.overrides = instance.overrides.isNil() ? core::Json::object() : core::VariantJson::toJson(instance.overrides);
    });
    // clang-format on
    return asked;
}

void PrefabsService::answer(Build& build, BuildOutcome outcome, std::uint64_t root, const std::string& message) const {
    if (std::exchange(build.answered, true)) {
        return;
    }

    // clang-format off
    engine->runReporting([&] {
        const HaylenNodesPrefabsBuilt told = PrefabsClient::Built::toC({.build = build.handle, .outcome = outcome, .root = root, .message = message, .next = nullptr});
        build.built.invoke(told.header);
    });
    // clang-format on
}

} // namespace haylen::nodes
