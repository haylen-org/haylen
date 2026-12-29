#include "3d/graphics/WorldRecords3D.hpp"

#include <algorithm>
#include <numeric>
#include <utility>

#include "3d/graphics/InstanceAssembly3D.hpp"
#include "3d/graphics/InstanceAttributes3D.hpp"
#include "3d/graphics/InstanceRecord3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/CopyBlocks3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The identity of an instance or of a copy of its batch stays the same while it lives and takes one of the bytes from 1 to 254 of the G-buffer, far from those of the instances and copies next to it, while the shaders that write no identity leave 255.
float WorldRecords3D::getRecordIdentity(std::uint32_t slot, std::size_t copy) noexcept {
    constexpr std::uint64_t kIdentities = 254;
    const std::uint64_t turned = std::uint64_t{slot} * 97U + std::uint64_t{copy} * 61U;
    return static_cast<float>(turned % kIdentities + 1U) / 255.0F;
}

// The slot of the handle of the instance at the place and the generation of that slot, which change when another instance takes the place.
std::uint64_t WorldRecords3D::getIdentity(const RenderWorld3D::Instances& instances, std::size_t place) noexcept {
    const std::uint32_t slot = instances.slots[place];
    return (static_cast<std::uint64_t>(instances.generations[slot]) << 32U) | slot;
}

// A world takes the buffer it had in earlier frames, or a new one.
void WorldRecords3D::claimBuffer(ViewState3D& view) {
    if (WorldBuffer3D* const kept = findBuffer(view.world)) {
        kept->drawn = true;
        view.buffer = static_cast<std::size_t>(kept - shared.buffers.data());
        return;
    }

    view.buffer = shared.buffers.size();
    shared.buffers.push_back({.world = view.world, .buffer = {}, .capacity = 0, .drawn = true});
}

WorldBuffer3D* WorldRecords3D::findBuffer(const std::weak_ptr<RenderWorld3D>& world) noexcept {
    const auto found = std::ranges::find_if(shared.buffers, [&world](const WorldBuffer3D& buffer) { return !buffer.world.owner_before(world) && !world.owner_before(buffer.world); });
    return found != shared.buffers.end() ? &*found : nullptr;
}

// A buffer without room for the world, or new to it, takes the record of every instance, and the others take the instances that changed, whose world matrix of the frame before is the one their record held. The instances that moved in the frame before take their own matrix as that of the frame before, so they show no motion while they hold still. The batches of the places that changed or moved write their copies the same way. The records of the deformed instances and of those with attributes take their links again when the images of the world laid their blocks out again.
void WorldRecords3D::writeInstances(WorldBuffer3D& buffer, RenderWorld3D& world) {
    const bool placesChanged = !world.getChanged().empty();
    buffer.changed = world.hasChanged();
    buffer.tracedChanged = buffer.scene && buffer.scene->isTouched(world);
    buffer.batches.resize(world.size());
    if (!buffer.buffer.isValid() || buffer.capacity < world.size()) {
        buffer.capacity = std::max({kInitialCapacity, world.size(), buffer.capacity * 2});
        buffer.buffer = shared.device.createBuffer(buffer.capacity * Renderer3D::kInstanceRecordSize, getRecordOptions("haylen-instances3d"));
        reserveIndices(buffer.capacity);
        writeAllInstances(buffer, world);
        world.clearChanged();
        buffer.changed = true;
        return;
    }

    followOrigin(buffer, world);
    const RenderWorld3D::Instances instances = world.getInstances();
    buffer.transforms.resize(world.size());
    buffer.identities.resize(world.size(), kNoIdentity);
    buffer.records.resize(world.size());
    buffer.tints.resize(world.size());
    buffer.moving.clear();
    const bool linksMoved = buffer.deformations.hasMoved() || buffer.attributes.hasMoved();
    const std::vector<std::uint32_t> reordered = findReordered(buffer, world);
    if (!buffer.moved.empty() || placesChanged || linksMoved || !reordered.empty()) {
        ++recordRevision;
        buffer.revision = recordRevision;
    }

    // An instance new to its place, or one that teleported, starts without motion.
    for (const std::uint32_t place : world.getChanged()) {
        if (place >= world.size()) {
            continue;
        }

        const std::uint64_t identity = getIdentity(instances, place);
        if (buffer.identities[place] != identity || instances.teleported[place] != 0) {
            buffer.identities[place] = identity;
            buffer.transforms[place] = instances.transforms[place];
            buffer.batches[place].transforms.clear();
        }
    }

    collectChangedRecords(buffer, world);
    for (const std::uint32_t place : reordered) {
        if (std::ranges::find(changedRecords, place) == changedRecords.end()) {
            changedRecords.push_back(place);
        }
    }

    assembleRecords(buffer, instances);
    for (const std::uint32_t place : changedRecords) {
        const bool batchMoves = writeBatch(buffer, instances, place);
        if (buffer.transforms[place] != instances.transforms[place] || batchMoves) {
            buffer.transforms[place] = instances.transforms[place];
            buffer.moving.push_back(place);
        }
    }

    if (linksMoved) {
        writeLinks(buffer, world);
    }

    writeRecords<InstanceRecord3D>(buffer.buffer, buffer.records, changedRecords);
    std::swap(buffer.moved, buffer.moving);
    world.clearChanged();
}

