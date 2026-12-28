#include "net/StateLink.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "haylen/net/Failure.hpp"

namespace haylen::net {

StateLink::StateLink(const Context& shared, std::uint32_t id, const StateReplicator::PlayerOptions& options) : context(shared), player(id), groups(options.groups), bytesPerStep(options.bytesPerStep), held(options.objects), greeting(shared.authority && !options.objects.empty()) {
    std::ranges::sort(held);
    const auto repeated = std::ranges::unique(held);
    held.erase(repeated.begin(), repeated.end());
}

void StateLink::setBytesPerStep(double value) noexcept {
    // Packets without a bound left a debt that a player with one never pays.
    if (bytesPerStep <= 0.0) {
        credit = 0.0;
    }

    bytesPerStep = value;
}

StateReplicator::Stats StateLink::getStats() const noexcept {
    StateReplicator::Stats result = stats;
    result.waitingObjects = candidates.size() - nextCandidate;
    result.roundTripSteps = confirmedNumber > 0 ? roundTrip : 0.0;
    return result;
}

bool StateLink::isSending(std::uint32_t object) const noexcept {
    const std::optional<std::size_t> slot = context.objects.findSlot(object);
    return slot && *slot < sendings.size() && sendings[*slot].id == object;
}

bool StateLink::isConfirmed(const StateObject& object) const noexcept {
    return isSending(object.id) && sendings[*context.objects.findSlot(object.id)].confirmedVersion == object.version;
}

StateLayout::Fields StateLink::getSent(const StateObject& object, bool whole) const noexcept {
    return context.authority ? object.layout->getSent(object.owner == player, whole) : object.layout->getOwnerWritten();
}

bool StateLink::isRelevant(const StateObject& object, bool had) const {
    if (!context.authority) {
        return object.owner.has_value() && object.owner == context.localPlayer && object.layout->getOwnerWritten() != 0;
    }

    // The owner has its objects wherever they are, so it never loses what it plays with.
    if (object.owner == player) {
        return true;
    }

    if (object.groups != 0 && (object.groups & groups) == 0) {
        return false;
    }

    if (!viewpoint || object.radius <= 0.0) {
        return true;
    }

    const math::Vec3 place = *object.layout->getPlace(object.captured.getNewestWords());
    return math::Vec3::distance(place, *viewpoint) <= object.radius * (had ? kRadiusMargin : 1.0);
}

double StateLink::getNearness(const StateObject& object) const {
    if (!viewpoint || object.radius <= 0.0) {
        return 1.0;
    }

    const math::Vec3 place = *object.layout->getPlace(object.captured.getNewestWords());
    return std::max(0.25, 1.0 - (0.75 * math::Vec3::distance(place, *viewpoint) / object.radius));
}

void StateLink::start(Sending& sending, const StateObject& object) {
    std::erase_if(removals, [&object](const Removal& removal) { return removal.id == object.id; });
    sending.id = object.id;
    sending.epoch = ++epochs;
    sending.ownership = object.ownership;
    sending.sends = 0;
    sending.sentPacket = 0;
    sending.confirmedVersion = 0;
    sending.confirmedSend = 0;
    sending.baselineStep.reset();
    sending.baselineResting = false;
}

void StateLink::retire(Sending& sending, bool destroyed) {
    if (context.authority && (sending.sends > 0 || std::ranges::binary_search(held, sending.id))) {
        removals.push_back({.id = sending.id, .step = *currentStep, .destroyed = destroyed});
    }

    sending.id = 0;
    sending.urgency = 0.0;
}

bool StateLink::isSame(const StateObject& object, std::span<const std::uint32_t> words, bool resting) const {
    const StateLayout& layout = *object.layout;
    const StateLayout::Fields fields = getSent(object, false);
    const bool rests = (fields & layout.getInterpolated()) == 0 || object.captured.getNewest().resting == resting;
    return rests && !layout.isDifferent(object.captured.getNewestWords(), words, fields);
}

bool StateLink::isWaiting(const Sending& sending, const StateObject& object) const {
    if (!isOnItsWay(sending.sentPacket)) {
        return false;
    }

    // The fields that changed since the last packet may be ones that this player does not receive.
    const std::optional<std::size_t> record = object.captured.find(sending.sentStep);
    return record && isSame(object, object.captured.getWords(*record), object.captured.getRecord(*record).resting);
}

void StateLink::prepareObject(std::size_t slot) {
    Sending& sending = sendings[slot];
    const StateObject* object = context.objects.getSlot(slot);
    if (sending.id != 0 && (object == nullptr || object->id != sending.id)) {
        retire(sending, true);
    }

    if (object == nullptr || object->left || object->captured.empty()) {
        return;
    }

    if (!isRelevant(*object, sending.id != 0)) {
        if (sending.id != 0) {
            retire(sending, false);
        }

        return;
    }

    // A player that confirms no removals takes no new object, so what it still has to hear of stays within a bound.
    if (sending.id == 0 && removals.size() >= context.maxObjects) {
        return;
    }

    if (sending.id == 0 || sending.ownership != object->ownership) {
        start(sending, *object);
    }

    if (sending.confirmedVersion == object->version || isWaiting(sending, *object)) {
        return;
    }

    // A state that equals the confirmed one needs no packet while nothing else left since then.
    if (sending.baselineStep && sending.sends == sending.confirmedSend && isSame(*object, sending.baseline, sending.baselineResting)) {
        sending.confirmedVersion = object->version;
        return;
    }

    sending.urgency += object->priority * getNearness(*object);
    candidates.push_back({.slot = slot, .urgency = sending.urgency});
}

void StateLink::prepare(std::uint64_t step) {
    const double steps = currentStep ? static_cast<double>(step - *currentStep) : 1.0;
    credit = std::min(credit + (bytesPerStep * steps), std::max(bytesPerStep, static_cast<double>(context.packetSize)));
    currentStep = step;
    candidates.clear();
    nextCandidate = 0;

    // What came, changed and went meanwhile shows once the player confirms again, since the objects of the last step that it got stay known.
    if (isSilent()) {
        return;
    }

    sendings.resize(std::max(sendings.size(), context.objects.getSlotCount()));
    for (std::size_t slot = 0; slot < sendings.size(); ++slot) {
        prepareObject(slot);
    }

    if (greeting) {
        greeting = false;
        for (const std::uint32_t id : held) {
            if (!isSending(id)) {
                removals.push_back({.id = id, .step = step, .destroyed = context.objects.find(id) == nullptr});
            }
        }
    }

    std::ranges::sort(candidates, [](const Candidate& first, const Candidate& second) { return first.urgency != second.urgency ? first.urgency > second.urgency : first.slot < second.slot; });
}

bool StateLink::isOnItsWay(std::uint64_t packet) const noexcept {
    const SentPacket& sent = sentPackets[packet % kSentPackets];
    if (packet == 0 || sent.number != packet || sent.confirmed || confirmedNumber >= packet + kReorder) {
        return false;
    }

    return static_cast<double>(*currentStep - sent.step) <= (2.0 * roundTrip) + kTimeoutMargin;
}

bool StateLink::hasRemovalToSend() const noexcept {
    return std::ranges::any_of(removals, [this](const Removal& removal) { return !isOnItsWay(removal.sentPacket); });
}

bool StateLink::isSilent() const noexcept {
    return unansweredStep && *currentStep - *unansweredStep >= kSilentSteps;
}

bool StateLink::hasContent() const noexcept {
    if (isSilent()) {
        return *currentStep - sentPackets[sentNumber % kSentPackets].step >= kAskSteps;
    }

    const bool allowed = bytesPerStep <= 0.0 || credit > 0.0;
    return allowed && (nextCandidate < candidates.size() || hasRemovalToSend());
}

void StateLink::writeHeader(bool content) {
    writer.clear();
    writer.write(context.schemaHash & 0xFFFFU, 16);
    writer.writeFlag(content);
    writer.writeFlag(arrivedNumber != 0);
    if (content) {
        writer.write(static_cast<std::uint32_t>(sentNumber & 0xFFFFU), 16);
        writer.write(static_cast<std::uint32_t>(*currentStep), 32);
    }

    if (arrivedNumber != 0) {
        writer.write(static_cast<std::uint32_t>(arrivedNumber & 0xFFFFU), 16);
        writer.write(arrivedBefore, kConfirmedBefore);
    }
}

std::span<const std::byte> StateLink::write(std::uint64_t step) {
    if (currentStep != step) {
        prepare(step);
    }

    const bool content = hasContent();
    if (!content && !confirmationDue) {
        return {};
    }

    if (content) {
        ++sentNumber;
    }

    writeHeader(content);
    if (content) {
        SentPacket& packet = sentPackets[sentNumber % kSentPackets];
        packet.number = sentNumber;
        packet.step = step;
        packet.confirmed = false;
        packet.entries.clear();

        // A player with little bandwidth takes a small packet in each step rather than a large one from time to time, while one object always fits.
        const std::size_t whole = context.packetSize * 8;
        const std::size_t limit = bytesPerStep > 0.0 ? std::min(whole, static_cast<std::size_t>(credit * 8.0)) : whole;
        if (!isSilent()) {
            writeRemovals(limit, packet);
            writeObjects(limit, packet);
        }

        writer.writeFlag(false);
        ++stats.sentPackets;
        if (!unansweredStep) {
            unansweredStep = step;
        }
    }

    confirmationDue = false;
    const std::span<const std::byte> bytes = writer.getBytes();
    stats.sentBytes += bytes.size();
    credit -= static_cast<double>(bytes.size());
    return bytes;
}

void StateLink::writeRemovals(std::size_t limit, SentPacket& packet) {
    for (Removal& removal : removals) {
        if (isOnItsWay(removal.sentPacket)) {
            continue;
        }

        const std::size_t before = writer.getBitCount();
        writer.writeFlag(true);
        writer.write(static_cast<std::uint32_t>(EntryKind::Removal), 2);
        writer.writeNumber(removal.id);
        writer.writeFlag(removal.destroyed);
        writer.writeNumber(static_cast<std::uint32_t>(*currentStep - removal.step));
        if (writer.getBitCount() + 1 > limit && !packet.entries.empty()) {
            writer.truncate(before);
            return;
        }

        removal.sentPacket = packet.number;
        packet.entries.push_back({.id = removal.id, .recordStep = removal.step, .removal = true});
    }
}

void StateLink::writeObjects(std::size_t limit, SentPacket& packet) {
    for (; nextCandidate < candidates.size(); ++nextCandidate) {
        // An app that sends the packets of a step over several frames may remove an object between them, whose removal goes with the next step.
        const std::size_t slot = candidates[nextCandidate].slot;
        const StateObject* prepared = context.objects.getSlot(slot);
        Sending& sending = sendings[slot];
        if (prepared == nullptr || prepared->id != sending.id) {
            continue;
        }

        const StateObject& object = *prepared;
        const std::size_t before = writer.getBitCount();
        writeObject(object, sending);
        if (writer.getBitCount() + 1 > limit && !packet.entries.empty()) {
            writer.truncate(before);
            return;
        }

        ++sending.sends;
        sending.sentStep = object.captured.getNewest().step;
        sending.sentPacket = packet.number;
        sending.urgency = 0.0;
        packet.entries.push_back({.id = object.id, .slot = slot, .epoch = sending.epoch, .recordStep = sending.sentStep, .version = object.version, .send = sending.sends});
        ++stats.sentObjects;
    }
}

void StateLink::writeObject(const StateObject& object, const Sending& sending) {
    const StateLayout& layout = *object.layout;
    const bool whole = !sending.baselineStep || sending.sends - sending.confirmedSend >= kMaxUnconfirmed;
    const bool resting = object.captured.getNewest().resting;
    const std::span<const std::uint32_t> words = object.captured.getNewestWords();
    writer.writeFlag(true);
    writer.write(static_cast<std::uint32_t>(whole ? EntryKind::Whole : EntryKind::Changes), 2);
    writer.writeNumber(object.id);
    if (whole) {
        writer.writeNumber(static_cast<std::uint32_t>(object.type));
        writer.writeFlag(object.owner.has_value());
        if (object.owner) {
            writer.writeNumber(*object.owner);
        }

        writer.write(object.ownership, 8);
        writer.writeFlag(resting);
        layout.encode(writer, words, layout.getInitial(), getSent(object, true));
        return;
    }

    writer.writeNumber(static_cast<std::uint32_t>(*currentStep - *sending.baselineStep));
    if (context.authority && layout.hasOwnerView()) {
        writer.writeFlag(object.owner == player);
    }

    if (layout.getInterpolated() != 0) {
        writer.writeFlag(resting);
        const bool awake = sending.baselineResting && !resting;
        writer.writeFlag(awake);
        if (awake) {
            writer.write(static_cast<std::uint32_t>(std::min<std::uint64_t>(*currentStep - object.restedUntil, (1U << kAwakeBits) - 1U)), kAwakeBits);
        }
    }

    layout.encode(writer, words, sending.baseline, getSent(object, false));
}

std::uint64_t StateLink::readNumber(std::uint32_t wire) const {
    // The number is the one closest to the newest that arrived among those with these lowest bits.
    const auto apart = static_cast<std::int16_t>(static_cast<std::uint16_t>(wire - static_cast<std::uint32_t>(arrivedNumber & 0xFFFFU)));
    const std::int64_t number = static_cast<std::int64_t>(arrivedNumber) + apart;
    if (number <= 0) {
        BitReader::throwDamaged();
    }

    return static_cast<std::uint64_t>(number);
}

bool StateLink::hasArrived(std::uint64_t number) const noexcept {
    if (number > arrivedNumber) {
        return false;
    }

    const std::uint64_t age = arrivedNumber - number;
    return age == 0 || age > kConfirmedBefore || ((arrivedBefore >> (age - 1)) & 1U) != 0;
}

void StateLink::markArrived(std::uint64_t number) noexcept {
    if (number < arrivedNumber) {
        arrivedBefore |= 1U << (arrivedNumber - number - 1);
        return;
    }

    // The packet that was the newest becomes the one before by the distance between the two.
    const std::uint64_t moved = number - arrivedNumber;
    std::uint64_t before = moved > kConfirmedBefore ? 0 : static_cast<std::uint64_t>(arrivedBefore) << moved;
    if (arrivedNumber != 0 && moved <= kConfirmedBefore) {
        before |= std::uint64_t{1} << (moved - 1);
    }

    arrivedBefore = static_cast<std::uint32_t>(before);
    arrivedNumber = number;
}

StateLink::Confirmation StateLink::readConfirmation(BitReader& reader) const {
    const std::uint32_t wire = reader.read(16);
    const std::uint64_t back = static_cast<std::uint16_t>(static_cast<std::uint32_t>(sentNumber & 0xFFFFU) - wire);
    if (back >= sentNumber) {
        BitReader::throwDamaged();
    }

    return {.newest = sentNumber - back, .before = reader.read(kConfirmedBefore)};
}

void StateLink::confirm(const Confirmation& confirmation) {
    confirmedNumber = std::max(confirmedNumber, confirmation.newest);
    bool answered = false;
    for (std::uint64_t back = 0; back <= kConfirmedBefore && back < confirmation.newest; ++back) {
        const std::uint64_t number = confirmation.newest - back;
        SentPacket& packet = sentPackets[number % kSentPackets];
        const bool arrived = back == 0 || ((confirmation.before >> (back - 1)) & 1U) != 0;
        if (arrived && packet.number == number && !packet.confirmed) {
            confirmPacket(packet);
            answered = true;
        }
    }

    if (answered) {
        unansweredStep.reset();
    }
}

void StateLink::confirmPacket(SentPacket& packet) {
    packet.confirmed = true;

    // The time that a silent player was away tells nothing of the network.
    if (!isSilent()) {
        roundTrip += (static_cast<double>(*currentStep - packet.step) + 1.0 - roundTrip) / 8.0;
    }

    for (const SentEntry& entry : packet.entries) {
        if (entry.removal) {
            std::erase_if(removals, [&entry](const Removal& removal) { return removal.id == entry.id && removal.step == entry.recordStep; });
            continue;
        }

        Sending& sending = sendings[entry.slot];
        const StateObject* object = context.objects.getSlot(entry.slot);
        if (sending.id != entry.id || sending.epoch != entry.epoch || entry.send <= sending.confirmedSend || object == nullptr || object->id != entry.id) {
            continue;
        }

        // A state that left the history cannot be the baseline, and the object goes on from the one it has.
        const std::optional<std::size_t> record = object->captured.find(entry.recordStep);
        if (!record) {
            continue;
        }

        const std::span<const std::uint32_t> words = object->captured.getWords(*record);
        sending.baseline.assign(words.begin(), words.end());
        sending.baselineStep = packet.step;
        sending.baselineResting = object->captured.getRecord(*record).resting;
        sending.confirmedSend = entry.send;
        sending.confirmedVersion = entry.version;
    }
}

const StateLink::Received* StateLink::read(std::span<const std::byte> packet) {
    if (packet.size() > StateReplicator::kMaxPacketSize) {
        BitReader::throwDamaged();
    }

    BitReader reader(packet);
    if (reader.read(16) != (context.schemaHash & 0xFFFFU)) {
        BitReader::throwDamaged();
    }

    const bool content = reader.readFlag();
    const bool confirms = reader.readFlag();
    const std::uint64_t number = content ? readNumber(reader.read(16)) : 0;
    received.step = content ? reader.read(32) : 0;
    const std::optional<Confirmation> confirmation = confirms ? std::optional(readConfirmation(reader)) : std::nullopt;
    received.entries.clear();
    received.words.clear();
    const bool fresh = content && !hasArrived(number);
    const bool complete = !fresh || readEntries(reader);

    // The whole packet is sound, so it takes effect from here on.
    ++stats.receivedPackets;
    stats.receivedBytes += packet.size();
    if (confirmation) {
        confirm(*confirmation);
    }

    // A packet that arrives again is confirmed again, since its first confirmation may be lost.
    confirmationDue = confirmationDue || (content && complete);
    if (!fresh) {
        return nullptr;
    }

    // A packet that builds on a missing state stays without a confirmation, so its sender goes back to a state that this side has.
    if (!complete) {
        ++stats.rejectedPackets;
        return nullptr;
    }

    markArrived(number);
    stats.receivedObjects += received.entries.size();
    return &received;
}

bool StateLink::readEntries(BitReader& reader) {
    std::size_t created = 0;
    while (reader.readFlag()) {
        Entry entry;
        const std::uint32_t kind = reader.read(2);
        entry.id = reader.readNumber();
        if (kind > static_cast<std::uint32_t>(EntryKind::Removal) || entry.id == 0) {
            BitReader::throwDamaged();
        }

        entry.kind = static_cast<EntryKind>(kind);
        if (entry.kind == EntryKind::Removal) {
            readRemoval(reader, entry);
        } else if (entry.kind == EntryKind::Whole) {
            readWhole(reader, entry, created);
        } else if (!readChanges(reader, entry)) {
            return false;
        }
    }

    return true;
}

void StateLink::readRemoval(BitReader& reader, Entry& entry) {
    entry.destroyed = reader.readFlag();
    const std::uint32_t age = reader.readNumber();
    if (context.authority || age > received.step) {
        BitReader::throwDamaged();
    }

    entry.removalStep = received.step - age;
    received.entries.push_back(entry);
}

// An object that left with the earlier authority stays gone, whatever its owner still sends of it.
bool StateLink::isFromOwner(const StateObject* object) const noexcept {
    return object != nullptr && !object->left && object->owner == player;
}

std::span<std::uint32_t> StateLink::addWords(Entry& entry, std::span<const std::uint32_t> baseline) {
    // A packet with this many values names objects again and again, which no replicator does.
    if (received.words.size() + baseline.size() > kMaxReceivedWords) {
        BitReader::throwDamaged();
    }

    entry.words = received.words.size();
    received.words.insert(received.words.end(), baseline.begin(), baseline.end());
    return std::span(received.words).subspan(entry.words);
}

void StateLink::keep(const Entry& entry, bool counts) {
    if (counts) {
        received.entries.push_back(entry);
    } else {
        received.words.resize(entry.words);
    }
}

void StateLink::readWhole(BitReader& reader, Entry& entry, std::size_t& created) {
    entry.type = reader.readNumber();
    if (reader.readFlag()) {
        entry.owner = reader.readNumber();
    }

    entry.ownership = static_cast<std::uint8_t>(reader.read(8));
    entry.resting = reader.readFlag();
    const StateObject* object = context.objects.find(entry.id);
    if (entry.type >= context.layouts.size() || (object != nullptr && object->type != entry.type)) {
        BitReader::throwDamaged();
    }

    // The objects that left stay until the player shows their removal, so there is room for as many again.
    if (!context.authority && object == nullptr && context.objects.size() + ++created > context.maxObjects * 2) {
        throw Failure::makeError(Failure::Code::BadData, std::format("The authority shares more than the {} objects that this player takes. Raise \"maxObjects\" for every player.", context.maxObjects));
    }

    const StateLayout& layout = context.layouts[entry.type];
    const std::span<const std::uint32_t> initial = layout.getInitial();
    const StateLayout::Fields fields = context.authority ? layout.getOwnerWritten() : layout.getSent(entry.owner.has_value() && entry.owner == context.localPlayer, true);
    layout.decode(reader, initial, addWords(entry, initial), fields, true);

    // The state of a player that no longer owns the object, or not yet knows that it owns it again, has no effect.
    keep(entry, !context.authority || (isFromOwner(object) && object->ownership == entry.ownership));
}

bool StateLink::readChanges(BitReader& reader, Entry& entry) {
    const StateObject* object = context.objects.find(entry.id);
    const StateObjects::Tombstone* tombstone = context.objects.findTombstone(entry.id);
    if (object == nullptr && (tombstone == nullptr || !tombstone->type)) {
        return false;
    }

    entry.type = object != nullptr ? object->type : *tombstone->type;
    const StateLayout& layout = context.layouts[entry.type];
    const std::uint32_t distance = reader.readNumber();
    if (distance == 0 || distance > received.step) {
        BitReader::throwDamaged();
    }

    const bool forOwner = !context.authority && layout.hasOwnerView() && reader.readFlag();
    if (layout.getInterpolated() != 0) {
        entry.resting = reader.readFlag();
        if (reader.readFlag()) {
            entry.awakeFor = reader.read(kAwakeBits);
        }
    }

    // The changes of an object that is gone or belongs to another player are passed over, so the other objects of the packet still count.
    const bool counts = context.authority ? isFromOwner(object) : object != nullptr;
    const std::optional<std::size_t> record = counts ? object->received.find(received.step - distance) : std::nullopt;
    if (counts && !record) {
        return false;
    }

    const std::span<const std::uint32_t> baseline = record ? object->received.getWords(*record) : layout.getInitial();
    const StateLayout::Fields fields = context.authority ? layout.getOwnerWritten() : layout.getSent(forOwner, false);
    layout.decode(reader, baseline, addWords(entry, baseline), fields, counts);
    keep(entry, counts);
    return true;
}

} // namespace haylen::net
