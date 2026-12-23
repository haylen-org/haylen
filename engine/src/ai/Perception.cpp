#include "haylen/ai/Perception.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>

namespace haylen::ai {

void Perception::Options::validate() const {
    if (!std::isfinite(forgetAfter) || forgetAfter < 0.0F) {
        throw std::invalid_argument("The option \"forgetAfter\" of a perception must be a finite number of seconds of at least 0.");
    }
    if (maxRecords == 0 || maxRecords > kMaxRecords) {
        throw std::invalid_argument("The option \"maxRecords\" of a perception must be a whole number from 1 to 4096.");
    }
}

Perception::Perception() : Perception(Options{}) {}

Perception::Perception(const Options& initial) : options(initial) {
    options.validate();
    records.reserve(options.maxRecords);
    seenUpdates.reserve(options.maxRecords);
}

void Perception::setOptions(const Options& value) {
    value.validate();
    options = value;
    records.reserve(options.maxRecords);
    seenUpdates.reserve(options.maxRecords);
}

bool Perception::takeClock(const core::Lifetime& keeper) {
    if (clock.hasOwner() && !clock.isEnded() && clock != keeper) {
        return false;
    }

    clock = keeper;
    return true;
}

Perception::Record* Perception::findRecord(std::uint64_t target) noexcept {
    const auto found = std::ranges::find(records, target, &Record::target);
    return found != records.end() ? &*found : nullptr;
}

const Perception::Record* Perception::find(std::uint64_t target) const noexcept {
    const auto found = std::ranges::find(records, target, &Record::target);
    return found != records.end() ? &*found : nullptr;
}

void Perception::remove(std::size_t index) {
    pending.push_back({.change = PerceptionChange::Forgotten, .record = records[index]});
    records.erase(records.begin() + static_cast<std::ptrdiff_t>(index));
    seenUpdates.erase(seenUpdates.begin() + static_cast<std::ptrdiff_t>(index));
}

void Perception::report(const Stimulus& stimulus) {
    if (!stimulus.position.isFinite()) {
        throw std::invalid_argument("The position of a stimulus of a perception must be a vector of finite numbers.");
    }
    if (!(stimulus.strength >= 0.0F && stimulus.strength <= 1.0F)) {
        throw std::invalid_argument("The strength of a stimulus of a perception must be a number from 0 to 1.");
    }

    const bool sight = stimulus.sense == Sense::Sight;
    Record* record = findRecord(stimulus.target);
    if (record == nullptr) {
        // A full memory forgets the target sensed longest ago, the first of them on a tie.
        if (records.size() >= options.maxRecords) {
            const auto oldest = std::ranges::min_element(records, {}, &Record::time);
            remove(static_cast<std::size_t>(oldest - records.begin()));
        }

        records.push_back({.target = stimulus.target, .sense = stimulus.sense, .team = stimulus.team, .position = stimulus.position, .strength = stimulus.strength, .time = getTime(), .sensed = sight});
        seenUpdates.push_back(updateCount);
        pending.push_back({.change = PerceptionChange::Perceived, .record = records.back()});
        return;
    }

    // Sight perceives a target once as it comes into view, and every sound and touch is perceived on its own.
    const bool perceived = !sight || !record->sensed;
    record->sense = stimulus.sense;
    record->team = stimulus.team;
    record->position = stimulus.position;
    record->strength = stimulus.strength;
    record->time = getTime();
    if (sight) {
        record->sensed = true;
        seenUpdates[static_cast<std::size_t>(record - records.data())] = updateCount;
    }
    if (perceived) {
        pending.push_back({.change = PerceptionChange::Perceived, .record = *record});
    }
}

void Perception::update(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("A perception updates by a finite time of at least 0 seconds.");
    }

    time += static_cast<double>(deltaSeconds);
    for (std::size_t index = 0; index < records.size(); ++index) {
        Record& record = records[index];
        if (record.sensed && seenUpdates[index] != updateCount) {
            record.sensed = false;
            pending.push_back({.change = PerceptionChange::Lost, .record = record});
        }
    }

    std::size_t index = 0;
    while (index < records.size()) {
        const bool stale = !records[index].sensed && time - static_cast<double>(records[index].time) > static_cast<double>(options.forgetAfter);
        if (stale) {
            remove(index);
            continue;
        }
        ++index;
    }
    while (records.size() > options.maxRecords) {
        const auto oldest = std::ranges::min_element(records, {}, &Record::time);
        remove(static_cast<std::size_t>(oldest - records.begin()));
    }

    ++updateCount;
    events.swap(pending);
    pending.clear();
}

const Perception::Record* Perception::findStrongest(std::optional<Sense> sense) const noexcept {
    const Record* strongest = nullptr;
    for (const Record& record : records) {
        if (sense && record.sense != *sense) {
            continue;
        }

        const bool stronger = strongest == nullptr || std::tuple(record.sensed, record.strength, record.time) > std::tuple(strongest->sensed, strongest->strength, strongest->time);
        if (stronger) {
            strongest = &record;
        }
    }

    return strongest;
}

bool Perception::forget(std::uint64_t target) {
    const auto found = std::ranges::find(records, target, &Record::target);
    if (found == records.end()) {
        return false;
    }

    remove(static_cast<std::size_t>(found - records.begin()));
    return true;
}

void Perception::clear() {
    while (!records.empty()) {
        remove(0);
    }
}

void Perception::shiftOrigin(const math::DVec3& offset) {
    if (!offset.isFinite()) {
        throw std::invalid_argument("The offset of the origin of a perception must be a vector of three finite numbers.");
    }

    for (Record& record : records) {
        record.position = offset.rebase(record.position);
    }

    for (std::vector<Event>* changes : {&pending, &events}) {
        for (Event& change : *changes) {
            change.record.position = offset.rebase(change.record.position);
        }
    }
}

} // namespace haylen::ai