// The generation of the blocks that order the records of a batch, and 0 for one whose records follow the app.
std::uint32_t WorldRecords3D::getBlocksGeneration(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    return instances.drawsBlocks(place) ? instances.batches[place].blocks.getGeneration() : 0U;
}

// The blocks of a batch may take a new order while its copies stand still, and a material changes without its world, so the batches whose blocks changed and those whose surfaces started or stopped to blend take their records again.
std::vector<std::uint32_t> WorldRecords3D::findReordered(const WorldBuffer3D& buffer, const RenderWorld3D& world) {
    const RenderWorld3D::Instances instances = world.getInstances();
    std::vector<std::uint32_t> places;
    for (const std::uint32_t place : world.getBlocked()) {
        if (buffer.batches[place].blocks != getBlocksGeneration(instances, place)) {
            places.push_back(place);
        }
    }

    return places;
}

// The world matrices of the frame before move with the origin of the world, so an instance that stands still in the world shows no motion.
void WorldRecords3D::followOrigin(WorldBuffer3D& buffer, const RenderWorld3D& world) {
    const math::DVec3 offset = world.getOrigin() - buffer.origin;
    buffer.origin = world.getOrigin();
    if (offset == math::DVec3{}) {
        return;
    }

    for (math::Mat4& transform : buffer.transforms) {
        transform = offset.rebase(transform);
    }

    for (WorldBuffer3D::BatchBuffer& batch : buffer.batches) {
        for (math::Mat4& transform : batch.transforms) {
            transform = offset.rebase(transform);
        }
    }
}

// The places whose records the frame writes, those of the instances that moved in the frame before and of those that changed, each of them once, so a batch that moves in every frame keeps the matrices of the frame before.
void WorldRecords3D::collectChangedRecords(WorldBuffer3D& buffer, const RenderWorld3D& world) {
    changedRecords.clear();
    recordMarks.resize(std::max(recordMarks.size(), world.size()));
    for (const std::span<const std::uint32_t> places : {std::span<const std::uint32_t>(buffer.moved), world.getChanged()}) {
        for (const std::uint32_t place : places) {
            if (place < world.size() && recordMarks[place] == 0) {
                recordMarks[place] = 1;
                changedRecords.push_back(place);
            }
        }
    }

    for (const std::uint32_t place : changedRecords) {
        recordMarks[place] = 0;
    }
}

// Assembles the records of the places of `changedRecords`, whose world matrices of the frame before are those that the buffer holds.
void WorldRecords3D::assembleRecords(WorldBuffer3D& buffer, const RenderWorld3D::Instances& instances) {
    for (const std::uint32_t place : changedRecords) {
        const InstanceAttributes3D::Range attributes = buffer.attributes.getRange(place);
        InstanceRecord3D& record = buffer.records[place];
        record.deform = static_cast<float>(buffer.deformations.getDirectory(place));
        record.firstAttribute = static_cast<float>(attributes.first);
        record.attributeCount = attributes.getRecordCount();
        record.identity = getRecordIdentity(instances.slots[place], 0);
        buffer.tints.set(place, instances.tints[place]);
    }

    InstanceAssembly3D::writeInstances({.places = changedRecords, .transforms = instances.transforms, .previous = buffer.transforms, .tints = buffer.tints.getLinear(), .customData = instances.customData}, buffer.records);
}

