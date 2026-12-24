#include "input/RecordingsService.hpp"

#include <format>
#include <optional>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::input {

HaylenHandle RecordingsService::create(HaylenOwner owner, const RecordingsClient::Options& options) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const core::AppConfig& config = engine->getConfig();
    Recording::Header header{.players = options.players, .identifier = config.identifier, .fixedRate = config.fixedRate, .data = std::string(options.data)};
    for (const HaylenString& button : options.buttons) {
        header.buttons.emplace_back(core::ContractValues::fromC(button));
    }

    return entries.add(core::ContractError::asInvalidResult([&] { return std::make_shared<Recording>(std::move(header)); }), lifetime);
}

HaylenHandle RecordingsService::load(std::span<const std::byte> bytes, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const core::AppConfig& config = engine->getConfig();
    // clang-format off
    auto recording = core::ContractError::asInvalidResult([&] {
        auto loaded = std::make_shared<Recording>(Recording::fromBytes(bytes));
        loaded->checkApp(config.identifier, config.fixedRate);
        return loaded;
    });
    // clang-format on
    return entries.add(std::move(recording), lifetime);
}

void RecordingsService::release(HaylenHandle recording) {
    entries.remove(recording, std::format("The input recording {}", recording));
}

RecordingsClient::Description RecordingsService::describe(HaylenHandle recording) {
    const Recording& found = *require(recording);
    const Recording::Header& header = found.getHeader();
    return {
        .players = static_cast<std::uint32_t>(header.players),
        .buttons = static_cast<std::uint32_t>(header.buttons.size()),
        .steps = found.getStepCount(),
        .data = header.data,
        .next = nullptr,
    };
}

// The recording stays while its buttons are written, whatever the sink does.
void RecordingsService::getButtons(HaylenHandle recording, HaylenSink buttons) {
    const std::shared_ptr<Recording> found = require(recording);
    for (const std::string& name : found->getHeader().buttons) {
        const HaylenInputRecordingsButton written = RecordingsClient::Button::toC({.name = name, .next = nullptr});
        buttons.write(buttons.user, &written);
    }
}

void RecordingsService::write(HaylenHandle recording, std::uint32_t player, std::uint32_t buttons) {
    Recording& found = *require(recording);
    const std::size_t index = toPlayer(found, player);
    core::ContractError::asInvalidResult([&] { found.write(index, buttons); });
}

void RecordingsService::advance(HaylenHandle recording, const RecordingsClient::Step& step) {
    require(recording)->advance(step.hashed ? std::optional(step.hash) : std::nullopt);
}

std::span<const std::byte> RecordingsService::save(HaylenHandle recording) {
    saved = require(recording)->toBytes();
    return saved;
}

const std::shared_ptr<Recording>& RecordingsService::require(HaylenHandle recording) const {
    const std::shared_ptr<Recording>* found = entries.find(recording);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The input recording {} was released or its owner ended.", recording));
    }

    return *found;
}

std::size_t RecordingsService::toPlayer(const Recording& recording, std::uint32_t player) {
    const std::size_t players = recording.getHeader().players;
    if (player == 0 || player > players) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The input recording has players from 1 to {}, not {}.", players, player));
    }

    return player - 1;
}

} // namespace haylen::input
