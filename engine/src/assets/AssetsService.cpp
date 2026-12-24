#include "assets/AssetsService.hpp"

#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Failure.hpp"

namespace haylen::assets {

// An asset leaves its entry with the pointer that holds it, so nothing else takes it out of what it joined.
AssetsService::AssetsService(Manager& manager, const core::LifetimesService& owners) : assets(manager), lifetimes(owners), entries([](const Held&) {}) {}

HaylenHandle AssetsService::load(std::string_view type, std::string_view path, const core::Variant& options, HaylenOwner owner) {
    const core::Lifetime holder = lifetimes.toLifetime(owner);
    const Asked asked = ask(type, path, options);
    std::shared_ptr<void> asset;
    try {
        asset = assets.hold(asked.type, asked.path, asked.options);
    } catch (const LoadError& failure) {
        throw toContractError(failure);
    }

    return entries.add(makeHeld(asked, std::move(asset)), holder);
}

// The end of the owner cancels the load, whose handle then settles without reaching the plugin, and the callback goes with the last copy of the listener.
void AssetsService::preload(std::string_view type, std::string_view path, const core::Variant& options, HaylenOwner owner, HaylenCallback loaded) {
    auto callback = std::make_shared<core::ContractCallback>(loaded);
    if (!callback->isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The function \"Assets.preload\" needs the callback that receives how the load ended.");
    }

    const core::Lifetime holder = lifetimes.toLifetime(owner);
    const Asked asked = ask(type, path, options);
    const Load started = start(asked, holder);
    const std::uint64_t id = ++lastLoad;
    loading.insert_or_assign(id, started);
    // clang-format off
    static_cast<void>(started.onDone([this, id, callback, holder, asked](const Load& done) {
        deliver(id, done, callback, holder, asked);
    }, lifetime.getLifetime()));
    // clang-format on
}

HaylenHandle AssetsService::decode(std::string_view type, std::string_view name, std::span<const std::byte> bytes, const core::Variant& options, HaylenOwner owner) {
    const core::Lifetime holder = lifetimes.toLifetime(owner);
    const Asked asked = ask(type, name, options);
    const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
    std::shared_ptr<void> asset;
    try {
        asset = assets.holdDecoded(asked.type, asked.path, {first, first + bytes.size()}, asked.options);
    } catch (const LoadError& failure) {
        throw toContractError(failure);
    }

    return entries.add(makeHeld(asked, std::move(asset)), holder);
}

void AssetsService::release(HaylenHandle asset) {
    entries.remove(asset, std::format("The asset {}", asset));
}

HaylenInstance AssetsService::getValue(HaylenHandle asset) {
    const Held* held = entries.find(asset);
    if (held == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The asset {} was released or its owner ended.", asset));
    }

    // A plugin changes no object through its address, so the instance hands it out as the contract types it.
    if (held->value) {
        return {.type = held->valueType, .pointer = const_cast<void*>(held->value.get())};
    }

    if (held->contract == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The asset \"{}\" is of the type \"{}\" of the engine, whose value is no object of the type registry.", held->path, held->type));
    }

    return held->contract->getValue();
}

AssetsService::Asked AssetsService::ask(std::string_view type, std::string_view path, const core::Variant& options) const {
    Asked asked;
    try {
        asked.options = core::VariantJson::toJson(options);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The options of the load of the asset \"{}\" are no map of named values. {}", path, failure.what()));
    }

    try {
        asked.type = type.empty() ? assets.getTypeForPath(path) : std::string(type);
        asked.contract = assets.handsOut<std::shared_ptr<ContractAsset>>(asked.type);
    } catch (const LoadError& failure) {
        throw toContractError(failure);
    }

    asked.path = std::string(path);
    return asked;
}

AssetsService::Load AssetsService::start(const Asked& asked, const core::Lifetime& cancellation) {
    try {
        return assets.holdAsync(asked.type, asked.path, {.options = asked.options, .cancellation = cancellation});
    } catch (const LoadError& failure) {
        throw toContractError(failure);
    }
}

// The resource of a type of a plugin is its `ContractAsset`, which the loads of the type hand out as it is.
AssetsService::Held AssetsService::makeHeld(const Asked& asked, std::shared_ptr<void> asset) const {
    const ContractAsset* contract = asked.contract ? static_cast<const ContractAsset*>(asset.get()) : nullptr;
    Manager::Value value = assets.getValue(asked.type, asset);
    return {.asset = std::move(asset), .contract = contract, .valueType = value.type, .value = std::move(value.object), .type = asked.type, .path = asked.path};
}

core::ContractError AssetsService::toContractError(const LoadError& failure) {
    const LoadError::Problem problem = failure.getProblem();
    if (problem == LoadError::Problem::UnknownType) {
        return {HAYLEN_RESULT_NOT_FOUND, failure.what()};
    }

    if (problem == LoadError::Problem::Options) {
        return {HAYLEN_RESULT_INVALID, failure.what()};
    }

    return {HAYLEN_RESULT_FAILED, failure.what()};
}

void AssetsService::deliver(std::uint64_t id, const Load& done, const std::shared_ptr<core::ContractCallback>& loaded, const core::Lifetime& owner, const Asked& asked) {
    loading.erase(id);
    if (owner.isEnded()) {
        return;
    }

    AssetsClient::Loaded result;
    core::Failure failure;
    if (const LoadError* error = done.getError()) {
        failure = error->getFailure();
        result.code = failure.code;
        result.message = failure.message;
    } else {
        result.asset = entries.add(makeHeld(asked, done.get()), owner);
    }

    const HaylenAssetsAssetsLoaded arguments = AssetsClient::Loaded::toC(result);
    loaded->invoke(arguments.header);
}

} // namespace haylen::assets
