#include "assets/AssetsService.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/assets/GroupManifest.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::assets {

// An asset leaves its entry with the pointer that holds it, so nothing else takes it out of what it joined.
AssetsService::AssetsService(Manager& manager, const core::Owners& value) : assets(manager), owners(value), entries([](const Held&) {}) {}

HaylenHandle AssetsService::load(std::string_view type, std::string_view path, const core::Variant& options, HaylenOwner owner) {
    const core::Lifetime holder = owners.toLifetime(owner);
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

    const core::Lifetime holder = owners.toLifetime(owner);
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
    const core::Lifetime holder = owners.toLifetime(owner);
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
    asked.options = readOptions(path, options);
    try {
        asked.type = type.empty() ? assets.getTypeForPath(path) : std::string(type);
        asked.contract = assets.handsOut<std::shared_ptr<ContractAsset>>(asked.type);
    } catch (const LoadError& failure) {
        throw toContractError(failure);
    }

    asked.path = std::string(path);
    return asked;
}

core::Json AssetsService::readOptions(std::string_view path, const core::Variant& options) {
    try {
        return core::VariantJson::toJson(options);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The options of the load of the asset \"{}\" are no map of named values. {}", path, failure.what()));
    }
}

template <typename Call> auto AssetsService::callGroup(Call&& call) {
    try {
        return call();
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, failure.what());
    } catch (const LoadError& failure) {
        throw toContractError(failure);
    }
}

void AssetsService::defineGroup(std::string_view group, std::span<const HaylenAssetsAssetsGroupEntry> wanted) {
    if (group.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A group of assets needs a name, such as \"island\".");
    }

    std::vector<GroupManifest::Entry> read;
    read.reserve(wanted.size());
    for (const HaylenAssetsAssetsGroupEntry& item : wanted) {
        const AssetsClient::GroupEntry entry = AssetsClient::GroupEntry::fromC(item);
        if (entry.path.empty()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("An entry of the asset group \"{}\" has no path. Name a file, or a folder that ends with \"/\".", group));
        }

        read.push_back({.path = std::string(entry.path), .type = std::string(entry.type), .options = readOptions(entry.path, entry.options)});
    }

    // A group that loads checks its new entries at once.
    try {
        assets.defineGroup(std::string(group), std::move(read));
    } catch (const LoadError& refusal) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, refusal.what());
    }
}

void AssetsService::preloadGroup(std::string_view group, HaylenOwner owner, HaylenCallback events) {
    using Kind = AssetsClient::GroupEventKind;
    // clang-format off
    preloads.begin(events, owners, owner, [&](HaylenHandle pending) {
        const auto moved = [this, pending](float share) { preloads.tell(pending, AssetsClient::GroupEvent{.kind = Kind::Progress, .progress = share}); };
        const auto finished = [this, pending](const std::vector<Manager::GroupFailure>& failures) {
            std::vector<HaylenAssetsAssetsGroupFailure> told;
            std::ranges::transform(failures, std::back_inserter(told), [](const Manager::GroupFailure& failure) {
                return AssetsClient::GroupFailure::toC({.type = failure.type, .path = failure.path, .code = core::EnumNames<LoadError::Problem>::name(failure.error.getProblem()), .message = failure.error.what()});
            });
            preloads.answer(pending, AssetsClient::GroupEvent{.kind = Kind::Loaded, .progress = 1.0F, .failures = told});
        };
        callGroup([&] { assets.preload(group, moved, finished, lifetime.getLifetime()); });
    });
    // clang-format on
}

void AssetsService::unloadGroup(std::string_view group) {
    callGroup([&] { assets.unloadGroup(group); });
}

void AssetsService::listGroups(HaylenSink groups) {
    for (const std::string& name : assets.getGroups()) {
        const HaylenAssetsAssetsGroup item = AssetsClient::Group::toC(describe(name));
        groups.write(groups.user, &item);
    }
}

AssetsClient::Group AssetsService::getGroup(std::string_view group) {
    named = std::string(group);
    return callGroup([this] { return describe(named); });
}

AssetsClient::Group AssetsService::describe(const std::string& name) const {
    return {.name = name, .loaded = assets.isGroupLoaded(name), .progress = assets.getGroupProgress(name)};
}

void AssetsService::listGroupPaths(std::string_view group, HaylenSink paths) {
    for (const std::string& path : callGroup([&] { return assets.getGroupPaths(group); })) {
        const HaylenAssetsAssetsGroupPath item = AssetsClient::GroupPath::toC({.path = path});
        paths.write(paths.user, &item);
    }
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