// The records of an instance and of the copies of its batch take the links that the images of the world give them now, and keep the matrices they hold, so the motion of the frame stays.
void WorldRecords3D::writeLinks(WorldBuffer3D& buffer, const RenderWorld3D& world) {
    for (const std::span<const std::uint32_t> places : {world.getDeformed(), world.getAttributed()}) {
        for (const std::uint32_t place : places) {
            const auto directory = static_cast<float>(buffer.deformations.getDirectory(place));
            const auto firstAttribute = static_cast<float>(buffer.attributes.getRange(place).first);
            InstanceRecord3D& record = buffer.records[place];
            if (record.deform != directory || record.firstAttribute != firstAttribute) {
                record.deform = directory;
                record.firstAttribute = firstAttribute;
                changedRecords.push_back(place);
            }

            WorldBuffer3D::BatchBuffer& batch = buffer.batches[place];
            const float shift = firstAttribute - batch.firstAttribute;
            if (batch.records.empty() || (batch.records.front().deform == directory && shift == 0.0F)) {
                continue;
            }

            for (InstanceRecord3D& copy : batch.records) {
                copy.deform = directory;
                copy.firstAttribute += shift;
            }

            batch.firstAttribute = firstAttribute;
            const std::span<const InstanceRecord3D> written = batch.records;
            shared.device.writeBuffer(batch.buffer, 0, std::as_bytes(written));
            shared.stats.uploadedBytes += written.size_bytes();
        }
    }
}

