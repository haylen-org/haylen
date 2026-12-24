#include "platform/AppOutputsService.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/platform/Outputs.hpp"
#include "platform/ContractOutputs.hpp"

namespace haylen::platform {

void AppOutputsService::start(core::Engine& owner, graphics::RenderTargetsClient renderTargets) noexcept {
    engine = &owner;
    targets = renderTargets;
}

void AppOutputsService::stop() noexcept {
    owned.clear();
}

std::uint32_t AppOutputsService::open(std::string_view display, const OutputsClient::Options& options, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    Outputs& outputs = engine->getOutputs();
    std::shared_ptr<Output> output;
    try {
        output = outputs.open(display, ContractOutputs::read(options));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const std::uint32_t number = output->getId();
    std::erase_if(owned, [](const Owned& entry) { return entry.output->getState() == Output::State::Closed; });
    if (owner != 0) {
        core::Connection ending = lifetime.onEnd([&outputs, output] { outputs.close(*output); });
        owned.push_back({.output = std::move(output), .ending = core::ScopedConnection(std::move(ending))});
    }

    return number;
}

void AppOutputsService::listOutputs(HaylenSink sink) noexcept {
    for (const std::shared_ptr<Output>& output : engine->getOutputs().getAll()) {
        const auto item = AppOutputsClient::Description::toC(toDescription(*output));
        sink.write(sink.user, &item);
    }
}

AppOutputsClient::Description AppOutputsService::describe(std::uint32_t output) {
    return toDescription(*get(output));
}

HaylenHandle AppOutputsService::getTarget(std::uint32_t output, HaylenOwner owner) {
    graphics::RenderTarget target = get(output)->getTarget();
    if (!target.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The output {} has no target yet. Ask for it once \"outputShown\" tells that the output shows.", output));
    }

    return targets.fromInstance({.type = engine->getTypes().get<graphics::RenderTarget>().getId(), .pointer = &target}, owner);
}

void AppOutputsService::close(std::uint32_t output) {
    engine->getOutputs().close(*get(output));
}

// The states of the contract follow the order of those of an output, whose closed state no open output has.
AppOutputsClient::Description AppOutputsService::toDescription(const Output& output) noexcept {
    static_assert(static_cast<AppOutputsClient::State>(Output::State::Opening) == AppOutputsClient::State::Opening && static_cast<AppOutputsClient::State>(Output::State::Shown) == AppOutputsClient::State::Shown && static_cast<AppOutputsClient::State>(Output::State::Hidden) == AppOutputsClient::State::Hidden);
    return {
        .output = output.getId(),
        .state = static_cast<AppOutputsClient::State>(output.getState()),
        .display = output.getDisplayId(),
        .size = {static_cast<float>(output.getTarget().getWidth()), static_cast<float>(output.getTarget().getHeight())},
        .scale = output.getScale(),
        .workArea = output.getWorkArea(),
    };
}

std::shared_ptr<Output> AppOutputsService::get(std::uint32_t output) const {
    const std::span<const std::shared_ptr<Output>> outputs = engine->getOutputs().getAll();
    const auto found = std::ranges::find(outputs, output, &Output::getId);
    if (found == outputs.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The output {} closed or never opened.", output));
    }

    return *found;
}

} // namespace haylen::platform
