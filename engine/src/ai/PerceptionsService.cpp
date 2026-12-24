#include "ai/PerceptionsService.hpp"

#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::ai {

// The perceptions whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle PerceptionsService::create(HaylenOwner owner, const PerceptionsClient::Options& options) {
    std::erase_if(perceptions, [](const auto& entry) { return entry.second.owner.isEnded(); });
    std::unique_ptr<Perception> made;
    try {
        made = std::make_unique<Perception>(Perception::Options{.forgetAfter = options.forgetAfter, .maxRecords = options.maxRecords});
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    const HaylenHandle handle = next++;
    perceptions.emplace(handle, Held{.perception = std::move(made), .owner = engine->getKernel().getLifetimes().toLifetime(owner)});
    return handle;
}

void PerceptionsService::release(HaylenHandle perception) {
    static_cast<void>(find(perception));
    perceptions.erase(perception);
}

void PerceptionsService::report(HaylenHandle perception, const PerceptionsClient::Stimulus& stimulus) {
    Perception& found = find(perception);
    try {
        found.report({.target = stimulus.target, .sense = stimulus.sense, .team = stimulus.team, .position = stimulus.position, .strength = stimulus.strength});
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void PerceptionsService::update(HaylenHandle perception, float seconds, HaylenSink events) {
    Perception& found = find(perception);
    try {
        found.update(seconds);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // The sink may call the service back, such as to forget the target of an event, which changes what the perception holds.
    std::vector<Perception::Event> taken = std::exchange(eventBuffer, {});
    taken.assign(found.getEvents().begin(), found.getEvents().end());
    for (const Perception::Event& event : taken) {
        const HaylenAiPerceptionsEvent item = PerceptionsClient::Event::toC({.change = event.change, .record = toRecord(event.record), .next = nullptr});
        events.write(events.user, &item);
    }

    eventBuffer = std::move(taken);
}

void PerceptionsService::getRecords(HaylenHandle perception, HaylenSink records) {
    const std::span<const Perception::Record> known = find(perception).getRecords();
    std::vector<Perception::Record> taken = std::exchange(recordBuffer, {});
    taken.assign(known.begin(), known.end());
    for (const Perception::Record& record : taken) {
        const HaylenAiPerceptionsRecord item = PerceptionsClient::Record::toC(toRecord(record));
        records.write(records.user, &item);
    }

    recordBuffer = std::move(taken);
}

bool PerceptionsService::forget(HaylenHandle perception, std::uint64_t target) {
    return find(perception).forget(target);
}

void PerceptionsService::shiftOrigin(HaylenHandle perception, math::DVec3 offset) {
    Perception& moved = find(perception);
    try {
        moved.shiftOrigin(offset);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Perception& PerceptionsService::find(HaylenHandle perception) {
    const auto found = perceptions.find(perception);
    if (found == perceptions.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The perception {} was released or its owner ended.", perception));
    }

    return *found->second.perception;
}

PerceptionsClient::Record PerceptionsService::toRecord(const Perception::Record& record) noexcept {
    return {.target = record.target, .sense = record.sense, .team = record.team, .position = record.position, .strength = record.strength, .time = record.time, .sensed = record.sensed, .next = nullptr};
}

} // namespace haylen::ai