void WorldRecords3D::writeAllInstances(WorldBuffer3D& buffer, const RenderWorld3D& world) {
    if (world.size() == 0) {
        return;
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    buffer.origin = world.getOrigin();
    buffer.transforms.assign(instances.transforms.begin(), instances.transforms.end());
    buffer.identities.resize(world.size());
    for (std::size_t place = 0; place < world.size(); ++place) {
        buffer.identities[place] = getIdentity(instances, place);
    }

    buffer.moved.clear();
    buffer.records.resize(world.size());
    buffer.tints.resize(world.size());
    ++recordRevision;
    buffer.revision = recordRevision;
    changedRecords.resize(world.size());
    std::iota(changedRecords.begin(), changedRecords.end(), 0U);
    assembleRecords(buffer, instances);

    const std::span<const InstanceRecord3D> written = buffer.records;
    shared.device.writeBuffer(buffer.buffer, 0, std::as_bytes(written));
    shared.stats.uploadedBytes += written.size_bytes();
    for (std::uint32_t place = 0; place < world.size(); ++place) {
        buffer.batches[place].transforms.clear();
        static_cast<void>(writeBatch(buffer, instances, place));
    }
}

// The records of the instances lie in a storage buffer on the modern tier, which the draws read by the indices of their vertex streams, and in a vertex buffer that steps once for each instance on the portable tier.
graphics::Buffer::Options WorldRecords3D::getRecordOptions(std::string_view label) const noexcept {
    const bool storage = shared.deviceSupport.getTier() == Tier3D::Modern;
    return {.usage = {.vertex = !storage, .storage = storage}, .update = gpu::Device::BufferUpdate::Dynamic, .label = label, .announcesLoss = false};
}

// The vertex buffer of the indices 0, 1, 2 and on, which a draw of one instance reads at the offset of its place and a draw of a batch from its start, holds as many as the largest world or batch of the modern tier.
void WorldRecords3D::reserveIndices(std::size_t count) {
    if (shared.deviceSupport.getTier() != Tier3D::Modern || indexCapacity >= count) {
        return;
    }

    indexCapacity = std::max({kInitialCapacity, count, indexCapacity * 2});
    std::vector<std::uint32_t> indices(indexCapacity);
    std::iota(indices.begin(), indices.end(), 0U);
    instanceIndices = shared.device.createBuffer(std::as_bytes(std::span(indices)), {.usage = {.vertex = true, .storage = shared.deviceSupport.cullsCopies()}, .update = gpu::Device::BufferUpdate::Immutable, .label = "haylen-instance-indices3d"});
}

// A stream holds the records of the runs of its draws one after another, gathered from the copy of the records of its world. A stream with the places of the frame before takes again only the records that changed, and one with other places takes every record. On the modern tier it holds the places of the runs alone, the indices of their records in the storage buffer of the world, which it takes again only when the places change.
void WorldRecords3D::writeStream(RecordStream3D& stream, const WorldBuffer3D& buffer) {
    if (stream.runPlaces.empty()) {
        return;
    }

    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        writeStreamIndices(stream);
        return;
    }

    const bool samePlaces = stream.buffer.isValid() && stream.places == stream.runPlaces && stream.writtenBatchRuns == stream.batchRuns;
    if (samePlaces && stream.revision == buffer.revision) {
        return;
    }

    const std::size_t count = stream.runPlaces.size();
    if (!stream.buffer.isValid() || stream.capacity < count) {
        stream.capacity = std::max({kInitialCapacity, count, stream.capacity * 2});
        stream.buffer = shared.device.createBuffer(stream.capacity * Renderer3D::kInstanceRecordSize, {.usage = {.vertex = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-runs3d", .announcesLoss = false});
    }

    stream.records.resize(count);
    stream.revision = buffer.revision;
    changedRecords.clear();
    auto run = stream.batchRuns.begin();
    for (std::size_t index = 0; index < count; ++index) {
        while (run != stream.batchRuns.end() && index >= std::size_t{run->first} + run->count) {
            ++run;
        }

        const bool batched = run != stream.batchRuns.end() && index >= run->first;
        const InstanceRecord3D& record = (batched ? buffer.batches[run->place].records : buffer.records)[stream.runPlaces[index]];
        if (samePlaces && stream.records[index] == record) {
            continue;
        }

        stream.records[index] = record;
        changedRecords.push_back(static_cast<std::uint32_t>(index));
    }

    writeRecords<InstanceRecord3D>(stream.buffer, stream.records, changedRecords);
    stream.places.assign(stream.runPlaces.begin(), stream.runPlaces.end());
    stream.writtenBatchRuns.assign(stream.batchRuns.begin(), stream.batchRuns.end());
}

void WorldRecords3D::writeStreamIndices(RecordStream3D& stream) {
    if (stream.buffer.isValid() && stream.places == stream.runPlaces) {
        return;
    }

    const std::size_t count = stream.runPlaces.size();
    if (!stream.buffer.isValid() || stream.capacity < count) {
        stream.capacity = std::max({kInitialCapacity, count, stream.capacity * 2});
        stream.buffer = shared.device.createBuffer(stream.capacity * RecordStream3D::kInstanceIndexSize, {.usage = {.vertex = true, .storage = shared.deviceSupport.cullsCopies()}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-runs3d", .announcesLoss = false});
    }

    const std::span<const std::byte> written = std::as_bytes(std::span(stream.runPlaces));
    shared.device.writeBuffer(stream.buffer, 0, written);
    shared.stats.uploadedBytes += written.size_bytes();
    stream.places.assign(stream.runPlaces.begin(), stream.runPlaces.end());
}

// The arguments of the joined draws reach their buffer again only when one of them changes.
void WorldRecords3D::writeArguments(RecordStream3D& stream) {
    if (stream.arguments.empty() || (stream.argumentsBuffer.isValid() && stream.writtenArguments == stream.arguments)) {
        return;
    }

    const std::size_t count = stream.arguments.size();
    if (!stream.argumentsBuffer.isValid() || stream.argumentsCapacity < count) {
        stream.argumentsCapacity = std::max({kInitialCapacity, count, stream.argumentsCapacity * 2});
        stream.argumentsBuffer = shared.device.createBuffer(stream.argumentsCapacity * sizeof(RecordStream3D::DrawArguments), {.usage = {.indirect = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-arguments3d", .announcesLoss = false});
    }

    const std::span<const std::byte> written = std::as_bytes(std::span(stream.arguments));
    shared.device.writeBuffer(stream.argumentsBuffer, 0, written);
    shared.stats.uploadedBytes += written.size_bytes();
    stream.writtenArguments.assign(stream.arguments.begin(), stream.arguments.end());
}

// The modern tier takes the entries of the shells once they change, and the portable one the records that differ from the ones its buffer holds, gathered from the records of the world and of its batches.
void WorldRecords3D::writeShells(RecordStream3D::ShellStream& stream, const WorldBuffer3D& buffer, const RenderWorld3D::Instances& instances) {
    if (stream.entries.empty()) {
        return;
    }

    const bool modern = shared.deviceSupport.getTier() == Tier3D::Modern;
    const std::size_t count = stream.entries.size();
    const std::size_t size = modern ? RecordStream3D::kInstanceIndexSize : sizeof(RecordStream3D::ShellRecord);
    if (!stream.buffer.isValid() || stream.capacity < count) {
        stream.capacity = std::max({kInitialCapacity, count, stream.capacity * 2});
        stream.buffer = shared.device.createBuffer(stream.capacity * size, {.usage = {.vertex = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-shells3d", .announcesLoss = false});
        stream.writtenEntries.clear();
        stream.records.clear();
    }

    if (modern) {
        if (stream.writtenEntries != stream.entries) {
            const std::span<const std::byte> written = std::as_bytes(std::span(stream.entries));
            shared.device.writeBuffer(stream.buffer, 0, written);
            shared.stats.uploadedBytes += written.size_bytes();
            stream.writtenEntries.assign(stream.entries.begin(), stream.entries.end());
        }

        return;
    }

    const std::size_t written = stream.records.size();
    stream.records.resize(count);
    changedRecords.clear();
    for (std::size_t index = 0; index < count; ++index) {
        const std::uint32_t place = stream.places[index];
        const std::uint32_t entry = stream.entries[index];
        const std::uint32_t kept = entry & ((1U << RecordStream3D::kShellPlaceBits) - 1U);
        const InstanceRecord3D& record = instances.batches[place].batched ? buffer.batches[place].records[kept] : buffer.records[kept];
        const float shell = static_cast<float>(entry >> RecordStream3D::kShellPlaceBits) / static_cast<float>(RecordStream3D::kLastShell);
        RecordStream3D::ShellRecord& target = stream.records[index];
        if (index < written && target.record == record && target.shell == shell) {
            continue;
        }

        target = {.record = record, .shell = shell};
        changedRecords.push_back(static_cast<std::uint32_t>(index));
    }

    writeRecords<RecordStream3D::ShellRecord>(stream.buffer, stream.records, changedRecords);
}

// Writes the records at the changed indices in spans of the records next to each other, and joins two spans whose gap is narrower than the share of the records that `kRecordWrites` leaves, so the writes of a frame stay bounded however the changed records scatter.
template <typename Record> void WorldRecords3D::writeRecords(const graphics::Buffer& buffer, std::span<const Record> records, std::vector<std::uint32_t>& changed) {
    std::ranges::sort(changed);
    const std::size_t gap = records.size() / kRecordWrites;
    std::size_t index = 0;
    while (index < changed.size()) {
        const std::size_t first = changed[index];
        std::size_t last = first;
        while (index < changed.size() && changed[index] <= last + gap + 1) {
            last = std::max<std::size_t>(last, changed[index]);
            ++index;
        }

        const std::span<const Record> written = records.subspan(first, last - first + 1);
        shared.device.writeBuffer(buffer, first * sizeof(Record), std::as_bytes(written));
        shared.stats.uploadedBytes += written.size_bytes();
    }
}

// Gives each copy that shows its record, the mirrored ones after the others, in the order of the blocks or in that of the app.
std::span<const std::uint32_t> WorldRecords3D::assignRecords(const RenderWorld3D::Instances& instances, std::uint32_t place) {
    const RenderWorld3D::Batch& batch = instances.batches[place];
    copyRecords.assign(batch.copies.transforms.size(), InstanceAssembly3D::Copies::kHidden);
    if (instances.drawsBlocks(place)) {
        for (const CopyBlocks3D::Block& block : batch.blocks.getBlocks()) {
            std::uint32_t record = instances.getFirstRecord(place, block);
            for (const std::uint32_t copy : batch.blocks.getOrder().subspan(block.first, block.count)) {
                copyRecords[copy] = record++;
            }
        }

        return copyRecords;
    }

    const bool turned = instances.isMirrored(place);
    std::uint32_t straight = 0;
    std::uint32_t mirrored = instances.getCopyCount(place, false);
    for (std::size_t copy = 0; copy < copyRecords.size(); ++copy) {
        if (batch.copies.isVisible(copy)) {
            const bool flips = batch.mirrored != 0 && batch.copies.transforms[copy].getLinear().getDeterminant() < 0.0F;
            copyRecords[copy] = flips != turned ? mirrored++ : straight++;
        }
    }

    return copyRecords;
}

// Writes the records of the copies of the batch at the place, the mirrored ones after the others, each placed by the matrix of its instance and tinted by both tints, with the matrix that the record of the copy held as that of the frame before, or its own for a copy new to the buffer, and returns whether a copy moved. Only the records that differ from those that the buffer holds reach the GPU. A place without a batch keeps no buffer.
bool WorldRecords3D::writeBatch(WorldBuffer3D& buffer, const RenderWorld3D::Instances& instances, std::uint32_t place) {
    WorldBuffer3D::BatchBuffer& kept = buffer.batches[place];
    const RenderWorld3D::Batch& batch = instances.batches[place];
    if (!batch.batched) {
        if (kept.buffer.isValid()) {
            kept = {};
        }

        return false;
    }

    if (batch.written) {
        kept = {.buffer = batch.written->records, .written = true};
        reserveIndices(batch.written->count);
        return false;
    }

    if (kept.written) {
        kept = {};
    }

    const std::uint64_t identity = getIdentity(instances, place);
    const Copies3D& copies = batch.copies;
    const std::size_t count = copies.transforms.size();
    if (kept.identity != identity || kept.transforms.size() != count) {
        kept.identity = identity;
        kept.transforms.clear();
    }

    heldCopies.assign(kept.records.begin(), kept.records.end());
    kept.records.resize(batch.shown);
    if (batch.shown == 0) {
        kept.transforms.clear();
        return false;
    }

    if (!kept.buffer.isValid() || kept.capacity < count) {
        kept.capacity = std::max({std::size_t{16}, count, kept.capacity * 2});
        kept.buffer = shared.device.createBuffer(kept.capacity * Renderer3D::kInstanceRecordSize, getRecordOptions("haylen-batch3d"));
        heldCopies.clear();
        reserveIndices(kept.capacity);
    }

    const bool fresh = kept.transforms.empty();
    kept.transforms.resize(count);
    kept.tints.assign(copies.tints);
    const auto directory = static_cast<float>(buffer.deformations.getDirectory(place));
    const InstanceAttributes3D::Range attributes = buffer.attributes.getRange(place);
    kept.firstAttribute = static_cast<float>(attributes.first);
    kept.blocks = getBlocksGeneration(instances, place);
    const std::span<const std::uint32_t> recordsOfCopies = assignRecords(instances, place);
    for (std::size_t copy = 0; copy < count; ++copy) {
        if (!copies.isVisible(copy)) {
            continue;
        }

        InstanceRecord3D& record = kept.records[recordsOfCopies[copy]];
        record.deform = directory;
        record.firstAttribute = static_cast<float>(attributes.first + static_cast<int>(copy) * attributes.step);
        record.attributeCount = attributes.getRecordCount();
        record.identity = getRecordIdentity(instances.slots[place], copy);
    }

    const bool moves = InstanceAssembly3D::writeCopies({.model = instances.transforms[place], .tint = buffer.tints.getLinear()[place], .instanceData = instances.customData[place], .transforms = copies.transforms, .tints = kept.tints.getLinear(), .customData = copies.customData, .records = recordsOfCopies, .placed = kept.transforms, .fresh = fresh}, kept.records);
    changedCopies.clear();
    for (std::uint32_t index = 0; index < kept.records.size(); ++index) {
        if (index >= heldCopies.size() || heldCopies[index] != kept.records[index]) {
            changedCopies.push_back(index);
        }
    }

    writeRecords<InstanceRecord3D>(kept.buffer, kept.records, changedCopies);
    return moves;
}

} // namespace haylen::graphics3d
