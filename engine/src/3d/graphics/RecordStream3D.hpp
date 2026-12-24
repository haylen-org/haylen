#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/InstanceCulling3D.hpp"
#include "3d/graphics/InstanceRecord3D.hpp"
#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics3d {

// A stream of the records of the runs of a list of draws, one after another, gathered from the copy of the records of a world: the places whose records the runs draw, in the order of the runs, the places and the records that the stream holds, and the revision of the records of its world that it holds. A run of copies of a batch names the records of the batch instead of places of the world. The arguments of the joined draws of the meshes of pools read the places of the runs of the stream from their first instance on.
struct RecordStream3D {
    // The records of a batch among the places of a stream: the place of the batch in its world with the first of its entries and their count.
    struct BatchRun {
        std::uint32_t place = 0;
        std::uint32_t first = 0;
        std::uint32_t count = 0;

        [[nodiscard]] bool operator==(const BatchRun&) const noexcept = default;
    };

    // The copies of a batch that cast into one tile of the shadow atlas at one level of detail, as a span of the ranges that their stream keeps.
    struct CastBlocks {
        std::uint32_t place = 0;
        std::uint32_t level = 0;
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    // The arguments of an indirect draw of a mesh, as every graphics API reads them.
    struct DrawArguments {
        std::uint32_t indexCount = 0;
        std::uint32_t instanceCount = 0;
        std::uint32_t firstIndex = 0;
        std::int32_t baseVertex = 0;
        std::uint32_t firstInstance = 0;

        [[nodiscard]] bool operator==(const DrawArguments&) const noexcept = default;
    };

    // The record of an instance with the shell that it draws, from 0 for the skin to 1 for the outermost, as the portable tier reads the shells of a draw.
    struct ShellRecord {
        InstanceRecord3D record{};
        float shell = 0.0F;

        [[nodiscard]] bool operator==(const ShellRecord&) const noexcept = default;
    };

    // The shells of the draws of surfaces that draw in shells, one after another from the skin of each copy outward: the place of the instance of each one, and its entry, whose low 24 bits hold the place of its record, in the records of its world or of its batch, and whose high 8 bits hold its shell from 0 to 255, which the modern tier reads as they are, with what the buffer holds.
    struct ShellStream {
        std::vector<std::uint32_t> places{};
        std::vector<std::uint32_t> entries{};
        std::vector<std::uint32_t> writtenEntries{};
        std::vector<ShellRecord> records{};
        graphics::Buffer buffer;
        std::size_t capacity = 0;
    };

    // The records of the faces of the caps of a view, in the order of its caps, with those that the buffer holds.
    struct CapStream {
        std::vector<InstanceRecord3D> records{};
        std::vector<InstanceRecord3D> writtenRecords{};
        graphics::Buffer buffer;
        std::size_t capacity = 0;
    };

    // The bits of an entry of the shells on the modern tier that hold the place of its record, above which lie the bits of its shell.
    static constexpr unsigned kShellPlaceBits = 24;
    static constexpr std::uint32_t kLastShell = 255;

    // The size of an entry of the stream of the instances on the modern tier, the index of the record that an instance draws.
    static constexpr std::size_t kInstanceIndexSize = sizeof(std::uint32_t);

    std::vector<std::uint32_t> runPlaces{};
    std::vector<std::uint32_t> places{};
    std::vector<BatchRun> batchRuns{};
    std::vector<BatchRun> writtenBatchRuns{};
    std::vector<InstanceRecord3D> records{};
    graphics::Buffer buffer;
    std::size_t capacity = 0;
    std::uint64_t revision = 0;

    // The blocks that cast into the tile whose casters the stream gathers, with the ranges of their copies.
    std::vector<CastBlocks> casts{};
    std::vector<DrawItem3D::CopyRange> castRanges{};
    std::vector<std::uint32_t> chosenBlocks{};
    ShellStream shells{};
    CapStream caps{};
    std::vector<DrawArguments> arguments{};
    std::vector<DrawArguments> writtenArguments{};
    graphics::Buffer argumentsBuffer;
    std::size_t argumentsCapacity = 0;
    InstanceCulling3D culling{};

    void clear() noexcept {
        runPlaces.clear();
        batchRuns.clear();
        arguments.clear();
        culling.clear();
        shells.places.clear();
        shells.entries.clear();
    }
};

} // namespace haylen::graphics3d
