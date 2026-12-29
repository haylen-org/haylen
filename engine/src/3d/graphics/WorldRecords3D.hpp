#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics3d {

// Writes what the draws read of the instances of a world: the records of every instance and of the copies of its batches, the streams of the runs of a list of draws, the arguments of its joined draws and its shells.
class WorldRecords3D final {
  public:
    explicit WorldRecords3D(RendererState3D& state) noexcept : shared(state) {}

    // The buffer of a world, or null for a world that no view drew yet.
    [[nodiscard]] WorldBuffer3D* findBuffer(const std::weak_ptr<RenderWorld3D>& world) noexcept;
    void claimBuffer(ViewState3D& view);
    void writeArguments(RecordStream3D& stream);
    void writeStream(RecordStream3D& stream, const WorldBuffer3D& buffer);
    void writeShells(RecordStream3D::ShellStream& stream, const WorldBuffer3D& buffer, const RenderWorld3D::Instances& instances);
    void writeInstances(WorldBuffer3D& buffer, RenderWorld3D& world);
    [[nodiscard]] std::span<const std::uint32_t> assignRecords(const RenderWorld3D::Instances& instances, std::uint32_t place);
    [[nodiscard]] graphics::Buffer::Options getRecordOptions(std::string_view label) const noexcept;
    void reserveIndices(std::size_t count);

    [[nodiscard]] const graphics::Buffer& getInstanceIndices() const noexcept {
        return instanceIndices;
    }

  private:
    // The world buffers start with room for this many instances and double when a world outgrows them.
    static constexpr std::size_t kInitialCapacity = 64;

    // The identity of a place of a world buffer that no instance took yet.
    static constexpr std::uint64_t kNoIdentity = ~0ULL;

    // The most writes that the records of a buffer take in a frame, since every write costs the GPU a copy of its own. Changed records closer than the share of the buffer that this bound leaves between two writes join one write with the records between them.
    static constexpr std::size_t kRecordWrites = 16;

    [[nodiscard]] static float getRecordIdentity(std::uint32_t slot, std::size_t copy) noexcept;
    [[nodiscard]] static std::uint64_t getIdentity(const RenderWorld3D::Instances& instances, std::size_t place) noexcept;
    void writeStreamIndices(RecordStream3D& stream);
    static void followOrigin(WorldBuffer3D& buffer, const RenderWorld3D& world);
    void writeAllInstances(WorldBuffer3D& buffer, const RenderWorld3D& world);
    void writeLinks(WorldBuffer3D& buffer, const RenderWorld3D& world);
    template <typename Record> void writeRecords(const graphics::Buffer& buffer, std::span<const Record> records, std::vector<std::uint32_t>& changed);
    void collectChangedRecords(WorldBuffer3D& buffer, const RenderWorld3D& world);
    void assembleRecords(WorldBuffer3D& buffer, const RenderWorld3D::Instances& instances);
    [[nodiscard]] static std::uint32_t getBlocksGeneration(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static std::vector<std::uint32_t> findReordered(const WorldBuffer3D& buffer, const RenderWorld3D& world);
    [[nodiscard]] bool writeBatch(WorldBuffer3D& buffer, const RenderWorld3D::Instances& instances, std::uint32_t place);

    RendererState3D& shared;

    // The indices from 0 up that the draws of single instances and of batches read on the modern tier.
    graphics::Buffer instanceIndices;
    std::size_t indexCapacity = 0;
    std::vector<std::uint32_t> changedRecords;
    std::vector<std::uint8_t> recordMarks;
    std::vector<std::uint32_t> copyRecords;

    // The records that the buffer of a batch holds while the batch writes its new ones, and the indices of those that differ.
    std::vector<InstanceRecord3D> heldCopies;
    std::vector<std::uint32_t> changedCopies;
    std::uint64_t recordRevision = 0;
};

} // namespace haylen::graphics3d
