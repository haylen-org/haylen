#include "haylen/core/Snapshots.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::core {

Snapshots::Pass::Pass(Snapshots& owner) : snapshots(owner) {
    if (snapshots.passing) {
        throw std::logic_error("A part of the snapshots saved, restored or discarded the snapshots while they ran over their parts. Run the steps of the simulation outside the functions of a part.");
    }

    snapshots.passing = true;
}

Snapshots::Pass::~Pass() {
    snapshots.passing = false;
}

Connection Snapshots::add(std::string_view name, SnapshotPartClient part, Lifetime owner) {
    if (name.empty()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A part of the snapshots needs a name, which the report of a desync shows.");
    }

    if (!part.isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The part \"{}\" of the snapshots needs the object that implements it.", name));
    }

    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->isEnded(); });
    const auto place = std::ranges::lower_bound(entries, name, {}, [](const std::shared_ptr<Entry>& entry) -> std::string_view { return entry->name; });
    if (place != entries.end() && (*place)->name == name && !(*place)->owner.isRetiring()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The snapshots already hold a part named \"{}\". Give each part a name of its own.", name));
    }

    auto entry = std::make_shared<Entry>();
    entry->name = std::string(name);
    entry->part = part;
    entry->owner = std::move(owner);
    entry->id = nextId++;
    entries.insert(place, entry);
    return Connection(entry);
}

std::size_t Snapshots::size() {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->isEnded(); });
    std::size_t count = 0;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        count += isReplaced(index) ? 0U : 1U;
    }

    return count;
}

void Snapshots::collect() {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->isEnded(); });
    visiting.clear();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (!isReplaced(index)) {
            visiting.push_back(entries[index]);
        }
    }
}

bool Snapshots::isReplaced(std::size_t index) const noexcept {
    return index > 0 && entries[index - 1]->name == entries[index]->name;
}

std::uint64_t Snapshots::join(std::span<const PartHash> hashes) noexcept {
    Fnv1a<std::uint64_t> hash;
    for (const PartHash& part : hashes) {
        hash.mix(part.name);
        hash.mix(std::uint64_t{0});
        hash.mix(part.hash);
    }

    return hash.getValue();
}

const Snapshots::Record* Snapshots::find(std::uint64_t step) const noexcept {
    const auto found = std::ranges::find_if(records, [step](const Record& record) { return record.used && record.step == step; });
    return found == records.end() ? nullptr : &*found;
}

const Snapshots::Record& Snapshots::require(std::uint64_t step) const {
    const Record* record = find(step);
    if (record == nullptr) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The snapshots keep no state of the step {}. Save the step first, and discard only the steps that no restore needs.", step));
    }

    return *record;
}

Snapshots::Record& Snapshots::take(std::uint64_t step) {
    const auto same = std::ranges::find_if(records, [step](const Record& record) { return record.used && record.step == step; });
    if (same != records.end()) {
        return *same;
    }

    const auto free = std::ranges::find_if(records, [](const Record& record) { return !record.used; });
    if (free != records.end()) {
        return *free;
    }

    if (records.size() == kMaxSteps) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The snapshots keep at most {} steps. Discard the steps that no restore needs, such as the ones that every player confirmed.", kMaxSteps));
    }

    return records.emplace_back();
}

std::uint64_t Snapshots::save(std::uint64_t step) {
    const Pass pass(*this);
    collect();

    Record& record = take(step);
    record.used = false;
    record.step = step;
    record.hashes.resize(visiting.size());
    record.ids.resize(visiting.size());

    // The record keeps the hashes in the order of the names, which every machine shares, so the hash of the step joins them alike.
    for (std::size_t index = 0; index < visiting.size(); ++index) {
        const Entry& entry = *visiting[index];
        const std::uint64_t hash = entry.part.save(step);
        record.hashes[index].name.assign(entry.name);
        record.hashes[index].hash = hash;
        record.ids[index] = entry.id;
    }

    record.hash = join(record.hashes);
    record.used = true;
    return record.hash;
}

void Snapshots::restore(std::uint64_t step) {
    const Pass pass(*this);
    const Record& record = require(step);
    collect();

    for (const std::shared_ptr<Entry>& entry : visiting) {
        if (std::ranges::find(record.ids, entry->id) == record.ids.end()) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The part \"{}\" of the snapshots was added after the step {}, so it holds no state of it. Add every part before the first step that the snapshots save.", entry->name, step));
        }
    }

    for (const std::shared_ptr<Entry>& entry : visiting) {
        entry->part.restore(step);
    }
}

void Snapshots::discard(std::uint64_t before) {
    const Pass pass(*this);
    for (Record& record : records) {
        record.used = record.used && record.step >= before;
    }

    collect();
    for (const std::shared_ptr<Entry>& entry : visiting) {
        entry->part.discard(before);
    }
}

void Snapshots::clear() {
    const Pass pass(*this);
    for (const std::shared_ptr<Entry>& entry : entries) {
        entry->disconnect();
    }

    entries.clear();
    visiting.clear();
    records.clear();
}

void Snapshots::setResimulating(bool value) {
    if (value == resimulating) {
        return;
    }

    resimulating = value;
    events.emit(ResimulationChanged{.resimulating = value});
}

bool Snapshots::hasStep(std::uint64_t step) const noexcept {
    return find(step) != nullptr;
}

std::uint64_t Snapshots::getHash(std::uint64_t step) const {
    return require(step).hash;
}

std::span<const Snapshots::PartHash> Snapshots::getHashes(std::uint64_t step) const {
    return require(step).hashes;
}

std::optional<Snapshots::Desync> Snapshots::compare(std::uint64_t step, std::span<const PartHash> remote) const {
    const Record& record = require(step);
    Desync desync{.step = step, .parts = {}};
    for (const PartHash& local : record.hashes) {
        const auto other = std::ranges::find(remote, local.name, &PartHash::name);
        if (other == remote.end()) {
            desync.parts.push_back({.name = local.name, .local = local.hash, .remote = std::nullopt});
        } else if (other->hash != local.hash) {
            desync.parts.push_back({.name = local.name, .local = local.hash, .remote = other->hash});
        }
    }

    for (const PartHash& other : remote) {
        if (std::ranges::find(record.hashes, other.name, &PartHash::name) == record.hashes.end()) {
            desync.parts.push_back({.name = other.name, .local = std::nullopt, .remote = other.hash});
        }
    }

    if (desync.parts.empty()) {
        return std::nullopt;
    }

    return desync;
}

} // namespace haylen::core
