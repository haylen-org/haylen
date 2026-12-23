#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The checks of buffers against the contract and the capabilities of a device, which every device runs: a buffer has a size and at least one usage, storage and indirect arguments only on a device that has them, storage that is no stream and fits the largest storage buffer, a uniform buffer serves no other draw, an index buffer holds no vertices, an immutable buffer comes with its data and takes no copy, a stream buffer takes no copies, and writes, copies, readbacks and uniform ranges reach whole words inside buffers whose update and usages allow them.
class BufferRules final {
  public:
    // What a device keeps of the description of a buffer to check how the buffer is used, with the label that its hazards name.
    struct Description {
        std::size_t size = 0;
        Device::BufferUsage usage{};
        Device::BufferUpdate update = Device::BufferUpdate::Immutable;
        std::string label;
    };

    // The parts of a stream buffer that a frame wrote. A frame writes each part of a stream buffer once, before any pass of the frame binds the buffer, so a device may place the writes of a frame where its draws read them.
    class StreamWrites final {
      public:
        // Throws `ContractError` of the rule `BufferWrite` for a write after a pass of the frame bound the buffer or into a part that the frame wrote already.
        void write(std::uint64_t frame, std::size_t offset, std::size_t size);
        void bind(std::uint64_t frame) noexcept;

      private:
        struct Range {
            std::size_t offset = 0;
            std::size_t size = 0;
        };

        std::uint64_t boundFrame = 0;
        std::uint64_t writtenFrame = 0;
        std::vector<Range> written;
    };

    BufferRules() = delete;

    // Throws `ContractError` of the rule `Buffer` for a description that breaks the contract or reaches past the capabilities, and returns what a device keeps of it.
    [[nodiscard]] static Description check(const Device::BufferDesc& desc, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `BufferWrite` for a write that the buffer does not take.
    static void checkWrite(const Description& buffer, std::size_t offset, std::size_t size);

    // Throws `ContractError` of the rule `BufferWrite` for a copy between empty ranges or ranges that the buffers do not hold, between a buffer and itself or between buffers whose usages do not allow it.
    static void checkCopy(Device::Buffer source, const Description& sourceBuffer, std::size_t sourceOffset, Device::Buffer destination, const Description& destinationBuffer, std::size_t destinationOffset, std::size_t size);

    // Throws `ContractError` of the rule `Readback` for a read of an empty range or a range that the buffer does not hold or of a buffer that is no copy source.
    static void checkRead(const Description& buffer, std::size_t offset, std::size_t size);

    // Throws `ContractError` of the rule `Bindings` for a vertex or index buffer without that usage, and for a uniform buffer without that usage, at an offset that is no multiple of `Device::kUniformBufferAlignment` or that leaves no room for the block.
    static void checkVertex(const Description& buffer);
    static void checkIndex(const Description& buffer);
    static void checkUniform(const Description& buffer, std::size_t offset, std::size_t blockSize);

    // The fewest bytes of a buffer that a storage buffer of a program reads: its members before its array without a size and one record of that array, since WebGPU binds no smaller buffer to an array.
    [[nodiscard]] static std::uint32_t getStorageMinimum(const Device::StorageBinding& storage) noexcept;

    // Throws `ContractError` of the rule `Bindings` for a storage buffer without that usage or smaller than the minimum that `getStorageMinimum` gives the storage buffer of the program.
    static void checkStorage(const Description& buffer, std::uint32_t minimum);

    // Throws `ContractError` of the rule `Bindings` for a storage buffer that a compute program writes and that `checkStorage` refuses or that is not dynamic, since an immutable buffer keeps the data it was made with.
    static void checkWritableStorage(const Description& buffer, std::uint32_t minimum);

    // The bytes of the arguments of an indirect dispatch, three counts of workgroups of 32 bits.
    static constexpr std::size_t kDispatchArgumentsSize = 12;

    // Throws `ContractError` of the rule `Dispatch` for a buffer of indirect arguments without that usage, at an offset that is no multiple of 4 or that leaves no room for the three counts.
    static void checkIndirectDispatch(const Description& buffer, std::size_t offset);

    // The bytes from one record of the arguments of indirect draws to the next one, which a stride of 0 makes the size of a record of a pipeline with indices or without them.
    [[nodiscard]] static std::size_t getDrawStride(const Device::IndirectDraws& draws, bool indexed) noexcept;

    // Throws `ContractError` of the rule `Draw` for a buffer of the arguments or of the count of indirect draws without the usage `indirect`, that is a stream, or at an offset or a stride that is no multiple of 4 or a stride shorter than a record.
    static void checkIndirectDraw(const Description& buffer, std::size_t offset, std::size_t stride, std::size_t record);

    // Whether the buffer holds `count` records of `record` bytes from the offset, each `stride` bytes after the one before it.
    [[nodiscard]] static bool holdsRecords(const Description& buffer, std::size_t offset, int count, std::size_t stride, std::size_t record) noexcept;

  private:
    [[nodiscard]] static bool holds(const Description& buffer, std::size_t offset, std::size_t size) noexcept;
    [[nodiscard]] static bool isWhole(std::size_t value) noexcept;
};

} // namespace haylen::gpu
